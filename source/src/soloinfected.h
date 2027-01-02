// Included in namespace solo after the Blackwood navigation helpers.
enum { WALKER, STALKER, SCREAMER, BRUTE, APEX, CRAWLER, WALKER_HP = 54,
       WALKER_CAP = solo_population::COMMON, PREDATOR_CAP = solo_population::PREDATORS, POOL = solo_population::TOTAL };
struct infected : farmhand_actor
{
    static constexpr float BASE_RADIUS = 1.f, MELEE_REACH = 3.2f, WINDUP_MARGIN = .35f;
    static constexpr float APEX_RADIUS = 1.65f, APEX_EYE = 8.f, HEAD = 1.45f;
    int retreatUntil = 0, lurkUntil = 0, generation = 0;
    int held = -1, recover = 0, nextLeap = 0, rampage = 0, lastFocus = -1;
    bool spit = false, leaping = false, highSwing = false;
    float travel = 0;
    int hp = 0, kind = WALKER, variant = 0, focus = -1;
    int think = 0, strike = 0, cooldown = 0, forget = 0, distantSince = 0;
    int waveUntil = 0, marchGoal = -1, heardAt = 0, lureUntil = 0, stalledUntil = 0;
    int roamUntil = 0, roamAgain = 0;
    int removeAt = 0, flinchUntil = 0, dodgeUntil = 0, nextDodge = 0;
    enum { HUNT, BRACE, RUSH, RECOVER };
    int bruteState = HUNT, phaseEnd = 0, nextRush = 0, footstep = 0;
    vec heading = vec(0,0,0);
    float flinchSide = 0;
    solo_walker::alarm alarm;
    solo_render::Wounds stains;
    bool falling() const { return !hp && lastmillis < removeAt; }
    vec aim = vec(0,0,0);
    // Remember the support height at the last sighting or sound, including
    // after a downed survivor disappears from view.
    float targetFloor = 0;
    int climbEnd = 0;
    vec climbFrom = vec(0,0,0), climbTo = vec(0,0,0);
    void cancelClimb()
    {
        if(!climbEnd) return;
        o = climbFrom.z < climbTo.z ? climbFrom : climbTo;
        climbEnd = 0;
    }
    enum { DETOUR_LIMIT = 14 };
    vec detour[DETOUR_LIMIT];
    int turns = 0, retry = 0;
    int passSide = 0, passUntil = 0;
    int movingSince = 0;
    vec movingFrom = vec(0,0,0);
};
static infected &zombie(int index)
{
    // Delay playerent construction until weapon definitions are initialized.
    static infected pool[POOL];
    return pool[index];
}

// Share one index between survivor physics and Walker steering.
// Chains store slot + 1 so a zero-filled table represents empty cells.
namespace walker_grid
{
    enum { CELL = 8, SIDE = 1024/CELL };
    static short head[SIDE][SIDE], next[WALKER_CAP];
    static bool dirty = true;
    static int cell(float p) { return clamp(int(p)/CELL,0,int(SIDE)-1); }

    static void rebuild()
    {
        memset(head,0,sizeof(head));
        loopi(WALKER_CAP)
        {
            const infected &w = zombie(i);
            if(!w.hp || w.kind != WALKER) continue;
            short &first = head[cell(w.o.x)][cell(w.o.y)];
            next[i] = first;
            first = i+1;
        }
        dirty = false;
    }

    // Later movers must see the new position even across a cell boundary.
    // Navigation probes never commit a move to this index.
    static void relocate(infected &w, const vec &from)
    {
        short &old = head[cell(from.x)][cell(from.y)], &dest = head[cell(w.o.x)][cell(w.o.y)];
        if(&old == &dest) return;
        const int id = &w-&zombie(0);
        short *link = &old;
        while(*link && *link != id+1) link = &next[*link-1];
        if(!*link) { dirty = true; return; }
        *link = next[id];
        next[id] = dest;
        dest = id+1;
    }

    // Only consider bodies the proposed step closes on. This lets two
    // touching Walkers separate, or file past each other in a narrow gap.
    static const infected *blocker(const infected &w, const vec &to, float margin = 0, bool landing = false)
    {
        if(dirty) rebuild();
        const float gap = 2*infected::BASE_RADIUS+margin;
        float best = gap*gap;
        const infected *found = NULL;
        for(int x = cell(to.x-gap); x <= cell(to.x+gap); ++x)
            for(int y = cell(to.y-gap); y <= cell(to.y+gap); ++y)
                for(int at = head[x][y]; at; at = next[at-1])
                {
                    const infected &other = zombie(at-1);
                    if(&other == &w || !other.hp || other.kind != WALKER ||
                       fabsf(other.o.z-to.z) >= w.eyeheight+other.aboveeye) continue;
                    const float d = vec(to).sub(other.o).sqrxy();
                    if(d < best && (landing || d < vec(w.o).sub(other.o).sqrxy())) { found = &other; best = d; }
                }
        return found;
    }

    // The front ranks screen a distant survivor. Check just the first
    // few bodies along the sight line, using the same live grid as motion.
    // A Walker in close quarters still senses the survivor directly.
    static bool screened(const infected &w, const vec &eye)
    {
        const vec ray = vec(eye).sub(w.o);
        const float length = sqrtf(ray.sqrxy());
        if(length <= 8) return false;
        if(dirty) rebuild();
        const vec dir = vec(ray).div(length);
        const float reach = min(length-1, 10.f);
        const vec end = vec(w.o).add(vec(dir).mul(reach));
        for(int x = cell(min(w.o.x,end.x)-1); x <= cell(max(w.o.x,end.x)+1); ++x)
            for(int y = cell(min(w.o.y,end.y)-1); y <= cell(max(w.o.y,end.y)+1); ++y)
                for(int at = head[x][y]; at; at = next[at-1])
                {
                    const infected &other = zombie(at-1);
                    if(&other == &w || !other.hp || other.kind != WALKER) continue;
                    const vec delta = vec(other.o).sub(w.o);
                    const float along = delta.dotxy(dir);
                    if(along <= 0 || along > reach || delta.sqrxy()-along*along >= other.radius*other.radius) continue;
                    const float z = dir.z*along-delta.z;
                    if(z < other.aboveeye && z > -other.eyeheight) return true;
                }
        return false;
    }

    enum movement { MOVED, QUEUED, OBSTACLE };
    static movement step(infected &w, const vec &direction, float distance, int now, bool chasing)
    {
        if(w.kind != WALKER) return advance(w,direction,distance) ? MOVED : OBSTACLE;
        const vec start = w.o;
        auto move = [&](const vec &dir)
        {
            if(!advance(w,dir,distance)) return OBSTACLE;
            // advance snaps to the floor. A step down can put the Walker
            // within reach of a body that was clear at the old elevation.
            if(w.o.z != start.z && blocker(w,w.o,0,true))
            {
                w.o = start;
                return QUEUED;
            }
            relocate(w,start);
            return MOVED;
        };
        const vec to = vec(start).add(vec(direction).mul(distance));
        const infected *other = blocker(w,to,chasing ? .6f : 0.f);
        if(!other) return move(direction);
        if(!chasing) return QUEUED;

        // Slide around the shoulder ahead. Commit briefly to one side so
        // two almost aligned pursuers don't change sides every substep.
        vec tangent(start.y-other->o.y,other->o.x-start.x,0);
        if(tangent.sqrxy() < .0001f) tangent = vec(-direction.y,direction.x,0);
        const float gap = tangent.magnitude();
        tangent.div(gap);
        const float alignment = tangent.dotxy(direction);
        int side = alignment < 0 ? -1 : 1;
        if(fabsf(alignment) < .2f)
            side = now < w.passUntil ? w.passSide : ((&w-&zombie(0))&1 ? -1 : 1);
        for(int attempt = 0; attempt < 2; ++attempt, side = -side)
        {
            if(side*alignment < -.2f) continue;
            // Blend into the turn before contact, then follow the tangent.
            vec slide = vec(tangent).mul(side);
            if(gap > 2*infected::BASE_RADIUS)
                slide.add(vec(direction).mul((gap-2*infected::BASE_RADIUS)*2)).normalize();
            if(blocker(w,vec(start).add(vec(slide).mul(distance))) || move(slide) != MOVED) continue;
            w.yaw = atan2f(slide.y+direction.y,slide.x+direction.x)/RAD+90;
            w.passSide = side;
            w.passUntil = now+450;
            return MOVED;
        }
        // Don't let the steering margin close a gap that still fits a body.
        return blocker(w,to) ? QUEUED : move(direction);
    }
}

bool collideWalkers(int cn, physent *d, bool spawn, float &headspace, float &hi, float &lo)
{
    using namespace walker_grid;
    // The local player searches for a free spot before SV_SPAWN confirms
    // the new life on the embedded server.
    if(spawn ? d->state != CS_ALIVE : !sololoot::live(cn)) return false;
    if(dirty) rebuild();
    const float radius = d->radius + infected::BASE_RADIUS;
    for(int x = cell(d->o.x-radius); x <= cell(d->o.x+radius); ++x)
        for(int y = cell(d->o.y-radius); y <= cell(d->o.y+radius); ++y)
            for(int at = head[x][y]; at; at = next[at-1])
            {
                infected &w = zombie(at-1);
                // A shot can kill or convert a Walker between movement passes.
                if(w.hp && w.kind == WALKER && plcollide(d,&w,headspace,hi,lo)) return true;
            }
    return false;
}

static bool apexused, interceptExit;
static int laststep, nextscan, firstMover;
static int downSince[SLOTS];

// Share route tables by destination and tie-break across a whole wave.
static route paths[SLOTS];
static int nextpath;
static int pathstep(int here, int goal, bool reverse = false)
{
    loopi(SLOTS) if(paths[i].target == goal && paths[i].reversed == reverse)
        return paths[i].step(here,goal,-1,reverse);
    nextpath = (nextpath + 1) % SLOTS;
    return paths[nextpath].step(here,goal,-1,reverse);
}

// At a fork use the other shortest path when a body is already on the
// preferred landing. The two cached floods have the same destination and
// both follow real graph edges, including stairs and bridge approaches.
static int pursuitstep(const infected &w, int here, int goal)
{
    if(!layered || w.kind!=WALKER) return pathstep(here,goal);
    const bool reverse = (&w-&zombie(0))&1;
    const int first = pathstep(here,goal,reverse);
    if(first<0 || first==goal) return first;
    auto crowded = [&](int node)
    {
        vec center(nodes[node]);
        center.z += w.eyeheight-2;
        return walker_grid::blocker(w,center,0,true)!=NULL;
    };
    if(!crowded(first)) return first;
    const int other = pathstep(here,goal,!reverse);
    return other>=0 && other!=first && !crowded(other) ? other : first;
}

static bool available(client *);
static bool inreach(const infected &,const client &,float,bool blocked=false);
static void investigate(infected &,const vec &,int);
#include "solocontrol.h"

bool protectedFromGrab(int cn)
{
    return cn>=0 && cn<SLOTS && (control[cn].slot>=0 || control[cn].immune>sg->gamemillis);
}

static bool common(int kind) { return kind == WALKER || kind == CRAWLER; }

static bool belowLimit(int kind, int now)
{
    if(kind == WALKER) return true;
    const int phase = clamp(int(outbreak_round::phase(now)),0,2);
    const int limits[][3] = {{WALKER_CAP,WALKER_CAP,WALKER_CAP},{1,2,2},{1,2,2},{0,1,2},{0,0,1},{5,10,14}};
    int count = 0;
    loopi(POOL) if(zombie(i).hp && zombie(i).kind == kind) ++count;
    return count < limits[kind][phase]*(kind == CRAWLER ? solo_population::SCALE : 1);
}

namespace spawn_sites
{
    static void reset();
    static bool sees(int node, const vec &from, const vec &to);
}

#include "soloclimb.h"

void resetinfected()
{
    walker_climb::reset();
    spawn_sites::reset();
    loopi(SLOTS) { minds[i].hearduntil = 0; downSince[i] = 0; }
    loopi(SLOTS) paths[i].target = -1;
    nextpath = 0;
    loopi(POOL) zombie(i).hp = zombie(i).removeAt = zombie(i).climbEnd = 0;
    walker_grid::dirty = true;
    loopi(SLOTS) control[i] = restraint();
    loopi(PREDATOR_CAP) pools[i] = acidpool();
    apexused = interceptExit = false;
    nextscan = laststep = firstMover = 0;
}

static bool available(client *c)
{
    return outbreakfreshposition(c) && !c->life.locked() && !c->outbreakextracted;
}

static bool attackable(client *c)
{
    return outbreakfreshposition(c) && !c->outbreakextracted && !c->life.eliminated &&
           c->state.health > 0 && (!c->life.locked() || c->life.bleedend > sg->gamemillis);
}

static vec bodypoint(const client &c)
{
    vec body(c.state.o);
    body.z += c.life.bleedend ? 1.5f : 3.f;
    return body;
}

static bool safesite(int node, int owner, float height, bool marching = false)
{
    if(node < 0 || node >= nodecount || !clients.inrange(owner) || !available(clients[owner])) return false;
    // Upper decks and stairs are traversal only. The Director places bodies
    // on the street and must never project an elevated offer to ground level.
    if(layered && nodes[node].z != 2) return false;
    vec point(nodes[node]);
    point.z = height;
    if(point.dist(clients[owner]->state.o) > (marching ? 170 : 95)) return false;
    // Deployment rechecks the actual height and every current observer,
    // independent of the cached verdict for the earlier candidate scan.
    auto sees = [&](const vec &eye) { return spawn_sites::sees(node,eye,point); };
    loopv(clients)
    {
        client *c = clients[i];
        if(!outbreakfreshposition(c) || c->outbreakextracted) continue;
        vec eye(c->state.o); eye.z += 4.2f;
        if(eye.dist(point) < (marching ? 105 : 32) || sees(eye)) return false;
    }
    if(camera1 && sees(camera1->o)) return false;
    loopi(POOL) if(zombie(i).hp && zombie(i).o.squareddist(point) < 5*5) return false;
    return true;
}

#include "solopressure.h"
#include "solospawns.h"

static void investigate(infected &w, const vec &foot, int now)
{
    // A shot, siren or injury can draw a Walker off the fixed crossing.
    if(w.marchGoal >= 0) w.waveUntil = min(w.waveUntil,now+30000);
    w.marchGoal = -1;
    w.roamUntil = w.roamAgain = 0;
    w.turns = w.retry = w.movingSince = 0;
    w.target = foot;
    w.target.z += 3;
    w.targetFloor = foot.z;
    w.focus = w.waypoint = -1;
    w.forget = now + 30000;
    w.distantSince = 0;
    w.think = 0;
}

// A shot is a sound at a point in time. No survivor ID or continuously
// refreshed position is stored. Do not pull an attacker off a visible
// target, a hold or a siren, or keep restarting a path for automatic fire.
static void hearfire(const vec &foot, int now)
{
    loopi(WALKER_CAP)
    {
        infected &w = zombie(i);
        if(!w.hp || w.focus>=0 || w.strike || w.held>=0 || w.lureUntil>now ||
           w.lurkUntil>now || now-w.heardAt<900) continue;
        const int range = w.waveUntil>now ? 90 : 42;
        if(w.o.squareddist(foot)>range*range) continue;
        w.heardAt = now;
        if(w.forget<=now || vec(w.target).sub(foot).sqrxy()>6*6 ||
           (layered && fabsf(w.targetFloor-foot.z)>6))
            investigate(w,foot,now);
        w.forget = now + (w.waveUntil>now ? 14000 : 7000);
    }
}

// Return the pool slot for attribution. Spawn orders carry a map node ID,
// which cannot be used to join a later hit to the accepted wave.
static int deploy(int kind, int id, int owner, int now, bool wave, bool marching, int *goals)
{
    if(!clients.inrange(owner) || owner>=SLOTS || !available(clients[owner])) return -1;
    if(kind == -1)
    {
        if(id < 0 || id >= WALKER_CAP) return -1;
        infected &w = zombie(id);
        if(!w.hp || w.forget > now || w.strike || w.held>=0) return -1;
        if(w.lureUntil>now || w.lurkUntil>now) return -1;
        w.waveUntil = wave ? now+30000 : 0;
        w.stalledUntil = 0;
        investigate(w, clients[owner]->state.o, now);
        return id;
    }
    if(kind < WALKER || kind > CRAWLER || !belowLimit(kind,now) || (kind == APEX && (apexused || !outbreak_round::exit_open(now)))) return -1;
    int slot = common(kind) ? 0 : WALKER_CAP;
    const int end = common(kind) ? WALKER_CAP : POOL;
    while(slot < end && (zombie(slot).hp || zombie(slot).falling() || (slot >= WALKER_CAP && pools[slot-WALKER_CAP].until > now))) ++slot;
    if(slot == end) return -1;
    infected &w = zombie(slot);
    w.aboveeye = kind == CRAWLER ? .65f : infected::HEAD;
    w.eyeheight = w.maxeyeheight = kind == CRAWLER ? 1.1f : kind == APEX ? infected::APEX_EYE : kind == BRUTE ? 6.1f : 4.5f;
    w.radius = kind == APEX ? infected::APEX_RADIUS : kind == BRUTE ? 1.4f : kind == CRAWLER ? 1.3f : infected::BASE_RADIUS;
    if(!safesite(id, owner, w.eyeheight + w.aboveeye, marching)) return -1;
    w.o = nodes[id]; w.o.z = w.eyeheight;
    w.vel = vec(0,0,0);
    if(collide(&w, true)) return -1;
    // The owner cannot move during this synchronous batch. Reuse the
    // Director's reverse route only when it reaches that exact goal.
    if(goals[owner]<0) goals[owner] = nearest(clients[owner]->state.o);
    const bool routed = horde_routes::origins[owner]==goals[owner] &&
                        horde_routes::paths[owner].hops[id]!=255;
    if(!routed && pathstep(id,goals[owner])<0) return -1;
    static const int health[] = {WALKER_HP, 120, 160, 350, 1200, 35};
    w.retreatUntil = 0;
    w.climbEnd = 0;
    w.waveUntil = wave && common(kind) ? now+30000 : 0;
    w.stalledUntil = w.heardAt = w.lureUntil = 0;
    w.passUntil = 0;
    w.lurkUntil = !wave && kind == CRAWLER && slot%2 ? now+7000 : 0;
    w.held = w.lastFocus = -1;
    w.nextLeap = w.rampage = w.recover = 0;
    w.alarm = solo_walker::alarm();
    w.spit = w.leaping = false;
    w.kind = kind;
    w.hp = health[kind];
    ++w.generation;
    if(kind == WALKER) walker_grid::dirty = true;
    w.resetanim();
    w.nocorpse = false;
    w.flinchUntil = w.dodgeUntil = w.nextDodge = 0;
    w.stains.clear();
    w.wounds = NULL;
    w.removeAt = 0;
    w.variant = (id + slot) % (sizeof(outbreak_layout::walker_models)/sizeof(const char *));
    w.strike = w.cooldown = 0;
    w.bruteState = infected::HUNT;
    w.phaseEnd = w.nextRush = w.footstep = 0;
    w.clip = ANIM_IDLE;
    w.since = lastmillis;
    investigate(w, clients[owner]->state.o, now);
    if(kind == APEX) apexused = true;
    return slot;
}

// Allow a Predator that has exhausted its search to release its scarce
// slot outside perception range, subject to the normal visibility checks.
static bool abandoned(const infected &w, int now)
{
    if(common(w.kind) || w.forget > now) return false;
    loopv(clients)
    {
        client *c = clients[i];
        if(c->outbreakextracted || c->life.eliminated || c->state.state != CS_ALIVE) continue;
        if(!outbreakfreshposition(c) || vec(c->state.o).sub(w.o).sqrxy() <= 68*68) return false;
    }
    return true;
}

static bool reclaim(infected &w, int id, int now)
{
    if((w.marchGoal >= 0 && w.forget > now) || w.held >= 0 || w.strike || w.focus >= 0 || (!abandoned(w,now) && !EM_ASM_INT({
        return Module.director.distant($0,$1);
    }, w.o.x, w.o.y)))
    {
        w.distantSince = 0;
        return false;
    }
    if(!w.distantSince) w.distantSince = now;
    // The same long sight lines as spawn checks, with no fixed node hint.
    auto seen = [&](const vec &eye) { return spawn_sites::sees(-1,eye,w.o); };
    if(now-w.distantSince < 10000 || (camera1 && seen(camera1->o))) return false;
    loopv(clients)
    {
        if(!outbreakfreshposition(clients[i]) || clients[i]->outbreakextracted) continue;
        vec eye(clients[i]->state.o); eye.z += 4.2f;
        if(seen(eye)) return false;
    }
    w.hp = 0;
    EM_ASM({ Module.director.retired($0,$1); }, id, w.kind);
    return true;
}

#include "solowaves.h"

void directinfected()
{
#ifndef OUTBREAK_AUTHORITY
    const double started = emscripten_get_now();
#endif
    const int now = sg->gamemillis;
    int count = 0;
    if(ready) horde_routes::sample();
    loopi(POOL)
    {
        infected &w = zombie(i);
        if(!w.hp) continue;
        if(now < outbreak_round::DURATION_MS && reclaim(w,i,now)) continue;
        ++count;
        horde_routes::report(w,i,now);
    }
    // Nodes are all in the generator's flood from the highway exit. Offer
    // bounded samples around each occupied sector, then validate again on use.
    const bool scanning = ready && now >= 6000 && now >= nextscan && now < outbreak_round::DURATION_MS && count < POOL;
#ifndef OUTBREAK_AUTHORITY
    const double reported = emscripten_get_now();
#endif
    const bool lazy=scanning && !ob_browser_map::rogues;
    if(scanning)
    {
        nextscan=now+3000;
        const bool crossing=lazy && EM_ASM_INT({return +Module.director.crossingDue();});
        wave_search::begin(now,crossing);
        if(!lazy) wave_search::collect(~0u,0);
    }
#ifndef OUTBREAK_AUTHORITY
    const double scanned=emscripten_get_now();
    wave_search::elapsed=0;
#endif
    const int orders = EM_ASM_INT({
        return Module.director.plan($0 ? getWasmTableEntry($0) : null);
    }, lazy ? wave_search::collect : nullptr);
#ifndef OUTBREAK_AUTHORITY
    const double planned = emscripten_get_now();
#endif
    solo_director::rebuilding = EM_ASM_INT({ return +Module.director.rebuilding(); });
    interceptExit = EM_ASM_INT({ return +Module.director.intercepting(); });
    int crossing = -1, destination = -1, goals[SLOTS];
    loopi(SLOTS) goals[i] = -1;
    if(now < outbreak_round::DURATION_MS) loopi(min(orders, int(POOL)))
    {
        int kind = EM_ASM_INT({ return Module.director.order($0).kind; }, i);
        int id = EM_ASM_INT({ return Module.director.order($0).id; }, i);
        int owner = EM_ASM_INT({ return Module.director.order($0).owner; }, i);
        const bool wave = EM_ASM_INT({ return +Module.director.order($0).wave; }, i);
        const bool marching = wave && !ob_browser_map::rogues && EM_ASM_INT({
            return +!!Module.director.order($0).d.march;
        }, i);
        // At most one traveling pack per scan. Resolve both fixed points
        // once and share the reverse route tables across the whole pack.
        if(marching)
        {
            if(crossing < 0)
            {
                crossing = nearest(vec(EM_ASM_INT({return Module.director.order($0).d.march.via[0];}, i),
                                       EM_ASM_INT({return Module.director.order($0).d.march.via[1];}, i), 0));
                destination = nearest(vec(EM_ASM_INT({return Module.director.order($0).d.march.end[0];}, i),
                                          EM_ASM_INT({return Module.director.order($0).d.march.end[1];}, i), 0));
            }
            if(kind != WALKER || id<0 || id>=nodecount || pathstep(id,crossing)<0 || pathstep(crossing,destination)<0) continue;
        }
        const int slot = deploy(kind, id, owner, now, wave, marching, goals);
        if(slot >= 0 && marching)
        {
            infected &w = zombie(slot);
            investigate(w,nodes[crossing],now);
            w.targetFloor = nodes[crossing].z-2;
            w.marchGoal = destination;
            w.waveUntil = w.forget = now+90000;
        }
        if(slot >= 0) EM_ASM({ Module.director.accept($0,$1); }, i, slot);
    }
#ifndef OUTBREAK_AUTHORITY
    const double deployed = emscripten_get_now();
#endif
    EM_ASM({ Module.director.finish(); });
#ifndef OUTBREAK_AUTHORITY
    // Include the report callback and any synchronous history write. These
    // measurements belong to the presentation frame, never to match state.
    EM_ASM({
        if(Module.onDirectorTiming) Module.onDirectorTiming(!!$0,$1,$2,$3,$4,$5);
    }, int(scanning), reported-started, scanned-reported+wave_search::elapsed, planned-scanned-wave_search::elapsed, deployed-planned, emscripten_get_now()-deployed);
#endif
}

static void alertwalkers(const infected &victim, int now)
{
    const int slot = int(&victim - &zombie(0));
    loopi(WALKER_CAP)
    {
        infected &w = zombie(i);
        if(!w.hp || w.kind != WALKER || i == slot) continue;
        if(!w.alarm.hear(slot,w.o.squareddist(victim.o),now)) continue;
        // Sound gives a location, never a lock on an unseen attacker.
        if(w.focus < 0 && !w.strike)
            investigate(w,vec(victim.o).sub(vec(0,0,victim.eyeheight)),now);
    }
}

static void hurtinfected(infected &w, int damage, const vec &noise, int shooter = 0,
                         const vec *impact = NULL, bool headshot = false, int shotTime = -1)
{
    if(!w.hp || damage <= 0) return;
    int target = -int(&w - &zombie(0)) - 1;
    damage = min(w.hp, damage);
    w.hp -= damage;
    if(w.kind == WALKER) alertwalkers(w,sg->gamemillis);
    solo_event("zombieHit", shooter, target, damage, w.kind);
#ifdef OUTBREAK_AUTHORITY
    if(EM_ASM_INT({ return +!!Module.onImpact; }))
    {
        const vec point=impact ? *impact : w.o;
        const float side=(noise.x-w.o.x)*cosf(w.yaw*RAD)+(noise.y-w.o.y)*sinf(w.yaw*RAD)<0 ? -1 : 1;
        EM_ASM({
            Module.onImpact($0,$1,$2,$3,$4,$5,$6,$7,$8,$9,$10,$11,$12);
        },sg->gamemillis,shooter,-target-1,w.generation,point.x-w.o.x,point.y-w.o.y,
            point.z-w.o.z+w.eyeheight,side,int(headshot),int(!w.hp),w.o.x,w.o.y,shotTime);
    }
#endif
    // Visual recoil never changes targeting, hitboxes, speed or strike timers.
    const float distance = camera1 ? camera1->o.dist(w.o) : 1e9f;
    const bool showHit = humanPlayers == 1 && (shooter == 0 || distance < 60);
    if(showHit)
    {
        const vec point = impact ? *impact : w.o;
        particle_splash(PART_BLOOD, !w.hp && headshot ? 18 : 5, 380, point);
        if(impact && (distance < 20 || (shooter == 0 && player1->scoping))) w.stains.hit(point);
        w.flinchUntil = lastmillis + 180;
        w.flinchSide = (noise.x-w.o.x)*cosf(w.yaw*RAD) + (noise.y-w.o.y)*sinf(w.yaw*RAD) < 0 ? -1 : 1;
    }
    if(w.hp && impact)
    {
        const int now = sg->gamemillis;
        if(w.kind == STALKER && w.held < 0 && !w.strike && now < w.nextDodge && w.hp <= 60)
        {
            w.retreatUntil = now+950;
            w.cooldown = max(w.cooldown,w.retreatUntil);
        }
        if(w.kind == STALKER && !w.strike && now >= w.nextDodge)
        {
            w.dodgeUntil = now+300;
            w.nextDodge = now+1600;
        }
        if(w.kind == CRAWLER && w.held < 0 && !w.strike && now >= w.recover)
        {
            w.animate(ANIM_PAIN);
            w.recover = now+220;
        }
        if(w.kind == SCREAMER && w.strike && (headshot || damage >= 30 ||
           (impact->z >= w.o.z-.3f && impact->z <= w.o.z+.8f)))
        {
            w.strike = w.think = 0;
            w.cooldown = now+1400;
            solo_event("interrupt",shooter,target,1,w.kind);
            w.animate(ANIM_IDLE);
        }
    }
    if(!w.hp)
    {
        w.cancelClimb();
        if(w.held >= 0) releasehold(w.held,sg->gamemillis);
        if(headshot)
        {
            solo_event("headshot", shooter, target, 1, w.kind);
            if(showHit) addgib(&w);
        }
        solo_event("zombieKill", shooter, target, damage, w.kind);
        w.strike = 0;
        w.animate(ANIM_DEATH);
        w.removeAt = lastmillis + 4000;
    }
    else if(w.held < 0 && !w.strike && w.bruteState == infected::HUNT) investigate(w, noise, sg->gamemillis);
}

// The camera ray already ends at the nearest map surface. Only adjust
// convergence for a body actually under the crosshair, never a nearby one.
void converge(const vec &muzzle, vec &end)
{
    const vec eye = camera1->o, ray = vec(end).sub(eye);
    const float length = ray.magnitude();
    if(length < .01f) return;
    float best = 1.f;
    loopi(POOL)
    {
        infected &w = zombie(i);
        float t;
        if(w.hp && infectedintersection(eye,end,w,t) && t > 0 && t < best) best = t;
    }
    loopv(players)
    {
        playerent *p = players[i];
        vec point;
        if(p && p != player1 && p->state == CS_ALIVE && intersect(p,eye,end,&point))
            best = min(best,eye.dist(point)/length);
    }
    if(best >= 1) return;
    // Go slightly inside the surface to avoid a grazing miss, then continue
    // along that line. The weapon applies spread and clips against cover again.
    vec aim = vec(ray).mul(min(1.f,best+.35f/length)).add(eye).sub(muzzle);
    if(aim.dot(ray) <= 0 || aim.squaredlen() < .001f) return;
    end = aim.normalize().mul(end.dist(muzzle)).add(muzzle);
}

static bool hitsHead(const infected &hit, const vec &from, const vec &ray, float best)
{
    // The existing body cylinder still decides the hit. Only a firearm ray
    // passing through the central upper part of it can trigger a headshot.
    vec head(hit.o);
    head.z += hit.aboveeye*.55f;
    if(hit.kind == CRAWLER)
    {
        head.x += sinf(hit.yaw*RAD);
        head.y -= cosf(hit.yaw*RAD);
    }
    const float t = clamp(vec(head).sub(from).dot(ray)/max(ray.squaredlen(),.0001f), best, 1.f);
    return vec(ray).mul(t).add(from).dist(head) <= hit.radius*.65f;
}

#include "soloshotgun.h"

bool hitinfected(client &c, shotevent &shot)
{
    if(shot.gun == GUN_SHOTGUN)
    {
        if(available(&c)) fireShotgun(c,shot);
        return true;
    }
    if(shot.gun == GUN_GRENADE || !available(&c)) return false;
    vec from(shot.from), to(shot.to);
    intersectgeometry(from, to);
    float best = 1.001f;
    infected *hit = NULL;
    loopi(POOL)
    {
        infected &w = zombie(i);
        float t;
        if(!w.hp || !infectedintersection(from, to, w, t) || t >= best) continue;
        if(shot.gun == GUN_KNIFE && from.dist(w.o) > 4.5f) continue;
        hit = &w; best = t;
    }
    if(!hit) return false;
    // A nearer survivor consumes the shot through the normal combat path.
    for(int i = 1; i < c.events.length() && c.events[i].type == GE_HIT; ++i)
    {
        int cn = c.events[i].hit.target;
        float t;
        if(clients.inrange(cn) && getclient(cn) && infectedintersection(from,to,*getclient(cn),t) && t < best) return false;
    }
    vec ray = vec(to).sub(from);
    const vec impact = vec(ray).mul(best).add(from);
    const bool headshot = shot.gun != GUN_KNIFE && hitsHead(*hit,from,ray,best);
    int amount = guns[shot.gun].damage;
    if(headshot) amount *= 2;
    else if(hit->kind == BRUTE && shot.gun != GUN_KNIFE &&
            ray.x*sinf(hit->yaw*RAD)-ray.y*cosf(hit->yaw*RAD) < 0) amount = amount*3/4;
    if(c.clientnum < humanPlayers) solo_event("confirm",c.clientnum,-1,int(headshot),shot.gun);
    const bool leg = hit->kind == WALKER && shot.gun != GUN_KNIFE &&
        impact.z < hit->o.z-hit->eyeheight+1.7f;
    hurtinfected(*hit, amount, c.state.o, c.clientnum,
                 shot.gun == GUN_KNIFE ? NULL : &impact, headshot,shot.millis);
    if(leg && hit->hp && belowLimit(CRAWLER,sg->gamemillis) && rnd(100)<35)
    {
        hit->cancelClimb();
        hit->kind = CRAWLER;
        hit->hp = min(hit->hp,35);
        hit->o.z += 1.1f-hit->eyeheight;
        hit->eyeheight = hit->maxeyeheight = 1.1f;
        hit->aboveeye = .65f;
        hit->radius = 1.3f;
        hit->strike = 0;
        hit->recover = sg->gamemillis+900;
        hit->animate(ANIM_JUMP);
        solo_event("crawl",c.clientnum,-int(hit-&zombie(0))-1,hit->hp,CRAWLER);
    }
    return true;
}

static int walkerNode(const infected &w)
{
    return nearest(vec(w.o.x,w.o.y,layered ? w.o.z-w.eyeheight : 0));
}

// Seeing someone over the edge of a deck does not give a Walker a straight path.
static bool differentFloor(const infected &w)
{
    return layered && fabsf(w.o.z-w.eyeheight-w.targetFloor) > 1.25f;
}

// Survivor positions stay fixed during infected movement. Mark the bands
// within maximum sight range on each axis once per pass. A hit can still
// down or kill a candidate, so track reads live health and body height.
struct sight_index
{
    enum { RANGE = 68, CELL = 16, SIDE = 1024/CELL };
    static_assert(SLOTS<=8*sizeof(unsigned), "One sight mask bit per survivor");
    unsigned x[SIDE] = {}, y[SIDE] = {};
    static int cell(float p) { return clamp(int(p)/CELL,0,int(SIDE)-1); }

    void add(int cn, const vec &foot)
    {
        for(int i=cell(foot.x-RANGE); i<=cell(foot.x+RANGE); ++i) x[i] |= 1u<<cn;
        for(int i=cell(foot.y-RANGE); i<=cell(foot.y+RANGE); ++i) y[i] |= 1u<<cn;
    }

    unsigned candidates(const vec &p) const { return x[cell(p.x)] & y[cell(p.y)]; }
};

static void track(infected &w, int now, unsigned slots = ~0u)
{
    const int previousFocus = w.focus;
    const vec previousTarget = w.target;
    const int previousScan = w.think-240;
    w.think = now + 240;
    const bool wave = now < w.waveUntil;
    const float range = w.kind == WALKER && !wave ? 48 : sight_index::RANGE;
    // Visit slots in client order, then rank stably so a tie still favors
    // the earlier slot. Only trace rays until the first visible survivor.
    struct candidate { float priority; int cn; };
    candidate nearby[SLOTS];
    int count = 0;
    w.focus = -1;
    for(; slots; slots &= slots-1)
    {
        const int i = __builtin_ctz(slots);
        if(!clients.inrange(i)) break;
        if(!attackable(clients[i])) continue;
        vec eye = bodypoint(*clients[i]);
        float distance = eye.dist(w.o);
        if(distance >= range) continue;
        // Draw pressure toward standing defenders, especially immediately
        // after a down. An abandoned casualty remains a valid target.
        float priority = distance;
        if(w.kind == APEX && i == w.lastFocus) priority += 16;
        if(w.kind == STALKER)
        {
            if(control[i].slot>=0 || control[i].immune>now) priority += 32;
            loopvj(clients) if(j!=i && available(clients[j]) && rescueteam(*clients[i],*clients[j]) &&
                clients[i]->state.o.dist(clients[j]->state.o)<24)
            {
                // Judge isolation only from help the Stalker can see.
                const vec ally = bodypoint(*clients[j]);
                if(w.o.squareddist(ally)<range*range && visible(w.o,ally)) { priority += 14; break; }
            }
        }
        if(clients[i]->life.bleedend)
            priority += i < SLOTS && now-downSince[i] < 7000 ? 24.f : 8.f;
        if(priority >= range+32) continue;
        int slot = count++;
        while(slot && nearby[slot-1].priority > priority)
        {
            nearby[slot] = nearby[slot-1];
            --slot;
        }
        nearby[slot] = {priority, i};
    }
    int entry=walker_climb::NORMAL;
    vec approach;
    loopj(count)
    {
        const int i = nearby[j].cn;
        const vec eye = bodypoint(*clients[i]);
        if((w.kind == WALKER && walker_grid::screened(w,eye)) || !visible(w.o,eye)) continue;
        // A visible but inaccessible high perch must not mask a second,
        // reachable survivor. Never use live coordinates after losing sight.
        approach=eye;
        entry=walker_climb::approach(w,clients[i]->state.o,true,approach);
        if(entry==walker_climb::UNREACHABLE) continue;
        if(layered && w.kind==WALKER && ((previousFocus>=0 && i!=previousFocus) ||
           fabsf(w.targetFloor-clients[i]->state.o.z)>1.25f)) w.turns=w.retry=0;
        w.focus = i;
        w.target = eye;
        w.targetFloor = clients[i]->state.o.z;
        // Reaching the far stair can take longer than the usual sight
        // memory. Investigate that last known deck position like a noise.
        // A new visible target still takes priority on every scan.
        const bool overhead=layered && w.kind==WALKER && entry==walker_climb::NORMAL &&
            w.targetFloor>w.o.z+w.aboveeye && !walker_climb::support(w.target,1.1f,w.targetFloor);
        w.forget = now + (overhead ? 30000 : wave ? 14000 : 7000);
        break;
    }
    if(w.marchGoal >= 0)
    {
        // Normal sight and sound take precedence. A lost target cannot
        // send the Walker back to a survivor's updated position.
        if(w.focus >= 0 || now >= w.forget)
        {
            w.marchGoal = -1;
            w.waveUntil = min(w.waveUntil, now+30000);
        }
        else if(!differentFloor(w) && vec(w.o).sub(w.target).sqrxy() <= 3*3)
        {
            const vec &end = nodes[w.marchGoal];
            if(vec(w.o).sub(end).sqrxy() <= 3*3 &&
               (!layered || fabsf(w.o.z-w.eyeheight-(end.z-2)) <= 1.25f))
            {
                w.marchGoal = -1;
                w.forget = w.waveUntil = now;
            }
            else
            {
                w.target = end;
                w.target.z += 3;
                w.targetFloor = end.z-2;
                w.waypoint = -1;
                w.turns = w.retry = 0;
            }
        }
    }
    w.aim = w.target;
    // Some Walkers cut across a visible defender's route. Use consecutive
    // sightings only, give up at cover and close normally at striking range.
    if((wave || interceptExit) && w.kind==WALKER && (&w-&zombie(0))%3==0 && w.waypoint<0 &&
       w.focus>=0 && w.focus==previousFocus && now-previousScan<=500 &&
       (wave || vec(w.target).sub(sg->outbreakexit).sqrxy()<=80*80) && w.o.dist(w.target)>6)
    {
        vec travel = vec(w.target).sub(previousTarget);
        travel.z = 0;
        const float speed = travel.magnitude();
        if(speed>.25f && speed<12)
        {
            vec ahead = vec(w.target).add(travel.mul(min(3.f,9.f/speed)));
            if(visible(w.target,ahead) && visible(w.o,ahead)) w.aim = ahead;
        }
    }
    if(w.kind==STALKER && w.focus>=0 && w.waypoint<0)
    {
        vec offset = vec(w.target).sub(w.o);
        offset.z = 0;
        const float gap = offset.magnitude();
        if(gap>.01f && now<w.retreatUntil)
            w.aim = vec(w.o).sub(offset.mul(9.f/gap));
        else if(gap>13)
        {
            // Approach from one side, abandoning the flank at blocked corners.
            const float side = (&w-&zombie(0))%2 ? 1.f : -1.f;
            vec flank = vec(w.target).add(vec(-offset.y,offset.x,0).mul(side*9.f/gap));
            if(visible(w.o,flank)) w.aim=flank;
        }
    }
    // Follow the graph all the way to each corner. Cutting diagonally to
    // the next nearest node can trap a body against a building or crate.
    const bool changeLevel = differentFloor(w);
    if(w.focus<0 && now<w.forget)
    {
        approach=w.target;
        entry=walker_climb::approach(w,vec(w.target.x,w.target.y,w.targetFloor),false,approach);
    }
    if(entry==walker_climb::UNREACHABLE)
    {
        // No legal approach to this high terrain. Resume ordinary patrol
        // and perception instead of alternating between wall and street.
        w.focus=w.waypoint=-1;
        w.forget=now;
        return;
    }
    // A cart or rail can be above its nearest walkable node. Once on
    // that deck, finish the visible approach instead of repeatedly
    // returning to the last node each time perception runs.
    if(layered && w.kind==WALKER && changeLevel && w.focus>=0 &&
       w.targetFloor>w.o.z-w.eyeheight && w.targetFloor<=w.o.z+w.aboveeye &&
       entry==walker_climb::NORMAL && vec(w.target).sub(w.o).sqrxy()<=12*12)
    {
        const int landing=nearest(vec(w.target.x,w.target.y,w.targetFloor));
        if(fabsf(nodes[landing].z-2-(w.o.z-w.eyeheight))<=1.25f)
        {
            w.waypoint=-1;
            w.aim=w.target;
            return;
        }
    }
    if(entry==walker_climb::DIRECT)
    {
        w.waypoint = -1;
        w.aim = approach;
        return;
    }
    // A fresh focus passed this exact sight check above. Remembered sounds
    // and last sightings still need a ray from the Walker's current position.
    if(now < w.forget && (entry>=0 || w.waypoint >= 0 || changeLevel ||
                          (w.focus < 0 && !visible(w.o,w.target))))
    {
        if(w.waypoint < 0) w.waypoint = walkerNode(w);
        // A neighbor can occupy the exact corner. Once alongside it, take
        // the next leg, still subject to normal wall and step collision.
        const float arrival = w.kind == WALKER && now < w.passUntil ? 2.5f : .5f;
        if(vec(nodes[w.waypoint]).sub(w.o).sqrxy() < arrival*arrival &&
           (!layered || fabsf(nodes[w.waypoint].z-2-(w.o.z-w.eyeheight)) <= 1.25f))
        {
            const int goal = entry>=0 ? entry : nearest(vec(w.target.x,w.target.y,layered ? w.targetFloor : 0));
            // On a landing the target can reappear across open air. Finish
            // the turn on the graph before steering directly for the last step.
            const bool direct = entry<0 && w.focus >= 0 && (!layered ||
                (!changeLevel && vec(w.target).sub(w.o).sqrxy() <= horde_routes::STEP*horde_routes::STEP));
            w.waypoint = w.waypoint == goal || direct ? -1 : pursuitstep(w,w.waypoint,goal);
        }
        if(w.waypoint >= 0) w.aim = nodes[w.waypoint];
    }
}

// The Walker rig uses the pain and jump channels for two faster run cycles.
// Wound speed persists even after a sound alert expires.
struct pursuit
{
    float speed;
    int clip;
};

static pursuit gait(const infected &w)
{
    if(w.kind == CRAWLER) return w.focus>=0 && w.o.dist(w.target)<10 ?
        pursuit{7.5f,ANIM_CROUCH_WALK} : pursuit{3.5f,ANIM_RUN};
    if(w.kind == APEX && w.rampage > sg->gamemillis) return {10.f,ANIM_RUN};
    if(w.kind != WALKER) return {w.kind == STALKER ? 12.f : 7.f, ANIM_RUN};
    if(w.hp <= WALKER_HP/3) return {10.4f, ANIM_JUMP};
    if(!ob_browser_map::rogues && sg->gamemillis < w.waveUntil) return {9.36f, ANIM_PAIN};
    if(w.hp < WALKER_HP || w.alarm.running(sg->gamemillis) || sg->gamemillis < w.waveUntil) return {8.32f, ANIM_PAIN};
    return {5.2f, ANIM_RUN};
}

static bool finalLedge(const infected &w)
{
    return layered && w.kind==WALKER && w.focus>=0 &&
        w.targetFloor>w.o.z-w.eyeheight+1.25f && w.targetFloor<=w.o.z+w.aboveeye &&
        vec(w.target).sub(w.o).sqrxy()<=12*12;
}

// A queue can mask a solid obstacle, or push its leader just past
// a turn. Only skip a turn if the next leg clears the full footprint.
static bool clearLeg(const infected &w, vec delta)
{
    const float gap=sqrtf(delta.sqrxy());
    if(gap<.01f) return true;
    const int steps=int(ceilf(gap*2));
    delta.z=0;
    delta.div(float(steps));
    physent probe;
    probe.type=ENT_CAMERA;
    probe.radius=w.radius;
    probe.eyeheight=w.eyeheight;
    probe.aboveeye=w.aboveeye;
    probe.o=w.o;
    loopi(steps)
    {
        probe.o.add(delta);
        if(collide(&probe,true) || fabsf(probe.o.z-w.o.z)>.01f) return false;
    }
    return true;
}

// A blocked diagonal can leave a fraction of a unit between the
// Walker and a reachable rail corner. Slide along either open axis,
// shortening the final stride instead of snapping to a contact point.
static bool closeOnRail(infected &w, const vec &dir, float step)
{
    if(!finalLedge(w) || w.turns || w.waypoint>=0 || vec(w.target).sub(w.o).sqrxy()>6*6) return false;
    const vec from=w.o;
    const int first=fabsf(dir.x)>fabsf(dir.y) ? 0 : 1;
    for(float stride=step; stride>.001f; stride*=.5f) loopi(2)
    {
        const int axis=first^i;
        if(fabsf(w.target[axis]-from[axis])<stride) continue;
        vec slide(0,0,0);
        slide[axis]=w.target[axis]>from[axis] ? 1 : -1;
        if(!advance(w,slide,stride)) continue;
        if(w.o.z==from.z && !walker_grid::blocker(w,w.o,0,true))
        {
            walker_grid::relocate(w,from);
            return true;
        }
        w.o=from;
    }
    return false;
}

// Sight rays can clear a post that blocks a body. Search only after a
// collision, using the same radius, headroom and step rules as movement.
// Keep the short route across perception updates so we finish rounding it.
static bool detour(infected &w, int &searches)
{
    // A rail behind a cart may require backing away before getting
    // closer. Allow a longer search only on a blocked final approach.
    const bool ledge=finalLedge(w);
    const int limit = infected::DETOUR_LIMIT, size = 2*limit+1, capacity = 160;
    struct cell { vec pos; int x, y, parent, depth, dir; };
    static cell queue[3*capacity];
    bool seen[2*size][2*size] = {};
    // Charge the extended search against the same per-tick cell budget.
    const int cost=ledge ? min(3,searches) : 1;
    searches-=cost;
    const int radius=ledge ? 2*limit : limit, budget=cost*capacity;
    const vec start(w.o), velocity(w.vel);
    const bool floor = w.onfloor;
    // A graph node itself can overlap a thin prop.
    const bool bypass = w.focus >= 0 || vec(w.aim).sub(start).sqrxy() < 6.25f;
    const vec goal = bypass ? w.target : w.aim;
    const vec dirs[] = {vec(1,0,0), vec(-1,0,0), vec(0,1,0), vec(0,-1,0)};
    queue[0] = {start, radius, radius, -1, 0, -1};
    seen[radius][radius] = true;
    float best = vec(goal).sub(start).sqrxy();
    const float close = ledge ? 0.f : max(0.5f, sqrtf(best)-4);
    int end = 1, winner = 0;
    for(int i = 0; i < end && best > close*close; ++i)
    {
        const cell &from = queue[i];
        if(from.depth == radius || end == budget) break;
        for(int d = 0; d < 4 && end < budget; ++d)
        {
            const int x = from.x + int(dirs[d].x);
            const int y = from.y + int(dirs[d].y);
            if(seen[x][y]) continue;
            seen[x][y] = true;
            w.o = from.pos;
            if(!advance(w,dirs[d],1)) continue;
            queue[end] = {w.o, x, y, i, from.depth+1, d};
            float distance = vec(goal).sub(w.o).sqrxy();
            if(ledge && distance<=4*4 && inreach(w,*clients[w.focus],infected::MELEE_REACH-infected::WINDUP_MARGIN))
            {
                winner=end;
                best=0;
                break;
            }
            if(distance < best) { best = distance; winner = end; }
            ++end;
        }
    }
    w.o = start;
    w.vel = velocity;
    w.onfloor = floor;
    // Store just the corners, in reverse order.
    for(int i = winner, dir = -1; i > 0; i = queue[i].parent)
    {
        if(queue[i].dir != dir)
        {
            if(w.turns==limit) { w.turns=0; return false; }
            w.detour[w.turns++] = queue[i].pos;
        }
        dir = queue[i].dir;
    }
    if(w.turns && bypass) w.waypoint = -1;
    return w.turns > 0;
}

// Use the current target and floor for both windup and impact. Infected
// positions are at eye height, whereas server survivor positions are feet.
static bool inreach(const infected &w, const client &victim, float reach, bool blocked)
{
    vec origin(w.o);
    origin.z += 3.f - w.eyeheight;
    vec body = bodypoint(victim);
    if(origin.squareddist(body) <= reach*reach && visible(origin,body)) return true;
    // A survivor standing on the very lip can physically block the landing.
    // A Walker can swipe exposed ankles, with the normal range and windup.
    if(w.kind!=WALKER || !ob_browser_map::checkpoint || victim.life.bleedend ||
       victim.state.o.z <= w.o.z-w.eyeheight+1.25f || victim.state.o.z > w.o.z+w.aboveeye) return false;
    vec ankle(victim.state.o);
    ankle.z += .6f;
    // On a narrow raised hull the center of the survivor can be beyond
    // the lip. Aim at the exposed near side of the standing body, keeping
    // the same range and a fresh unobstructed ray at both ends of a swing.
    if(layered && !walker_climb::support(victim.state.o,1.1f,victim.state.o.z))
    {
        const playerent *d=getclient(victim.clientnum);
        vec toward=vec(w.o).sub(ankle);
        toward.z=0;
        const float gap=toward.magnitude();
        // A solid lip can stop the last step inside swipe range but
        // outside the usual safety margin. Commit the swing there and
        // still require contact when it lands.
        const float contact=blocked ? infected::MELEE_REACH : reach;
        if(d && d->onfloor && gap>d->radius && gap<=contact+d->radius)
        {
            vec side=vec(ankle).add(toward.mul(d->radius/gap));
            side.z=clamp(w.o.z,ankle.z,body.z);
            if(w.o.squareddist(side)<=contact*contact && visible(w.o,side)) return true;
        }
    }
    if(w.o.squareddist(ankle)>reach*reach || !visible(w.o,ankle)) return false;
    vec end(ankle);
    if(!layered) sololoot::clipShot(w.o,end);
    return end.dist(ankle)<.15f;
}

static void bruteSound(const infected &w, int cue)
{
    if(!player1 || player1->state != CS_ALIVE) return;
    const float volume = 1-w.o.dist(player1->o)/(cue == 0 ? 32.f : 56.f);
    if(volume > 0) EM_ASM({ if(Module.onBrute) Module.onBrute($0,$1); },cue,volume);
}

static bool walkableStep(const playerent &, const vec &, physent &, int);

// Lock the direction at the roar. A sidestep can evade the entire charge.
static bool bruteAction(infected &w, int slot, int now, int elapsed)
{
    if(w.bruteState == infected::RECOVER)
    {
        if(now < w.phaseEnd) return true;
        w.bruteState = infected::HUNT;
        w.think = 0;
    }
    if(w.bruteState == infected::HUNT)
    {
        if(now >= w.think) track(w,now);
        if(w.focus < 0 || now < w.cooldown) return false;
        vec dir = vec(w.target).sub(w.o);
        dir.z = 0;
        float range = dir.magnitude();
        if(range > 20 || (range > 5 && now < w.nextRush)) return false;
        w.heading = range > .01f ? dir.div(range) : vec(0,1,0);
        // A clear sightline over cover need not fit the Brute. Keep
        // pursuing around a blocked start and retry on the next sighting.
        if(range > 5)
        {
            physent probe;
            const vec step = vec(w.heading).mul(.3f);
            if(!walkableStep(w,step,probe,3)) { w.nextRush = w.think; return false; }
        }
        w.yaw = atan2f(w.heading.y,w.heading.x)/RAD+90;
        w.turns = w.movingSince = 0;
        w.bruteState = infected::BRACE;
        w.phaseEnd = now + (range > 5 ? 1150 : 700);
        w.waypoint = -1;
        w.animate(range > 5 ? ANIM_CROUCH_IDLE : ANIM_JUMP);
        bruteSound(w,1);
        solo_event("attempt",-(slot+1),w.focus,1,BRUTE);
        // Zero heading marks a stationary ground slam.
        if(range <= 5) w.heading = vec(0,0,0);
        return true;
    }
    if(w.bruteState == infected::BRACE)
    {
        if(now < w.phaseEnd) return true;
        w.bruteState = infected::RUSH;
        w.phaseEnd = now+1250;
        if(w.heading.squaredlen() > 0) w.animate(ANIM_ATTACK);
    }
    bool slam = w.heading.squaredlen() == 0;
    if(!slam)
    {
        for(float travel = elapsed*.016f; travel > 0 && now < w.phaseEnd; )
        {
            const float step = min(.3f,travel);
            if(!advance(w,w.heading,step)) { w.phaseEnd = now; break; }
            travel -= step;
            loopv(clients) if(attackable(clients[i]) && inreach(w,*clients[i],3.2f)) { slam = true; break; }
            if(slam) break;
        }
        if(!slam && now < w.phaseEnd) return true;
        w.nextRush = now+5000;
    }
    bruteSound(w,2);
    bool hit = false;
    if(slam) loopv(clients)
    {
        client &c = *clients[i];
        if(!attackable(&c) || !inreach(w,c,6)) continue;
        vec away = vec(c.state.o).sub(w.o);
        away.z = 0;
        if(away.squaredlen() > .001f) away.normalize();
        away.z = .45f;
        if(playerent *d = getclient(i)) d->vel.add(away.mul(2.2f));
        solo_attacker = -(slot+1);
        solo_attackkind = -(BRUTE+1);
        serverdamage(&c,NULL,28,GUN_PISTOL,false);
        solo_attacker = solo_attackkind = 0;
        hit = true;
    }
    w.bruteState = infected::RECOVER;
    w.phaseEnd = now+(hit ? 950 : 2300);
    w.cooldown = now+1700;
    if(!hit) w.animate(ANIM_PAIN);
    else if(w.heading.squaredlen() > 0) w.animate(ANIM_IDLE);
    return true;
}


// Idle movement never claims a target, prolongs an alert, or spends one
// of the detour searches needed by infected chasing a survivor.
static void wander(infected &w, int now, int elapsed)
{
    w.waypoint = -1;
    w.turns = w.movingSince = 0;
    if(now >= w.roamAgain)
    {
        w.yaw = rnd(360);
        w.roamUntil = now+1600+rnd(3200);
        w.roamAgain = w.roamUntil+300+rnd(1200);
    }
    if(now >= w.roamUntil) { w.animate(ANIM_IDLE); return; }
    const float angle = (w.yaw-90)*RAD;
    const vec direction(cosf(angle),sinf(angle),0);
    float left = elapsed*(w.kind == CRAWLER ? .0014f : .0024f);
    while(left > 0)
    {
        const float step = min(left,.2f);
        if(walker_grid::step(w,direction,step,now,false) != walker_grid::MOVED)
        {
            w.roamUntil = now;
            w.roamAgain = now+150+rnd(350);
            w.animate(ANIM_IDLE);
            return;
        }
        left -= step;
    }
    w.animate(w.kind == CRAWLER ? ANIM_CROUCH_WALK : ANIM_RUN);
}

static void moveinfected(int now)
{
    const int elapsed = clamp(now-laststep,0,250);
    laststep = now;
    updatecontrol(now);
    sight_index targets;
    for(int i = 0; i < SLOTS && i < clients.length(); ++i)
    {
        if(attackable(clients[i])) targets.add(i,clients[i]->state.o);
        if(!clients[i]->life.bleedend) downSince[i] = 0;
        else if(!downSince[i]) downSince[i] = now;
    }
    // Resume after the last search if a crowd exhausted the previous
    // frame's budget. Low-numbered actors cannot starve the rest.
    int searches = 4;
    const int first = firstMover;
    for(int offset = 0; offset < POOL; ++offset)
    {
        const int i = (first + offset) % POOL;
        infected &w = zombie(i);
        if(!w.hp) continue;
        if(w.climbEnd) { walker_climb::update(w,now); continue; }
        if(w.held >= 0 || w.recover > now || pounce(w,i,now,elapsed)) continue;
        if(w.kind == BRUTE)
        {
            if(bruteAction(w,i,now,elapsed)) continue;
            if(now >= w.footstep && now < w.forget && vec(w.aim).sub(w.o).sqrxy() > 16)
            {
                w.footstep = now+480;
                bruteSound(w,0);
            }
        }
        const bool ranged = w.kind == SCREAMER;
        const float reach = ranged ? 24 : w.kind == APEX ? 9 : w.kind == BRUTE ? 4 : infected::MELEE_REACH;
        if(w.strike)
        {
            if(now < w.strike)
            {
                if(w.kind == APEX && w.strike-now <= 600) w.animate(ANIM_ATTACK);
                continue;
            }
            w.strike = w.think = 0;
            if(ranged)
            {
                if(w.spit)
                {
                    acidpool &pool = pools[i-WALKER_CAP];
                    pool.foot = w.target;
                    pool.foot.z -= 3;
                    pool.until = now+4200;
                    w.animate(ANIM_JUMP);
                }
                else { rally(w,now); w.animate(ANIM_ATTACK); }
                w.spit = !w.spit;
                w.recover = now+800;
                w.cooldown = now+2600;
                continue;
            }
            if(w.kind == APEX)
            {
                rally(w,now);
                w.lastFocus = w.focus;
                w.rampage = now+4600;
            }
            static const int damage[] = {solo_walker::HIT_DAMAGE,20,0,28,40,10};
            loopvj(clients)
            {
                if((w.kind != APEX && j != w.focus) || !attackable(clients[j]) || !inreach(w,*clients[j],reach)) continue;
                // A Walker already swinging at chest height misses a survivor
                // who fell during the windup. The swing still costs its cooldown.
                if(w.kind == WALKER && w.highSwing && clients[j]->life.bleedend) continue;
                if(w.kind == APEX)
                {
                    vec away = vec(clients[j]->state.o).sub(w.o);
                    away.z = 0;
                    if(away.squaredlen()>.001f) away.normalize();
                    away.z = .55f;
                    if(playerent *d = getclient(j)) d->vel.add(away.mul(2.6f));
                }
                infectedhit(i,j,damage[w.kind]);
                if(w.kind == CRAWLER) restrain(i,j,now);
            }
            w.cooldown = now+(common(w.kind) ? solo_walker::COOLDOWN_MS : w.kind==APEX ? 1150 : 1700);
            if(w.held >= 0) continue;
        }
        const bool scanned=now >= w.think;
        if(scanned) track(w,now,targets.candidates(w.o));
        // Reaching an old sighting or sound can precede its timeout.
        if(w.focus < 0 && w.marchGoal < 0 && w.lureUntil <= now && w.lurkUntil <= now &&
           w.forget > now && !differentFloor(w))
        {
            // A remembered shot can end under another Walker. Once close
            // enough to see that spot, stop queuing for its exact center.
            const float gap = vec(w.o).sub(w.target).sqrxy();
            if(gap < .16f || (layered && w.kind==WALKER && gap<6*6 &&
               walker_grid::blocker(w,w.target,0,true) && visible(w.o,w.target))) w.forget = now;
        }
        if(now >= w.forget)
        {
            if(now < w.lurkUntil || now < w.lureUntil) w.animate(ANIM_IDLE);
            else wander(w,now,elapsed);
            continue;
        }
        w.roamUntil = w.roamAgain = 0;
        if(w.lurkUntil > now)
        {
            if(w.focus<0 || w.o.dist(w.target)>12) { w.animate(ANIM_IDLE); continue; }
            w.lurkUntil = 0;
        }
        if(now >= w.retreatUntil && clients.inrange(w.focus) && attackable(clients[w.focus]))
        {
            const int cn = w.focus;
            const bool leap = w.kind==STALKER && now>=w.nextLeap && now>=w.cooldown &&
                available(clients[cn]) && control[cn].slot<0 && now>=control[cn].immune;
            if(inreach(w,*clients[cn],leap ? 13.f : reach-infected::WINDUP_MARGIN,
                       !w.turns && w.retry>now))
            {
                w.turns = w.movingSince = 0;
                w.target = bodypoint(*clients[cn]);
                w.targetFloor = clients[cn]->state.o.z;
                vec facing = vec(w.target).sub(w.o);
                facing.z = 0;
                w.yaw = atan2f(facing.y,facing.x)/RAD + 90;
                if(w.kind != BRUTE && now >= w.cooldown)
                {
                    if(leap)
                    {
                        w.leaping = true;
                        w.travel = max(0.f,facing.magnitude()-2.7f);
                        if(w.travel>0) w.heading = facing.normalize();
                    }
                    w.highSwing = w.kind == WALKER && !clients[cn]->life.bleedend;
                    const bool windup = ranged || leap || w.kind==APEX;
                    w.strike = now+(w.kind==APEX ? (now<w.rampage ? 1150 : 2000) : ranged ? 1000 : leap ? 900 : 400);
                    w.animate(windup ? ANIM_CROUCH_IDLE : ANIM_ATTACK);
                    warning(w,cn,i,now);
                }
                else w.animate(ANIM_IDLE);
                continue;
            }
        }
        // A normal corner, attack or completed investigation is not a stall.
        // Measure net displacement to catch repeated back-and-forth retries.
        if(!w.movingSince || vec(w.o).sub(w.movingFrom).sqrxy() > 1.f)
        {
            w.movingSince = now;
            w.movingFrom = w.o;
        }
        else if(now - w.movingSince >= 2000)
        {
            w.stalledUntil = now+2500;
            solo_event("stall", -(i+1), w.focus, now-w.movingSince, w.kind);
            w.movingSince = now;
            w.waypoint = -1;
            w.turns = w.retry = w.think = 0;
        }
        const pursuit pace = gait(w);
        float left = elapsed*pace.speed*.001f;
        while(left > 0)
        {
            vec delta = vec(w.turns ? w.detour[w.turns-1] : w.aim).sub(w.o);
            delta.z = 0;
            float dist = delta.magnitude();
            if(dist < (w.turns ? .01f : .4f))
            {
                if(w.turns)
                {
                    if(--w.turns) continue;
                    w.think = 0;
                    break;
                }
                if(w.waypoint >= 0) w.think = 0;
                else w.movingSince = 0;
                w.animate(ANIM_IDLE);
                break;
            }
            w.yaw = atan2f(delta.y,delta.x)/RAD + 90;
            const float step = min(left, min(dist, pace.speed*.025f));
            delta.div(dist);
            if(w.kind == STALKER && now >= w.retreatUntil && now < w.dodgeUntil && !w.turns)
            {
                vec sidestep(-delta.y,delta.x,0);
                if(i & 1) sidestep.mul(-1);
                if(advance(w,sidestep,step)) { w.animate(ANIM_RUN); left -= step; continue; }
                w.dodgeUntil = 0;
            }
            auto motion = walker_grid::step(w,delta,step,now,true);
            if(motion!=walker_grid::MOVED && scanned && finalLedge(w)) walker_climb::checkOverhang(w,now);
            if(motion==walker_grid::QUEUED && scanned && finalLedge(w))
            {
                if(w.turns>1 && dist<1.5f && clearLeg(w,vec(w.detour[w.turns-2]).sub(w.o)))
                {
                    --w.turns;
                    continue;
                }
                if(!w.turns && !clearLeg(w,vec(delta).mul(step))) motion=walker_grid::OBSTACLE;
            }
            if((motion==walker_grid::OBSTACLE || (motion==walker_grid::QUEUED && scanned)) &&
               closeOnRail(w,delta,step))
            {
                w.animate(pace.clip);
                left-=step;
                continue;
            }
            if(motion == walker_grid::QUEUED)
            {
                if(scanned && walker_climb::queued(w,step,now)) break;
                // A moving queue isn't a wall. Keep the current route and
                // leave the limited detour searches for actual geometry.
                w.movingSince = 0;
                w.animate(ANIM_IDLE);
                break;
            }
            if(motion == walker_grid::OBSTACLE)
            {
                w.turns = 0;
                if(walker_climb::begin(w,delta,step,now)) break;
                if(now >= w.retry && searches > 0)
                {
                    w.retry = now + 240;
                    const bool found=detour(w,searches);
                    if(!searches) firstMover = (i+1) % POOL;
                    if(found) continue;
                    if(w.waypoint < 0) w.waypoint = walkerNode(w);
                    w.think = 0;
                }
                w.animate(ANIM_IDLE);
                break;
            }
            w.animate(pace.clip);
            left -= step;
        }
    }
    showcontrol(now);
}
