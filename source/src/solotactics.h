// Blackwood Solo only. Only public or earned intel can guide a squad during RUN.
static int nextPair;
static bool seeksPartner(int id)
{
    return independentPlans[id].style==CAUTIOUS || independentPlans[id].style==OBJECTIVE;
}

static const outbreak_layout::point &homepad(const client &c)
{
    if(ob_browser_map::rogues) return outbreak_layout::active_starts().rogue[roguePads[c.clientnum]];
    return outbreak_layout::start(sg->areas[team_base(c.team)],0);
}

static void assignsquads(int now)
{
    static int last = -1;
    bool start = last < 0 || now < last;
    last = now;
    if(!start) return;

    int styles[] = { AGGRESSIVE, CAUTIOUS, OPPORTUNIST, OBJECTIVE };
    for(int i = OUTBREAK_TEAM_COUNT-1; i > 0; --i) swap(styles[i],styles[rnd(i+1)]);
    // Stagger the start of the run. The objective squad departs first and
    // the cautious squad keeps scavenging for up to half of the phase.
    const int delay[] = { 35, 130, 80, 0 };
    const auto departure = [&](int style) {
        return outbreak_round::PHASE_MS + (delay[style]+rnd(20))*outbreak_round::PHASE_MS/300;
    };
    if(ob_browser_map::rogues)
    {
        nextPair=0;
        loopi(SLOTS)
        {
            const int style=styles[roguePads[i]%4];
            independentPlans[i]={style,departure(style),rnd(3)};
        }
        return;
    }
    int offset = rnd(OUTBREAK_TEAM_COUNT);
    loopi(OUTBREAK_TEAM_COUNT)
    {
        squadplan &p = plans[i];
        p.style = styles[i];
        p.departure = departure(p.style);
        p.rank = (p.style + offset) % OUTBREAK_TEAM_COUNT;
        solo_event("strategy", i, -1, p.style, p.departure);
    }
}

static client *squadleader(client &c)
{
    // Follow the human if standing. Other squads retain their longest-standing
    // member instead of recalling everyone to spawn on every redeployment.
    client *leader = &c;
    loopv(clients)
    {
        client *other = clients[i];
        if(!rescueteam(*other,c) || !available(other) ||
           solo_director::conduct[i].level(sg->gamemillis)==solo_safety::DISTRUST) continue;
        if(other->clientnum<humanPlayers) return other;
        if(other->state.spawn < leader->state.spawn ||
           (other->state.spawn == leader->state.spawn && other->clientnum < leader->clientnum)) leader = other;
    }
    return leader == &c ? NULL : leader;
}

static bool inperimeter(const client &c)
{
    const float radius = solo_director::defenseClock::RADIUS;
    return vec(c.state.o).sub(sg->outbreakexit).sqrxy() <= radius*radius;
}

#include "solosquad.h"

// At the same conservative travel rate used for aid, allow time to
// cross the ring before the last seat window closes.
static bool stageForBoarding(int now)
{
    const int cross = (solo_director::defenseClock::RADIUS-4)*100;
    return solo_director::defense.remaining <= cross && outbreak_round::DURATION_MS-now <= cross*2;
}

static int publicsite(int mask, int rank)
{
    int count = 0;
    loopi(3) if(mask & (1<<i)) ++count;
    if(!count) return -1;
    rank %= count;
    loopi(3) if((mask & (1<<i)) && rank-- == 0) return i;
    return -1;
}

static vec offsetpoint(const vec &origin, float angle, float distance)
{
    return vec(origin).add(vec(cosf(angle)*distance,sinf(angle)*distance,0));
}

static vec rallypoint(const client &c, const squadplan &plan, int now, int candidate, bool board)
{
    const int team = team_base(c.team);
    const int slot = max(0,c.life.slot);
    if(outbreak_round::exit_open(now))
    {
        // Spread defenders around the ring until a tight deadline requires
        // staging at the exit. Only the server can open boarding.
        int rank=ob_browser_map::rogues ? c.clientnum : team+OUTBREAK_TEAM_COUNT*slot;
        float angle=rank*360.f/ob_browser_map::rosterSize()*RAD;
        return offsetpoint(sg->outbreakexit, angle, board || stageForBoarding(now) ? 2.f : 12.f+5.f*((team+slot)%3));
    }
    const outbreak_layout::point &site = outbreak_layout::checkpoint_exits[candidate];
    const outbreak_layout::point &home = homepad(c);
    const float distances[] = { 42, 80, 62, 30 };
    // Approach from home territory and patrol an arc around the public site.
    float angle = atan2f(float(home.y-site.y),float(home.x-site.x));
    angle += ((slot%4-1.5f)*18 + (now/15000%3-1)*24)*RAD;
    return offsetpoint(vec(site.x,site.y,site.z),angle,distances[plan.style]);
}

// Use only the announced exit and public defense clock. Allow extra travel
// time for bends in the route. A late arrival can make a long retreat
// unaffordable even before the last minute.
enum exitPace { NO_EXIT, APPROACH, ADVANCE, PRESS, COMMIT, LAST_CALL };
static exitPace paceFor(const client &c, int now)
{
    if(!outbreak_round::exit_open(now)) return NO_EXIT;
    int left = outbreak_round::DURATION_MS-now;
    float gap = sqrtf(vec(c.state.o).sub(sg->outbreakexit).sqrxy());
    int spare = left-solo_director::defense.remaining-int(max(0.f,gap-solo_director::defenseClock::RADIUS)*100);
    if(left <= 30000 || spare <= 3000) return LAST_CALL;
    if(left <= 60000 || spare <= 10000) return COMMIT;
    if(left <= 120000 || spare <= 25000) return PRESS;
    return left <= 180000 ? ADVANCE : APPROACH;
}

// Only an independent leader chooses a detour. Followers still provide
// cover and scavenge on approach. Rescue, retreat and rearming come first.
static solo_run::task detourFor(client &c, const squadplan &plan, int now, int &loot)
{
    using namespace solo_run;
    if(!active(now) || state.hub < 0 || now < plan.departure) return NONE;
    const vec here = c.state.o;
    const bool recon = open(RECON,c,now);
    if(recon && (plan.style == OBJECTIVE || here.dist(position(RECON)) < 95)) return RECON;
    if((plan.style == OPPORTUNIST || plan.style == AGGRESSIVE) && open(SIREN,c,now) &&
       here.dist(position(SIREN)) < 155)
    {
        if(state.use[c.clientnum].action == SIREN) return SIREN;
        const vec bell = position(SIREN);
        int nearby = 0;
        loopi(WALKER_CAP)
        {
            const infected &w = zombie(i);
            if(w.hp && w.kind == WALKER && w.focus < 0 && !w.strike && w.o.squareddist(bell) < 120*120 &&
               ++nearby >= 3) return SIREN;
        }
    }
    if(state.cache >= 0 && here.dist(position(CACHE)) < (plan.style == CAUTIOUS ? 150 : 490))
    {
        loopi(outbreak_layout::cache_size)
        {
            int id = itemBase(state.cache)+i;
            if(!minds[c.clientnum].search.blocked(id,now) && wanted(c,sg->sents[id]))
            {
                loot = id;
                return CACHE;
            }
        }
    }
    if(recon && plan.style == CAUTIOUS && here.dist(position(RECON)) < 340) return RECON;
    return NONE;
}

static vec squadgoal(client &c, brain &b, int gun, int now, const squadplan &plan, int here, const pressure &local, exitPace pace)
{
    const bool exit = pace != NO_EXIT;
    const bool board = exit && solo_director::canboard();
    const int candidate = !exit && now >= plan.departure ?
        publicsite(solo_director::knownSites(now,c),plan.rank) : -1;
    client *leader = squadleader(c);
    bool fleeing = now < b.retreatUntil;
    const bool scout = b.role == SCOUT;
    const float leash = scout ? 42.f : b.role == SUPPORT ? 23.f : 32.f;
    b.regroup = leader && !exit && c.state.o.dist(leader->state.o) >
        (b.regroup ? 15.f : fleeing ? 22.f : leash);
    const int leaderId = leader ? leader->clientnum : -1;
    if(leaderId != b.following) { b.following = leaderId; b.retarget = 0; }
    b.waiting = false;
    if(b.guard >= 0 && !board && !fleeing)
    {
        vec guard = offsetpoint(clients[b.guard]->state.o, c.clientnum*137*RAD,9);
        b.goal = nearest(guard);
        b.retarget = 0;
        vec goal(nodes[b.goal]); goal.z -= 2;
        return goal;
    }
    const bool unarmed = !hasrounds(c);
    bool cautious = plan.style == CAUTIOUS;
    // Fresh redeployments need a weapon before crossing the map. During
    // defense only divert to nearby supplies while still outside the zone.
    float radius = solo_supply::radius(unarmed,b.regroup,fleeing,exit,candidate >= 0,cautious);
    vec pickup;
    if(pace >= ADVANCE) radius = min(radius, unarmed ? 15.f : 9.f);
    if(!board && (!exit || (!inperimeter(c) && pace < COMMIT && (pace < PRESS || unarmed))))
        b.loot = supply(c,gun,now,radius,unarmed,unarmed || exit ? NULL : leader,leash,local,pickup);
    if(b.loot != -1)
    {
        b.retarget = 0;
        b.goal = nearest(pickup);
        return pickup;
    }
    if(!exit && !leader && !fleeing && waitforgroup(c,b,now))
    {
        b.waiting = true;
        b.retarget = 0;
        b.goal = here;
        return c.state.o;
    }
    if(!exit && !leader && now >= 18000 && now < outbreak_round::PHASE_MS &&
       !b.hubVisited && gun != GUN_ASSAULT && gun != GUN_SNIPER && gun != GUN_SHOTGUN && !fleeing)
    {
        vec hub = hubgoal(c,plan);
        if(c.state.o.dist(hub) > 36)
        {
            b.goal = nearest(hub);
            b.retarget = 0;
            return hub;
        }
        b.hubVisited = true;
    }
    bool investigateShots = plan.style == AGGRESSIVE || (plan.style == OPPORTUNIST && now+2000 < b.hearduntil);
    if(!solo_director::rebuilding && !fleeing && !exit && !b.regroup && !unarmed && investigateShots && now < b.hearduntil &&
       (!leader || leader->state.o.dist(b.heard) <= leash))
    {
        b.retarget = 0;
        b.goal = nearest(b.heard);
        return b.heard;
    }
    if(!exit && !leader && !fleeing && !unarmed)
    {
        b.objective = detourFor(c,plan,now,b.loot);
        if(b.objective != solo_run::NONE)
        {
            vec goal = solo_run::position(b.objective);
            if(b.loot >= 0) goal = vec(sg->sents[b.loot].x,sg->sents[b.loot].y,ents[b.loot].z);
            b.goal = nearest(goal);
            b.retarget = 0;
            return goal;
        }
    }
    if(exit || (candidate >= 0 && !leader))
    {
        vec goal = rallypoint(c,plan,now,candidate,board);
        b.goal = nearest(goal);
        b.retarget = 0;
        if(board || (exit && stageForBoarding(now))) return goal;
    }
    else if(leader)
    {
        if(now >= b.retarget || b.goal < 0 || nodes[b.goal].dist(leader->state.o) > leash)
        {
            playerent *body = getclient(leader->clientnum);
            vec ahead = body ? body->vel : vec(0,0,0);
            float angle = ahead.sqrxy() > .01f ? atan2f(ahead.y,ahead.x) : c.clientnum*137*RAD;
            if(b.role == REAR) angle += 180*RAD;
            if(b.role == SUPPORT) angle += 90*RAD;
            float radius = b.regroup ? 4.f : scout ? 18.f : b.role == SUPPORT ? 8.f : 12.f;
            // Give the human a wider formation on the move. Keep the
            // short supporting routes during combat and rescue recovery.
            if(leader->clientnum<humanPlayers && !local.count && !fleeing && !solorecovery(leader->clientnum))
                radius = max(radius,b.regroup ? 10.f : b.role == SUPPORT ? 12.f : 14.f);
            if(solo_director::conduct[leader->clientnum].level(now)==solo_safety::CAUTIOUS)
                radius = max(radius,16.f);
            b.goal = nearest(offsetpoint(leader->state.o,angle,radius));
            b.retarget = now + (b.regroup ? 650 : 1250);
        }
    }
    else if(now >= b.retarget || b.goal == here)
    {
        float angle = rnd(360)*RAD;
        if(cautious && now < b.hearduntil)
            angle = atan2f(c.state.o.y-b.heard.y,c.state.o.x-b.heard.x);
        b.goal = nearest(offsetpoint(c.state.o,angle,64));
        b.retarget = now + 12000;
    }
    vec goal(nodes[b.goal]);
    goal.z -= 2;
    return goal;
}
