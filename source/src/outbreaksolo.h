#include "solocombat.h"
#include "solosupply.h"
#include "solowalker.h"
#include "solopopulation.h"
// Included only by the browser solo build's embedded mode 22 server.
// Slot zero is the local browser. CPU slots share its map and physics, but have
// their own server weapons, team membership, life timers and extraction state.
#include "solorender.h"
#include "stalker.h"
#include "predator.h"
#include <emscripten/emscripten.h>

namespace solo
{
    enum { MAX_NODES = 32767, SLOTS = solo_pacts::PLAYERS };
    static int nodecount;
    static vec nodes[MAX_NODES];
    // Blackwood waypoints are two units above their supporting floor.
    // Flat packs retain the original fast paths, including the Desert profile.
    static bool layered = false;
    static vector<int> offsets;
    static vector<short> incoming;
    static short queue[MAX_NODES];

    #include "soloroutegrid.h"

    struct route
    {
        int target, avoided = -1;
        bool reversed = false;
        vector<short> next, frontier;
        int head = 0, tail = 0;
        route() : target(-1) {}

        int step(int here, int goal, int avoid = -1, bool reverse = false)
        {
            if(target != goal || avoided != avoid || reversed != reverse)
            {
                target = goal;
                avoided = avoid;
                reversed = reverse;
                if(next.empty()) { next.pad(nodecount); frontier.pad(nodecount); }
                loopi(nodecount) next[i] = -1;
                next[goal] = frontier[0] = goal;
                head = 0;
                tail = 1;
            }
            // A nearby pursuer needs only the first few layers. Finish each
            // adjacency list so later requests resume the same FIFO search.
            while(next[here] < 0 && head < tail)
            {
                int at = frontier[head++];
                for(int j = offsets[at]; j < offsets[at+1]; ++j)
                {
                    // Reverse the tie-break only. Both searches still take
                    // the fewest edges, including on a directed graph.
                    int from = incoming[reverse ? offsets[at]+offsets[at+1]-1-j : j];
                    if(next[from] >= 0 || from == avoid) continue;
                    next[from] = at;
                    frontier[tail++] = from;
                }
            }
            return next[here];
        }
    };
    static route patrol[SLOTS], extraction;
    static bool ready = false;

    struct brain
    {
        solo_run::task objective = solo_run::NONE;
        int think, shot, goal, next, retarget, check, sequence, loot = -1;
        solo_combat::attacker incoming;
        solo_supply::search search;
        int spawned = 0;
        bool armed = false;
        int hearduntil = 0, sidestepUntil = 0;
        int noise[6] = {}, cursor = 0, cover = -1, coverUntil = 0, retreatUntil = 0;
        int fallback = -1, regroupUntil = 0;
        int retryRetreat = 0;
        int progressAt = -1, avoided = -1, avoidUntil = 0, detourUntil = 0;
        vec anchor = vec(0,0,0), detour = vec(0,0,0);
        vec abandoned = vec(0,0,0);
        int hold = 0, sample = 0, flankUntil = 0;
        int jumpUntil = 0, jumpRetry = 0;
        float jumpFrom = 0;
        bool runup = false;
        int role = 0, formationAt = 0, waitUntil = 0, waitAgain = 0;
        int patient = -1, guard = -1, retryRescue = 0, unsafeBody = -1, following = -1;
        bool regroup = false, hubVisited = false, waiting = false;
        const char *action = NULL;
        vec heading = vec(0,0,0), flank = vec(0,0,0), heard, previous;
        brain() : think(0), shot(0), goal(-1), next(-1), retarget(0), check(0), sequence(-1), previous(0,0,0) {}
    };
    static brain minds[SLOTS];

    void underfire(int victim, int attacker)
    {
        if(victim > 0 && victim < SLOTS) minds[victim].incoming.hit(attacker,sg->gamemillis);
    }

    static void hearfire(const vec &foot, int now);
    void hearshot(const client &shooter)
    {
        hearfire(shooter.state.o,sg->gamemillis);
        if(shooter.clientnum >= humanPlayers) solo_event("cpuShot",shooter.clientnum,-1,0,0);
        // Store a point in time, never a reference to a moving opponent.
        for(int i = humanPlayers; i < clients.length() && i < SLOTS; ++i)
        {
            const client &listener = *clients[i];
            if(listener.life.locked()) continue;
            float distance = listener.state.o.dist(shooter.state.o);
            if(rescueteam(listener,shooter))
            {
                brain &b = minds[i];
                if(distance <= 40) { b.noise[b.cursor] = sg->gamemillis; b.cursor = (b.cursor+1)%6; }
                continue;
            }
            if(distance > 120) continue;
            minds[i].heard = shooter.state.o;
            minds[i].hearduntil = sg->gamemillis + 4000;
        }
    }

    static void load()
    {
        stream *file = openfile(ob_browser_map::checkpoint ? "checkpoint.routes" : "desert.routes", "rb");
        if(!file || file->read(&nodecount, sizeof(nodecount)) != sizeof(nodecount) ||
           nodecount <= 0 || nodecount > MAX_NODES) fatal("Invalid solo route count");
        int edges = 0;
        if(file->read(&edges, sizeof(edges)) != sizeof(edges) || edges < 1 || edges > nodecount * 64)
            fatal("Invalid solo edge count");
        int points = nodecount * sizeof(vec), indexbytes = (nodecount+1) * sizeof(int), bytes = edges * sizeof(short);
        if(file->read(nodes, points) != points || file->read(offsets.pad(nodecount+1), indexbytes) != indexbytes ||
           file->read(incoming.pad(edges), bytes) != bytes) fatal("Incomplete solo routes");
        if(offsets[0] || offsets[nodecount] != edges) fatal("Invalid solo index");
        loopi(nodecount) if(offsets[i] > offsets[i+1]) fatal("Unordered solo index");
        loopi(edges) if(incoming[i] < 0 || incoming[i] >= nodecount) fatal("Invalid solo edge");
        delete file;
        layered = false;
        if(ob_browser_map::checkpoint) loopi(nodecount) if(nodes[i].z != 2)
        {
            layered = true;
            break;
        }
        horde_routes::index();
        ready = true;
    }

    static int nearest(const vec &foot)
    {
        vec center(foot);
        center.z += 2;
        float best = 1e10f;
        int choice = 0;
        if(layered)
        {
            // No point outside these cells can be closer than two cell
            // widths. Preserve the full scan's node-id tie break at forks.
            using namespace horde_routes;
            nearby(center,2,[&](int n)
            {
                const float d=center.squareddist(nodes[n]);
                if(d<best || (d==best && n<choice)) { best=d; choice=n; }
            });
            if(best<4*STEP*STEP) return choice;
            // An equally distant, earlier node may lie outside the grid window.
            best=1e10f;
        }
        loopi(nodecount)
        {
            float distance = center.squareddist(nodes[i]);
            if(distance < best) { best = distance; choice = i; }
        }
        return choice;
    }

    static bool visible(const vec &from, const vec &to)
    {
        vec end(to);
        intersectgeometry(from, end);
        // Raised decks use native CLIP volumes, outside the terrain ray.
        if(layered)
        {
            if(end.dist(to)>=.15f) return false;
            sololoot::clipShot(from,end);
        }
        return end.dist(to) < .15f;
    }

    static bool advance(farmhand_actor &, const vec &, float);
    #include "soloinfected.h"
}

#include "solomissions.h"

// Resolve at the physics position, even if the thrower has switched weapons.
static void grenadeBlast(const vec &origin, int owner)
{
    if(!solo_director::enabled() || !clients.inrange(0) || intermission) return;
    const auto damage = [&](const vec &body)
    {
        float distance = origin.dist(body);
        if(distance >= EXPDAMRAD || !solo::visible(origin,body)) return 0;
        return int(guns[GUN_GRENADE].damage*(1-distance/EXPDAMRAD));
    };
    EM_ASM({ if(Module.director) Module.director.activity($0,$1,$2,false); }, sg->gamemillis, origin.x, origin.y);
    loopi(solo::POOL)
    {
        solo::infected &w = solo::zombie(i);
        if(!w.hp) continue;
        vec body(w.o); body.z -= w.eyeheight*.5f;
        int amount = damage(body);
        if(amount) solo::hurtinfected(w,amount,origin,owner);
        else if(!w.strike && w.focus < 0 && origin.dist(body) <= 96) solo::investigate(w,origin,sg->gamemillis);
    }
    loopv(clients)
    {
        client *c = clients[i];
        if(!solo::attackable(c)) continue;
        vec body(c->state.o); body.z += 2;
        int amount = damage(body);
        if(amount) serverdamage(c,clients[owner],amount,GUN_GRENADE,false);
    }
}

void sololoot::blast(const vec &origin) { grenadeBlast(origin,0); }

namespace solo
{

    static bool hasrounds(client &c)
    {
        const auto &k = sololoot::kits[c.clientnum];
        loopi(2)
        {
            const auto w = i == k.active ? sololoot::current(c) : k.slots[i];
            if(w.type >= 0 && w.mag+w.reserve > 0) return true;
        }
        return false;
    }

    static int choosegun(client &c)
    {
        sololoot::kit &k = sololoot::kits[c.clientnum];
        int best = sololoot::KNIFE_SLOT, score = -1;
        loopi(2)
        {
            sololoot::firearm w = i == k.active ? sololoot::current(c) : k.slots[i];
            if(w.type < 0 || !(w.mag + w.reserve)) continue;
            // A loaded sidearm beats waiting on a dry primary during contact.
            int priority = w.type + (w.mag > 0 ? NUMGUNS : 0);
            if(priority > score) { best = i; score = priority; }
        }
        if(k.doing == sololoot::READY)
        {
            // After drawing an empty slot for a replacement, complete the
            // normal timed swap before switching back to the loaded sidearm.
            if(minds[c.clientnum].fallback<0 && k.active < sololoot::KNIFE_SLOT && k.type(1-k.active) >= 0 &&
               !c.state.mag[k.type(k.active)] && !c.state.ammo[k.type(k.active)])
            {
                sololoot::firearm item;
                if(sololoot::nearby(c,item) != -1 && item.mag+item.reserve > 0)
                {
                    sololoot::interact(c);
                    return k.type(k.active);
                }
            }
            // Matching ammo collects automatically. Draw a spent firearm
            // only when we need to swap it for a different type.
            if(minds[c.clientnum].fallback<0 && best == sololoot::KNIFE_SLOT && k.type(0) >= 0 && k.type(1) >= 0)
            {
                sololoot::firearm item;
                if(sololoot::nearby(c,item) != -1 && item.mag+item.reserve > 0) best = 0;
            }
            if(best != k.active) sololoot::draw(c.clientnum, best);
            else if(best != sololoot::KNIFE_SLOT && !c.state.mag[k.type(best)]) sololoot::reload(c.clientnum);
        }
        return k.type(k.active);
    }

    static int firearm(const clientstate &s)
    {
        if(s.mag[GUN_ASSAULT] || s.ammo[GUN_ASSAULT]) return GUN_ASSAULT;
        if(s.mag[GUN_SHOTGUN] || s.ammo[GUN_SHOTGUN]) return GUN_SHOTGUN;
        if(s.mag[GUN_SNIPER] || s.ammo[GUN_SNIPER]) return GUN_SNIPER;
        if(s.mag[GUN_PISTOL] || s.ammo[GUN_PISTOL]) return GUN_PISTOL;
        return GUN_KNIFE;
    }

    // Scatter rotates with the shot. A fixed world axis gave one street
    // direction a tighter grouping and changed which allies were at risk.
    enum { MISS_DIRECTIONS = 12 };
    static vec missedShot(const vec &from, vec end, int direction)
    {
        const float angle = atan2f(end.y-from.y,end.x-from.x) + direction*(360*RAD/MISS_DIRECTIONS);
        end.x += 2*cosf(angle);
        end.y += 2*sinf(angle);
        end.z += 1;
        return end;
    }

    static client *friendlyInLine(client &c, const vec &from, const vec &to, bool covering = false, int defending = -1)
    {
        float nearestHit = 1;
        client *first = NULL;
        loopv(clients)
        {
            client *mate = clients[i];
            if(mate == &c || !rescueteam(c,*mate) || !available(mate)) continue;
            playerent *body = getclient(i);
            if(!body) continue;
            float t;
            // Take a clear shot at a lone attacker pursuing the helper.
            // Otherwise check all possible misses across an active revive.
            const int patient = mate->life.intent;
            if(covering && i != defending && clients.inrange(patient) && clients[patient]->life.helper == i)
            {
                loopj(MISS_DIRECTIONS)
                {
                    vec miss = missedShot(from,to,j);
                    if(!infectedintersection(from,miss,*body,t) || t <= 0 || t >= 1) continue;
                    sololoot::clipShot(from,miss);
                    if(infectedintersection(from,miss,*body,t) && t > 0 && t < 1) return mate;
                }
            }
            if(infectedintersection(from,to,*body,t) && t > 0 && t < nearestHit)
            {
                nearestHit = t;
                first = mate;
            }
        }
        return first;
    }

    static void fire(client &c, playerent &d, client *enemy, vec end, int gun, int now)
    {
        brain &b = minds[c.clientnum];
        if(now < b.shot || solorecovery(c.clientnum)) return;
        if(sololoot::enabled() && sololoot::kits[c.clientnum].doing != sololoot::READY) return;
        if(d.gunselect != gun) d.selectweapon(gun);
        if(!c.state.mag[gun])
        {
            if(c.state.ammo[gun] > 0)
            {
                reloadevent &r = c.addevent().reload;
                r.type = GE_RELOAD; r.gun = gun; r.millis = now;
                b.shot = now + reloadtime(gun);
            }
            return;
        }
        if(enemy && gun != GUN_KNIFE && solo_director::enabled())
            solo_event("cpuAim",c.clientnum,enemy->clientnum,int(d.o.dist(end)),int(b.incoming.recent(enemy->clientnum,now)));
        float distance = d.o.dist(end);
        bool hit = gun == GUN_KNIFE || rnd(100) < (enemy ? clamp(53 - int(distance), 12, 45) : 65);
        if(!hit)
        {
            if(solo_director::enabled()) end = missedShot(d.o,end,rnd(MISS_DIRECTIONS));
            else { end.x += rnd(2) ? 2 : -2; end.z += 1; }
        }
        if(solo_director::enabled() && gun != GUN_KNIFE)
        {
            vec goal(end);
            sololoot::clipShot(d.o,end);
            if(end.dist(goal) > .01f) hit = false;
            // Even a clear intended shot can spread into a squadmate.
            if(client *mate = friendlyInLine(c,d.o,end))
            {
                enemy = mate;
                hit = true;
            }
        }
        shotevent &e = c.addevent().shot;
        e.type = GE_SHOT; e.millis = e.id = now; e.gun = gun;
        loopi(3) { e.from[i] = d.o[i]; e.to[i] = end[i]; }
        if(hit && enemy && gun != GUN_SHOTGUN)
        {
            hitevent &h = c.addevent().hit;
            h.type = GE_HIT; h.target = enemy->clientnum;
            h.lifesequence = enemy->state.lifesequence; h.info = 0;
            vec dir = vec(end).sub(d.o).div(max(distance, .01f));
            loopi(3) h.dir[i] = dir[i];
        }
        b.shot = now + (gun == GUN_KNIFE ? 750 : gun == GUN_SNIPER || gun == GUN_SHOTGUN ? attackdelay(gun) : 320 + rnd(360));
    }

    #include "solodecisions.h"

    static int supply(client &c, int gun, int now, float radius, bool dry, client *leader, float leash,
                      const pressure &local, vec &goal)
    {
        int best = -1;
        float score = 1e6f;
        auto &search = minds[c.clientnum].search;
        if(sg->sents.inrange(search.target) && ents.inrange(search.target))
        {
            const auto &item = sg->sents[search.target];
            search.observe(search.target,c.state.o.dist(vec(item.x,item.y,ents[search.target].z)),now);
        }
        // Dropped guns have stable negative IDs. A drop can disappear or
        // move in the list before the next decision, so never cache an index.
        if(dry) loopv(sololoot::loose)
        {
            const auto &drop = sololoot::loose[i];
            if(drop.item.mag+drop.item.reserve <= 0) continue;
            float gap = min(radius,49.f);
            if(!sololoot::reachable(c,drop.foot,gap)) continue;
            if(search.target == drop.id) search.observe(drop.id,gap,now);
            if(search.blocked(drop.id,now) || max(0.f,gap-sololoot::REACH)*100 >= local.contact) continue;
            float cost = .3f*gap + local.exposure(drop.foot);
            if(cost < score) { score = cost; best = drop.id; goal = drop.foot; }
        }
        loopv(sg->sents)
        {
            const server_entity &item = sg->sents[i];
            if(!item.spawned || !ents.inrange(i) || search.blocked(i,now)) continue;
            const int weapon = sololoot::gun(ents[i]);
            if(weapon < 0 && !c.state.canpickup(item.type)) continue;
            const vec foot(item.x,item.y,ents[i].z);
            float distance = c.state.o.dist(foot);
            if(distance > radius || (leader && foot.dist(leader->state.o) > leash)) continue;
            if(dry && weapon < 0 && !(item.type == I_HEALTH && c.state.health < 40 && distance <= 12)) continue;
            if(item.type == I_HEALTH && c.state.health < 80)
            {
                if(yieldMedicine(c,foot)) continue;
                distance *= c.state.health < 40 ? .2f : .65f;
            }
            else if(weapon >= 0)
            {
                int slot = sololoot::carried(sololoot::kits[c.clientnum],weapon);
                if(slot >= 0 && (!sololoot::room(c,slot) || sololoot::collected[c.clientnum].find(i) >= 0)) continue;
                if(dry) distance *= .3f;
                else if(gun == GUN_KNIFE) continue;
                else if(gun == GUN_PISTOL && weapon != GUN_PISTOL && sololoot::freehand(sololoot::kits[c.clientnum],weapon)>=0) distance *= .6f;
                else if(c.state.mag[gun]+c.state.ammo[gun] >= (gun == GUN_SNIPER || gun == GUN_SHOTGUN ? 4 : 12)) continue;
            }
            else if((item.type != I_ARMOUR && item.type != I_HELMET) || c.state.armour > 0) continue;
            // Spread squadmates over different caches. Leave the local player's
            // nearest approach clear during the opening scramble.
            bool reserved=false;
            if(now < 12000) loopj(humanPlayers) if(rescueteam(*clients[j],c) &&
               clients[j]->state.o.dist(foot) < 26) { reserved=true; break; }
            if(reserved) continue;
            for(int j = humanPlayers; j < SLOTS && j < clients.length(); ++j)
                if(j != c.clientnum && minds[j].loot == i && rescueteam(*clients[j],c) && available(clients[j])) distance += 120;
            if(i == search.target) distance *= .75f;
            distance += local.exposure(foot);
            if(distance < score) { best = i; score = distance; goal = foot; }
        }
        if(best == -1) search.target = -1;
        else if(best != search.target) search.observe(best,c.state.o.dist(goal),now);
        return best;
    }

    #include "solotactics.h"
    #include "solosurvival.h"
    #include "solofactions.h"
    #include "solorogues.h"

    static void think(client &c, playerent &d, brain &b, int now)
    {
        b.objective = solo_run::NONE;
        b.think = now + 130 + rnd(65);
        b.loot = -1;
        const bool blackwood = solo_director::enabled();
        const bool run = now >= outbreak_round::PHASE_MS;
        const bool exit = outbreak_round::exit_open(now);
        const bool board = blackwood && exit && solo_director::canboard();
        const bool defending = blackwood && exit && !board && inperimeter(c);
        const exitPace pace = blackwood ? paceFor(c,now) : NO_EXIT;
        const bool staging = defending && stageForBoarding(now);
        const bool push = pace != NO_EXIT && (!defending || staging) && !board;
        const squadplan plan = planFor(c);
        const judgement &style = profiles[plan.style];
        d.move = d.strafe = 0;
        if(blackwood) d.jumpnext = false;
        // Keep pressing out across the full width of the rail. Brief
        // contact with its top is not the street landing.
        if(now<b.jumpUntil && (!d.onfloor || c.state.o.z>=b.jumpFrom-1.25f))
        {
            d.move=1;
            if(b.runup && d.onfloor) d.jumpnext=true;
            b.runup=false;
            return;
        }
        b.jumpUntil=0;
        client *frienddown = NULL, *enemy = NULL, *finish = NULL, *avoid = NULL;
        bool returning = false;
        client *distrusted = NULL;
        contacts rivals;
        int allies = 0, opponents = 0;
        float rescue = 36, danger = 49, finishRange = plan.style == OPPORTUNIST ? 26 : 14;
        loopv(clients)
        {
            client *other = clients[i];
            if(&c == other || !outbreakfreshposition(other) || (blackwood && !attackable(other))) continue;
            float distance = c.state.o.dist(other->state.o);
            if(rescueteam(*other,c))
            {
                if(blackwood && available(other))
                {
                    const auto trust = solo_director::conduct[i].level(now);
                    if(trust!=solo_safety::DISTRUST && distance<28) ++allies;
                    if(trust==solo_safety::DISTRUST && distance<22 &&
                       (!distrusted || distance < c.state.o.dist(distrusted->state.o)) &&
                       visible(d.o,bodypoint(*other))) distrusted=other;
                }
                if(!blackwood && other->life.bleedend && distance < rescue && (other->life.helper < 0 || other->life.helper == c.clientnum))
                { frienddown = other; rescue = distance; }
                continue;
            }
            if(blackwood && distance > 8 && distance < danger && !b.incoming.recent(i,now) &&
                    !(now < b.hearduntil && b.heard.squareddist(other->state.o) <= 8*8))
            {
                // A silent rival behind the CPU must come into view first.
                // Hearing and recent hits never bypass the sight check below.
                const vec offset = vec(other->state.o).sub(c.state.o);
                const float yaw = (d.yaw-90)*RAD;
                const float facing = offset.x*cosf(yaw) + offset.y*sinf(yaw);
                if(facing < 0 && facing*facing > .25f*offset.sqrxy()) continue;
            }
            if(blackwood && other->life.bleedend)
            {
                if(distance < finishRange && visible(d.o,bodypoint(*other))) rivals.observe(*other,distance);
            }
            else if(!other->life.locked() && distance < danger && getclient(i) && visible(d.o,getclient(i)->o))
            {
                if(blackwood) rivals.observe(*other,distance);
                else { enemy = other; danger = distance; }
            }
        }
        if(rivals.count)
        {
            rivals.exit.checkSeats(c,now);
            loopv(clients) if(readyToCover(c,*clients[i],now)) ++rivals.backup;
            loopi(rivals.count)
            {
                client *other = rivals.seen[i].other;
                const float distance = rivals.seen[i].distance;
                if(!hostile(c,*other,distance,now,avoid,rivals)) continue;
                if(other->life.bleedend)
                {
                    if(distance < finishRange) { finish = other; finishRange = distance; }
                    continue;
                }
                ++opponents;
                const bool direct = b.incoming.recent(other->clientnum,now);
                if(!direct && (returning || distance >= danger)) continue;
                enemy = other;
                danger = distance;
                returning = direct;
            }
        }
        pressure local;
        if(blackwood) local.observe(d,c.clientnum);
        if(blackwood && !board && !defending && jumpEscape(c,d,b,local,now)) return;
        if(blackwood && withdrawFromHorde(c,b,d,local,enemy,returning,now,board,defending,style,pace)) return;
        const bool urgent = local.distance < 8 || local.attacking >= 0;
        const bool coverAlly = blackwood && !board && !urgent && !returning && local.assist >= 0 &&
                               (local.own < 0 || d.o.dist(zombie(local.own).o) > 10);
        const int focus = coverAlly ? local.assist : local.target();
        infected *threat = focus >= 0 ? &zombie(focus) : NULL;
        const float reach = threat ? d.o.dist(threat->o) : 33.f;
        const bool loud = b.noise[b.cursor] && now-b.noise[b.cursor] <= 4000;
        const bool fragile = (c.state.health < 50 && !c.state.armour) || sololives(c.clientnum) == 1;
        playerent *supporter = blackwood && !exit && !enemy && !urgent && control[c.clientnum].acid < 0 ?
                               retreatSupport(c,local,now) : NULL;
        if(!board && !push && (supporter || local.distance < 8 ||
           (local.chasing && local.distance <= 15 && !readyForPack(c,local)) ||
           (local.count >= 3 && (fragile || (loud && (exit || local.count >= 6 || allies < 2)))))) b.retreatUntil = now+1100;
        const bool losing = blackwood && !board && !defending && opponents &&
            solo_safety::withdraw(c.state.health,c.state.armour,opponents,allies,hasrounds(c));
        const bool retreat = !push && now < b.retreatUntil;
        // Protect the rescuer at close range. Other squad members remain
        // free to defend when a teammate already has a helper.
        bool immediate = blackwood && (danger < 8 || urgent || returning);
        if(blackwood)
        {
            // A crowd can force a disengagement even before reaching the body.
            bool unsafe = danger < 8 || returning || losing || distrusted || control[c.clientnum].acid>=0 ||
                          control[c.clientnum].slot>=0 || local.chasing >= 3 ||
                          (c.state.health < 35 && local.chasing >= 2);
            frienddown = coordinate(c,b,now,unsafe,urgent,board,local,style);
        }
        if(frienddown && canassist(c, *frienddown) && visible(d.o, blackwood ? bodypoint(*frienddown) : getclient(frienddown->clientnum)->o))
        {
            if(blackwood)
            {
                decide(c,b,now,"revive",local,-1);
                // A lower-numbered patient may already have moved this tick.
                // Release its crawl input as soon as aid is offered in range.
                if(frienddown->clientnum >= humanPlayers)
                {
                    playerent *patient = getclient(frienddown->clientnum);
                    patient->move = patient->strafe = 0;
                }
            }
            c.life.intent = frienddown->clientnum;
            return;
        }
        stopassisting(c);
        if(blackwood && !immediate && sololoot::kits[c.clientnum].doing == sololoot::SWAP)
        {
            decide(c,b,now,"swap",local,-1);
            return;
        }
        const int gun = blackwood ? choosegun(c) : firearm(c.state);
        const float engagement[] = { 49, 18, 30, 24 };
        const int ammo = gun == GUN_KNIFE ? 0 : c.state.mag[gun]+c.state.ammo[gun];
        const bool conserve = loud || ammo < 12 || local.count >= 6;
        const bool support = threat && threat->focus >= 0 && clients.inrange(threat->focus) &&
                             rescueteam(*clients[threat->focus],c);
        const bool guard = b.guard >= 0 && threat && threat->focus >= 0 && threat->o.dist(bodypoint(*clients[b.guard])) < 14;
        const bool helping = support && threat->focus != c.clientnum;
        int range = helping ? style.coverRange : style.fightRange;
        if(conserve || board) range = min(range,13);
        const bool screening = blackwood && !exit && b.unsafeBody >= 0 && !enemy && local.count <= 2 &&
                               gun != GUN_KNIFE && readyForPack(c,local);
        const bool shoot = threat && (urgent || guard || coverAlly ||
            (support && reach <= (screening ? style.coverRange : range) && !covered(c,focus,now)));
        // An attacker closing on our position still matters. Don't start
        // a distant duel while dodging a pack or moving to the last seats.
        const bool bypass = defending && !returning && danger >= 13 &&
                            (staging || (local.chasing >= 2 && local.contact < 1000 && shoot));
        const bool rival = enemy && !bypass && (blackwood ?
            solo_combat::engage(danger,engagement[plan.style],returning,defending,board) :
            (!run || danger < 18) && (!exit || danger < 8));
        const bool finishing = !staging && !losing && !distrusted && b.guard < 0 && !frienddown && !shoot && !enemy && finish && !board;
        if(finishing) { enemy = finish; danger = finishRange; }
        const bool knife = gun == GUN_KNIFE;
        const auto target = solo_combat::select((rival || finishing) && (!knife || danger < 3.5f),
            shoot && (!knife || reach < 3.5f),urgent);
        if(target != solo_combat::INFECTED) threat = NULL;
        bool aiming = target != solo_combat::NONE && (!frienddown || immediate);
        if(aiming)
        {
            vec aim = finishing ? bodypoint(*enemy) : threat ? threat->o : getclient(enemy->clientnum)->o;
            if(!finishing) aim.z -= threat && threat->kind==CRAWLER ? .2f : .6f;
            vec delta = vec(aim).sub(d.o);
            d.yaw = atan2f(delta.y, delta.x)/RAD + 90;
            d.pitch = atan2f(delta.z, sqrtf(delta.sqrxy()))/RAD;
            int prior = b.shot;
            const int defendingAlly = threat && local.count == 1 ? threat->focus : -1;
            if(blackwood && !knife && now>=b.shot && c.state.mag[gun]>0 && friendlyInLine(c,d.o,aim,threat != NULL,defendingAlly))
            {
                if(!board && !push)
                {
                    vec side(-delta.y,delta.x,0);
                    if(c.clientnum%2) side.mul(-1);
                    decide(c,b,now,"clear firing lane",local,ammo);
                    evade(d,b,local,side,retreat,now,NULL,defending ? DEFEND_RING : FREE_MOVE);
                    return;
                }
            }
            else fire(c, d, threat ? NULL : enemy, aim, gun, now);
            if(threat && prior != b.shot) { b.cover = focus; b.coverUntil = now+450; }
            // Hold a firing lane near an unsafe rescue. Returning to a
            // distant patrol waypoint can cost the whole approach again.
            if(screening && !urgent && threat && local.distance >= 10 &&
               local.contact > 600 && control[c.clientnum].acid < 0)
            {
                decide(c,b,now,helping ? "cover teammate" : "engage",local,ammo);
                return;
            }
            // Hold a clear shot instead of following a patrol waypoint out
            // of range. Resume movement as soon as contact is imminent.
            if(blackwood && !exit && (!run || helping) && !retreat && !urgent && !enemy && threat && !knife &&
               local.contact > 1600 && control[c.clientnum].acid < 0 &&
               (local.distance > 13 || (allies >= 2 && local.count < 6 && local.distance > 10)))
            {
                decide(c,b,now,helping ? "cover teammate" : "engage",local,ammo);
                return;
            }
            if(blackwood && !board && !push && !threat && !finishing && (losing || returning || fragile || !c.state.mag[gun]))
            {
                // Keep facing the opponent while stepping out of the firing lane.
                vec away = vec(d.o).sub(getclient(enemy->clientnum)->o);
                away.z = 0;
                if(defending) away = vec(sg->outbreakexit).sub(c.state.o);
                decide(c,b,now,losing ? "break contact" : returning ? "return fire" : "seek cover",local,ammo);
                evade(d,b,local,away,retreat,now,getclient(enemy->clientnum),defending ? DEFEND_RING : FREE_MOVE);
                return;
            }
            if(!board && !push && !threat && !retreat && b.guard < 0 && (!blackwood || control[c.clientnum].acid<0))
            {
                if(blackwood)
                {
                    decide(c,b,now,"PvP",local,ammo);
                    if(!knife && !finishing)
                    {
                        // Approach obliquely, then move across the firing lane.
                        // Split adjacent squad slots onto opposite sides.
                        const int slot = ob_browser_map::rogues ? c.clientnum : c.clientnum/OUTBREAK_TEAM_COUNT;
                        vec lane(-delta.y,delta.x,0);
                        if(slot%2) lane.mul(-1);
                        if(danger > 20) lane.add(delta);
                        else if(danger < 10) lane.sub(delta);
                        evade(d,b,local,lane,false,now,NULL,defending ? DEFEND_RING : FREE_MOVE);
                    }
                }
                else if(danger > 15) d.move = 1;
                else if(!knife) d.strafe = (now/1300 + c.clientnum)%2 ? 1 : -1;
                return;
            }
        }
        if((losing || (returning && knife)) && !aiming && !board && !defending && !push)
        {
            vec away = vec(d.o).sub(getclient(enemy->clientnum)->o);
            away.z = 0;
            decide(c,b,now,"seek cover",local,ammo);
            evade(d,b,local,away,true,now,getclient(enemy->clientnum));
            return;
        }
        if(!board && !defending && pace < ADVANCE && !aiming && !frienddown && !urgent &&
           (distrusted || (b.unsafeBody>=0 && c.state.o.dist(clients[b.unsafeBody]->state.o)<13)))
        {
            const client &risk = distrusted ? *distrusted : *clients[b.unsafeBody];
            vec away = vec(c.state.o).sub(risk.state.o);
            d.yaw = atan2f(away.y,away.x)/RAD + 90;
            d.pitch = 0;
            decide(c,b,now,distrusted ? "avoid teammate" : "unsafe rescue",local,ammo);
            evade(d,b,local,away,true,now);
            return;
        }
        if(avoid && !aiming && !frienddown && !threat && !board && !defending && pace < ADVANCE && !retreat && b.guard < 0)
        {
            vec away = vec(c.state.o).sub(avoid->state.o);
            d.yaw = atan2f(away.y,away.x)/RAD + 90;
            d.pitch = 0;
            decide(c,b,now,"avoid squad",local,ammo);
            evade(d,b,local,away,true,now);
            return;
        }
        int here = nearest(c.state.o);
        vec goal;
        if(frienddown)
        {
            goal = frienddown->state.o;
            b.goal = nearest(goal);
            b.retarget = 0;
        }
        else if(blackwood) goal = squadgoal(c,b,gun,now,plan,here,local,pace);
        else if(run)
        {
            // Desert retains the original single revealed goal.
            goal = sg->outbreakexit;
            b.goal = nearest(goal);
        }
        else
        {
            if(now >= b.retarget || b.goal == here)
            {
                b.goal = rnd(nodecount);
                b.retarget = now + 12000;
            }
            goal = nodes[b.goal]; goal.z -= 2;
        }
        const bool approaching = (push || board) && !frienddown && b.guard < 0 && b.loot == -1;
        if(approaching)
        {
            // The geometrically closest cell can be across a fence.
            int reachable = horde_routes::node(bodypoint(c));
            if(reachable >= 0) here = reachable;
            b.next = exitStep(c,b,here,now);
        }
        else
        {
            b.progressAt = -1;
            b.detourUntil = 0;
            b.next = ((!blackwood && run && !frienddown) ? extraction : patrol[c.clientnum]).step(here, b.goal);
        }
        vec direct = vec(goal); direct.z += d.eyeheight;
        const float gap = d.o.dist(direct);
        bool close = gap < 11 && visible(d.o,direct);
        // A clear formation slot can move as fast as a follower. Taking every
        // grid turn on open ground loses distance even at full speed.
        if(blackwood && !ob_browser_map::rogues && !exit && b.regroup && b.following >= 0 &&
           !aiming && !retreat && !frienddown && b.guard < 0 && b.loot == -1 &&
           local.closest < 0 && control[c.clientnum].acid < 0 && now >= b.sidestepUntil &&
           gap >= 11 && gap <= 64 && fabsf(direct.z-d.o.z) < 1.25f && visible(d.o,direct))
        {
            vec step = vec(direct).sub(d.o);
            step.z = 0;
            physent probe;
            close = walkableStep(d,step.normalize(),probe);
        }
        vec aim = close || b.next < 0 || here == b.goal ? direct : nodes[b.next];
        if(approaching && now < b.detourUntil)
        {
            if(vec(d.o).sub(b.detour).sqrxy() < 3*3) b.detourUntil = 0;
            else aim = b.detour;
        }
        vec delta = vec(aim).sub(d.o);
        if(!aiming || board)
        {
            d.yaw = atan2f(delta.y, delta.x)/RAD + 90;
            d.pitch = 0;
        }
        float stop = blackwood && !board && !frienddown && b.loot == -1 && (close || here == b.goal) ? 3.f : 1.f;
        d.move = delta.sqrxy() > stop*stop ? 1 : 0;
        if(now >= b.check)
        {
            if(d.move && d.o.dist(b.previous) < 1.5f)
            {
                if(blackwood) b.sidestepUntil = now + 450;
                else { d.jumpnext = true; d.strafe = rnd(2) ? -1 : 1; }
                b.retarget = 0;
            }
            b.check = now + 750;
            b.previous = d.o;
        }
        if(blackwood)
        {
            if(aiming || urgent) b.objective = solo_run::NONE;
            if(!exit && !aiming && !retreat && !frienddown && b.guard < 0 && b.loot == -1 &&
               !local.count && control[c.clientnum].acid < 0 && giveRoom(c,d,b,local,now))
            {
                decide(c,b,now,"give space",local,ammo);
                return;
            }
            if(!board && !defending && (retreat || approaching) && local.count >= 3 && local.distance >= 8 && d.move && now >= b.flankUntil)
                chooseflank(d,b,local,delta,now);
            const char *action = frienddown ? "approach rescue" : board ? "board" :
                defending && b.guard < 0 ? "defend" : b.unsafeBody>=0 && !retreat && !aiming ? "unsafe rescue" : now < b.flankUntil && local.distance >= 8 ? "flank" : retreat ? (local.count >= 6 ? "escape crowd" :
                local.distance < 8 ? "escape close" : loud ? "break noise" : "withdraw") :
                b.guard >= 0 ? "cover rescue" :
                aiming ? (helping && threat ? "cover teammate" : "engage") :
                b.loot != -1 ? (!hasrounds(c) ? "find firearm" : "supply") :
                local.count ? "avoid" : b.waiting ? "wait for squad" : b.regroup ? "regroup" :
                b.objective == solo_run::RECON ? "recon" : b.objective == solo_run::SIREN ? "siren" :
                b.objective == solo_run::CACHE ? "cache" : exit ? "approach exit" : "route";
            decide(c,b,now,action,local,ammo);
            if(board && !frienddown && skirtPack(c,d,b,local,now)) return;
            if(control[c.clientnum].acid>=0 || (!board && (aiming || retreat || ((local.count || now < b.flankUntil) && d.move))))
            {
                evade(d,b,local,delta,retreat,now,push && returning ? getclient(enemy->clientnum) : NULL,
                      defending && !frienddown ? DEFEND_RING : FREE_MOVE,
                      frienddown ? NULL : supporter, approaching && !board ? pace : NO_EXIT);
                return;
            }
        }
        if(blackwood && d.move && now < b.sidestepUntil) d.strafe = c.clientnum%2 ? 1 : -1;
    }

    static void movefarmhand(int now)
    {
        farmhand_actor &w = farmhand();
        if(w.previous < 0 || now < w.previous)
        {
            w.started = w.previous = now;
            w.since = lastmillis;
        }
        int remaining = clamp(now - w.previous, 0, 250);
        w.previous = now;
        if(!remaining) return;
        vec delta = vec(player1->o).sub(w.o);
        float distance = sqrtf(delta.sqrxy());
        // Show the profile first, then notice the spectator. Keep a short
        // memory of the last sighting instead of following through walls.
        if(now - w.started > 3400 && distance < 48 && visible(w.o, player1->o))
        {
            w.target = player1->o;
            w.lastseen = now;
        }
        const bool tracking = w.lastseen >= 0 && now - w.lastseen < 4000;
        if(!tracking)
        {
            if(w.lastseen >= 0 || vec(w.target).sub(w.o).sqrxy() < .25f)
                w.target = vec(w.o.x < 176 ? 182 : 170, 828, 0);
            w.lastseen = -1;
        }
        delta = vec(w.target).sub(w.o);
        distance = sqrtf(delta.sqrxy());
        const bool seen = tracking && w.lastseen == now;
        float stop = seen ? 7.0f : .35f;
        if(distance > stop + (seen ? 1.2f : .1f)) w.pursuing = true;
        if(distance <= stop) w.pursuing = false;

        // If the direct path hits cover, take a graph edge before trying the
        // target again. Hold the waypoint through the turn to avoid oscillation.
        vec aim = w.target;
        if(w.waypoint >= 0)
        {
            if(!w.pursuing || vec(nodes[w.waypoint]).sub(w.o).sqrxy() < .36f)
                w.waypoint = -1;
            else
            {
                aim = nodes[w.waypoint];
                stop = .25f;
            }
        }

        // The two strides cover 3.6 and 5.2 units per cycle respectively.
        const bool hurry = tracking && distance > (w.clip == ANIM_RUN ? 12 : 16);
        const float speed = hurry ? 5.2f : 2.25f;
        int motion = ANIM_IDLE;
        while(remaining > 0)
        {
            int ms = min(remaining, 25);
            remaining -= ms;
            float dt = ms*.001f;
            delta = vec(aim).sub(w.o);
            distance = sqrtf(delta.sqrxy());
            if(distance < .01f) break;
            float wanted = atan2f(delta.y, delta.x)/RAD + 90;
            float turn = fmodf(wanted - w.yaw + 540, 360) - 180;
            w.yaw = fmodf(w.yaw + clamp(turn, -135*dt, 135*dt) + 360, 360);
            if(fabsf(turn) > 25)
            {
                motion = ANIM_MAPMODEL; // short pivot steps
                continue;
            }
            if(!w.pursuing || distance <= stop) continue;
            vec old = w.o;
            w.vel = vec(delta.x/distance, delta.y/distance, 0);
            w.o.add(vec(w.vel).mul(min(speed*dt, distance-stop)));
            // Resolve the complete body against map cells, models and players.
            if(collide(&w, true) || fabsf(w.o.z - old.z) > 1.25f)
            {
                w.o = old;
                if(!ready) load();
                static route detour;
                int here = nearest(vec(old.x, old.y, old.z-w.eyeheight));
                int goal = nearest(vec(w.target.x, w.target.y, 0));
                int next = detour.step(here, goal);
                w.waypoint = next == w.waypoint ? here : next;
                break;
            }
            motion = hurry ? ANIM_RUN : ANIM_CROUCH_WALK;
        }
        w.animate(motion);
    }

    static void movestalker(int now)
    {
        typedef stalker_actor S;
        S &s = stalker();
        // Give the player time to capture the mouse before the first attack.
        if(s.previous < 0 && !EM_ASM_INT({ return Module.touchStarted || document.pointerLockElement === Module.canvas; })) return;
        int ms = s.previous < 0 ? 0 : clamp(now-s.previous, 0, 250);
        s.previous = now;
        const int shakes = EM_ASM_INT({
            const count = Module.shakes;
            Module.shakes = 0;
            return count;
        });
        if(s.stage == S::PIN) s.taps += shakes;
        while(ms > 0 && s.stage != S::DEAD)
        {
            int step = min(ms, 20);
            if(s.stage == S::LEAP) step = min(step, 600-s.elapsed);
            ms -= step;
            s.elapsed += step;
            vec delta = vec(player1->o).sub(s.o);
            float distance = sqrtf(delta.sqrxy());
            bool sight = distance < 50 && visible(s.o, player1->o);
            switch(s.stage)
            {
                case S::HUNT:
                {
                    if(sight)
                    {
                        s.lastseen = now;
                        s.target = player1->o;
                    }
                    if(s.lastseen < 0 || now-s.lastseen > 3000)
                    {
                        s.animate(ANIM_IDLE);
                        break;
                    }
                    if(s.waypoint >= 0 && vec(nodes[s.waypoint]).sub(s.o).sqrxy() < .36f)
                        s.waypoint = -1;
                    vec dir = vec(s.waypoint >= 0 ? nodes[s.waypoint] : s.target).sub(s.o);
                    dir.z = 0;
                    float range = dir.magnitude();
                    if(range < .01f) break;
                    dir.div(range);
                    float wanted = atan2f(dir.y, dir.x)/RAD + 90;
                    float turn = fmodf(wanted-s.yaw+540, 360)-180;
                    s.yaw = fmodf(s.yaw + clamp(turn, -.24f*step, .24f*step) + 360, 360);
                    if(fabsf(turn) > 20) break;
                    if(s.waypoint < 0 && sight && distance <= 11 && s.elapsed > 700)
                    {
                        s.launch = dir.mul(max(0.0f, distance-3.65f));
                        s.enter(S::COIL);
                        break;
                    }
                    if((s.waypoint < 0 && range < 3) || s.elapsed < 700) { s.animate(ANIM_IDLE); break; }
                    vec old(s.o);
                    s.o.add(dir.mul(.006f*step));
                    if(collide(&s, true) || fabsf(old.z-s.o.z) > 1.25f)
                    {
                        s.o = old;
                        s.animate(ANIM_IDLE);
                        if(!ready) load();
                        static route detour;
                        int here = nearest(vec(old.x, old.y, old.z-s.eyeheight));
                        int goal = nearest(vec(s.target.x, s.target.y, s.target.z-player1->eyeheight));
                        int next = detour.step(here, goal);
                        s.waypoint = next == s.waypoint ? here : next;
                        ms = 0;
                    }
                    else s.animate(ANIM_RUN);
                    break;
                }
                case S::COIL:
                    if(s.elapsed >= 900) s.enter(S::LEAP);
                    break;
                case S::LEAP:
                {
                    // Keep the original heading, sweep in short steps and reserve
                    // overhead clearance for the airborne body along the arc.
                    const int flight = 600;
                    float t = float(s.elapsed)/flight;
                    s.lift = 7.2f*t*(1-t);
                    s.aboveeye = .65f+s.lift;
                    vec old(s.o);
                    s.o.add(vec(s.launch).mul(float(step)/flight));
                    if(collide(&s, true) || fabsf(s.o.z-old.z) > 1.25f)
                    {
                        s.o = old;
                        s.enter(S::RECOVER);
                    }
                    else if(s.elapsed >= flight)
                    {
                        vec gap = vec(player1->o).sub(s.o);
                        bool caught = gap.sqrxy() <= 4.05f*4.05f && fabsf(gap.z) < 3 && visible(s.o, player1->o);
                        s.enter(caught ? S::PIN : S::RECOVER);
                    }
                    break;
                }
                case S::PIN:
                    if(s.taps >= 4 || s.elapsed >= 4500) s.enter(S::RECOVER);
                    break;
                case S::RECOVER:
                    if(s.elapsed >= 2000) s.enter(S::HUNT);
                    break;
                case S::DEAD: break;
            }
        }
        EM_ASM({ Module.onStalker($0, $1, $2); }, int(s.stage), s.taps, s.hits);
    }

    static bool advance(farmhand_actor &actor, const vec &direction, float travel)
    {
        vec old(actor.o);
        actor.vel = direction;
        actor.o.add(vec(direction).mul(travel));
        if(!collide(&actor, true) && fabsf(actor.o.z-old.z) <= 1.25f) return true;
        actor.o = old;
        return false;
    }

    static void driveescorts(predator_actor &p, int step)
    {
        loopi(2)
        {
            farmhand_actor &w = p.escorts[i];
            vec goal(p.target);
            goal.x += i ? 3 : -3;
            vec dir = vec(goal).sub(w.o);
            dir.z = 0;
            float range = dir.magnitude();
            if(p.alert && range > 2)
            {
                dir.div(range);
                w.yaw = atan2f(dir.y, dir.x)/RAD+90;
                if(advance(w, dir, .0052f*step)) { w.animate(ANIM_RUN); continue; }
            }
            w.animate(ANIM_IDLE);
        }
    }

    static void movepredator(int now)
    {
        typedef predator_actor P;
        P &p = predator();
        if(p.previous < 0 && !EM_ASM_INT({ return Module.touchStarted || document.pointerLockElement === Module.canvas; })) return;
        int ms = p.previous < 0 ? 0 : clamp(now-p.previous, 0, 250);
        p.previous = now;
        bool screamer = p.species == P::SCREAMER, brute = p.species == P::BRUTE;
        while(ms > 0)
        {
            int step = min(ms, 20);
            ms -= step;
            int before = p.elapsed;
            p.elapsed += step;
            p.pool = max(0, p.pool-step);
            p.wave = max(0, p.wave-step);
            p.impact = max(0, p.impact-step);
            p.alert = max(0, p.alert-step);
            p.burning = p.pool && vec(player1->o).sub(p.acid).sqrxy() <= 16 &&
                        fabsf(player1->o.z-player1->eyeheight-p.acid.z) < 1;
            if(screamer) driveescorts(p, step);
            if(p.stage == P::DEAD) break;
            vec delta = vec(player1->o).sub(p.o);
            delta.z = 0;
            float distance = delta.magnitude();
            if(distance > .01f) delta.div(distance);
            bool seen = distance < 55 && visible(p.o, player1->o);
            switch(p.stage)
            {
                case P::TRACK:
                {
                    if(!seen || distance < .01f || p.elapsed < 700) { p.animate(ANIM_IDLE); break; }
                    p.direction = delta;
                    p.yaw = atan2f(delta.y,delta.x)/RAD+90;
                    float reach = screamer ? 21 : brute ? 17 : 10;
                    if(screamer && distance < 12 && advance(p, vec(delta).mul(-1), step*.004f))
                    {
                        p.animate(ANIM_RUN);
                        break;
                    }
                    if(distance > reach)
                    {
                        p.animate(advance(p, delta, step*(p.species == P::APEX ? .005f : .004f)) ? ANIM_RUN : ANIM_IDLE);
                        break;
                    }
                    p.target = player1->o;
                    p.target.z -= player1->eyeheight;
                    p.enter(P::WINDUP);
                    break;
                }
                case P::WINDUP:
                    if(p.elapsed >= (screamer ? 1000 : brute ? 1150 : 1500))
                    {
                        if(screamer && p.spitnext)
                        {
                            p.origin = vec(p.direction).mul(2).add(p.o);
                            p.origin.z -= .4f;
                            intersectgeometry(p.o, p.origin);
                            p.acid = p.target;
                            p.acid.z += .08f;
                            intersectgeometry(p.origin, p.acid);
                            p.enter(P::SPIT);
                        }
                        else if(screamer)
                        {
                            p.alert = 5400;
                            p.enter(P::SCREAM);
                        }
                        else p.enter(brute ? P::CHARGE : P::SLAM);
                    }
                    break;
                case P::SCREAM:
                    if(p.elapsed >= 1200) { p.spitnext = true; p.enter(P::RECOVER); }
                    break;
                case P::SPIT:
                    if(p.elapsed >= 800)
                    {
                        p.pool = 4200;
                        p.spitnext = false;
                        p.enter(P::RECOVER);
                    }
                    break;
                case P::CHARGE:
                    // Include the forward reach of the lowered shoulders, but keep
                    // the lateral hit width narrow enough to dodge the locked line.
                    if(seen && distance < 4.25f && delta.dot(p.direction) > 0 &&
                       distance*fabsf(delta.x*p.direction.y-delta.y*p.direction.x) < p.radius+1 &&
                       fabsf(player1->o.z-p.o.z) < 4)
                    {
                        player1->vel.add(vec(p.direction).mul(3.6f));
                        p.impact = 950;
                        p.enter(P::RECOVER);
                    }
                    else if(!advance(p, p.direction, step*.016f))
                    {
                        p.enter(P::RECOVER);
                        p.stunned = true;
                    }
                    else if(p.elapsed >= 1550) p.enter(P::RECOVER);
                    break;
                case P::SLAM:
                    if(before < 600 && p.elapsed >= 600)
                    {
                        p.wave = 700;
                        if(seen && distance <= 13 && fabsf(player1->o.z-p.o.z) < 6)
                        {
                            player1->vel.add(vec(delta).mul(4.5f));
                            p.impact = 1000;
                        }
                    }
                    if(p.elapsed >= 800) p.enter(P::RECOVER);
                    break;
                case P::RECOVER:
                    if(p.elapsed >= (p.stunned ? 2300 : screamer ? 1200 : brute ? 1550 : 2000)) p.enter(P::TRACK);
                    break;
                case P::DEAD: break;
            }
        }
        int effect = p.burning ? 1 : p.impact ? 2 : p.stunned ? 3 : 0;
        EM_ASM({ Module.onPredator($0, $1, $2, $3, $4); }, int(p.stage), p.hp, p.maximum, effect, int(p.spitnext));
    }

    static void update()
    {
        if(!clients.length() || !clients[0]->isauthed || !clients[0]->isonrightmap ||
           !team_isactive(clients[0]->team)) return;
        if(ob_browser_map::walkthrough)
        {
            if(ob_browser_map::walker_moving() && player1->state == CS_ALIVE)
                movefarmhand(sg->gamemillis);
            if(ob_browser_map::predator_fight() && player1->state == CS_ALIVE) movepredator(sg->gamemillis);
            if(ob_browser_map::hunting() && player1->state == CS_ALIVE) movestalker(sg->gamemillis);
            return;
        }
        if(!ready) load();
        const int now = sg->gamemillis;
        if(solo_director::enabled())
        {
            assignsquads(now);
            solo_run::update(now);
            moveinfected(now);
            spawn_sites::prepare(now);
        }
        const int roster=ob_browser_map::rosterSize();
        while(clients.length() < roster)
        {
            client &cpu = addclient();
            cpu.type = ST_LOCAL;
            cpu.isauthed = cpu.haswelcome = true;
            formatstring(cpu.name)("CPU %02d", cpu.clientnum);
            copystring(cpu.hostname, "browser-cpu");
            // The physical side selects a stock rig only. In Rogues the
            // embedded server owns logical factions, without team admission.
            if(ob_browser_map::rogues) cpu.team=team_frombase(cpu.clientnum%OUTBREAK_TEAM_COUNT);
            else if(!updateclientteam(cpu.clientnum, TEAM_ANYACTIVE, FTR_INFO)) fatal("CPU team allocation failed");
        }
        updatePacts(now);
        for(int i = humanPlayers; i < roster; ++i)
        {
            client &c = *clients[i];
            brain &b = minds[i];
            if(!c.isonrightmap)
            {
                c.isonrightmap = true;
                b = brain();
                sendspawn(&c);
            }
            if(c.state.state != CS_ALIVE || c.life.eliminated || c.outbreakextracted) continue;
            playerent &d = *getclient(i);
            if(b.sequence != d.lifesequence)
            {
                solo_run::state.use[i] = solo_run::interaction();
                b = brain(); b.sequence = d.lifesequence; b.spawned = now;
                b.shot = now + 2500; b.think = now + rnd(500);
            }
            d.lastupdate = totalmillis;
            if(d.combat.downed != (c.life.bleedend != 0)) b.think = b.hold = 0;
            d.combat.downed = c.life.bleedend != 0;
            updatecrouch(&d, d.combat.downed);
            const bool decision = now >= b.think;
            if(d.combat.downed)
            {
                b.fallback = b.progressAt = b.avoided = -1;
                b.detourUntil = 0;
                b.regroupUntil = b.retreatUntil = b.retryRetreat = 0;
                if(b.patient >= 0 || b.guard >= 0) rescuejob(c,b,-1,-1);
                d.jumpnext = false;
                b.jumpUntil = 0;
                bool hold = !solo_director::enabled() || c.life.helper >= 0;
                if(!hold) loopvj(clients) if(clients[j]->life.intent == i && canassist(*clients[j],c))
                {
                    hold = true;
                    break;
                }
                if(hold) d.move = d.strafe = 0;
                else if(decision) crawl(c,d,b,now);
            }
            else if(decision)
            {
                think(c, d, b, now);
                if(solo_director::enabled() && !b.jumpUntil) passAlly(c,d,b);
            }
            if(decision && solo_run::active(now) && solo_director::enabled())
                solo_run::operate(c,d.combat.downed || b.objective == solo_run::CACHE ? solo_run::NONE : b.objective,now);
            moveplayer(&d, 4, true);
            c.state.o = d.o;
            c.state.o.z -= d.eyeheight;
            c.outbreakpositionmillis = now;
            if(!d.combat.downed && decision)
            {
                if(sololoot::enabled() && c.life.intent < 0)
                {
                    sololoot::kit &k = sololoot::kits[i];
                    if(!b.armed && k.active < sololoot::KNIFE_SLOT && k.doing == sololoot::READY && c.state.mag[k.type(k.active)] > 0)
                    {
                        b.armed = true;
                        solo_event("cpuArmed",i,-1,now-b.spawned,k.type(k.active));
                    }
                    if(k.type(0) < 0 || k.type(1) < 0)
                    {
                        // A dry CPU can fill a free slot on the way out.
                        // Keep running and never stop for a swap in retreat.
                        if(b.fallback < 0 || !hasrounds(c)) sololoot::interact(c);
                    }
                    else if(b.fallback < 0 && k.active < sololoot::KNIFE_SLOT && k.doing == sololoot::READY)
                    {
                        // Swap the empty spare first so we keep the last loaded gun.
                        int spare = 1-k.active;
                        bool low = c.state.mag[c.state.gunselect]+c.state.ammo[c.state.gunselect] < (c.state.gunselect == GUN_SNIPER || c.state.gunselect == GUN_SHOTGUN ? 4 : 12);
                        sololoot::firearm item;
                        if(low && sololoot::nearby(c,item) != -1 && item.mag+item.reserve > 0)
                        {
                            if(k.slots[spare].mag+k.slots[spare].reserve == 0 && hasrounds(c))
                                sololoot::draw(i,spare);
                            else sololoot::interact(c);
                        }
                    }
                }
                loopvj(sg->sents)
                {
                    server_entity &item = sg->sents[j];
                    if(sololoot::enabled() && sololoot::manual(item.type)) continue;
                    if(!item.spawned || !ents.inrange(j) || !c.state.canpickup(item.type)) continue;
                    vec location(item.x, item.y, ents[j].z);
                    if(c.state.o.dist(location) >= 3) continue;
                    if(item.type == I_HEALTH && solo_director::enabled() && yieldMedicine(c,location)) continue;
                    if(visible(d.o, vec(item.x,item.y,2))) serverpickup(j, i);
                }
            }
        }
    }
}

float solomovement(playerent *d)
{
    const int cn = d->clientnum;
    return solo_director::enabled() && cn >= 0 && cn < solo::SLOTS && getclient(cn)==d ?
        solo::control[cn].speed : 1.f;
}

void renderinfectionzones(void (*ring)(const vec &,float,float))
{
    using namespace solo;
    if(!solo_director::enabled()) return;
    int now = sg->gamemillis;
    if(solo_run::state.hub >= 0 && solo_run::active(now))
    {
        for(solo_run::task t : solo_run::stations)
        {
            if(!solo_run::open(t,*clients[0],now) && !(t == solo_run::SIREN && solo_run::state.sounding > now)) continue;
            vec point = solo_run::position(t);
            point.z += .08f;
            if(t == solo_run::RECON) glColor4f(.36f,.86f,.97f,.82f);
            else glColor4f(1,.48f,.27f,.85f);
            ring(point,3.7f,4);
        }
    }
    loopi(PREDATOR_CAP)
    {
        const infected &w = zombie(WALKER_CAP+i);
        const acidpool &pool = pools[i];
        if(pool.until>now)
        {
            vec center(pool.foot);
            center.z += .08f;
            glColor4f(.58f,.94f,.08f,.42f);
            ring(center,0,4);
            glColor4f(.82f,1,.25f,.8f);
            ring(center,3.8f,4);
        }
        if(!w.hp || !w.strike) continue;
        if(w.kind == SCREAMER && w.spit)
        {
            vec center(w.target);
            center.z -= 2.92f;
            glColor4f(.85f,1,.22f,.85f);
            ring(center,3.8f,4);
        }
        if(w.kind == APEX)
        {
            vec center(w.o);
            center.z += .08f-w.eyeheight;
            glColor4f(1,.21f,.05f,.85f);
            ring(center,8.6f,9);
        }
    }
}

void renderinfected()
{
    using namespace solo;
    solo_run::render();
    static const char *models[] = { NULL, "outbreak/stalker", "outbreak/screamer", "outbreak/brute", "outbreak/apex", "outbreak/crawler" };
    loopi(POOL)
    {
        infected &w = zombie(i);
        if(!w.hp && (!w.falling() || w.nocorpse)) continue;
        vec foot(w.o); foot.z -= w.eyeheight;
        const char *name = w.kind ? models[w.kind] : outbreak_layout::walker_models[w.variant];
        const bool oneshot = w.strike || w.climbEnd || w.recover>sg->gamemillis || !w.hp || w.bruteState == infected::BRACE || w.bruteState == infected::RECOVER;
        solo_render::View &view = solo_render::view;
        const bool priority = w.kind==APEX || oneshot || player1->scoping || (view.squads && lastmillis<w.flinchUntil);
        const auto quality = view.infectedQuality(foot,camera1->o.dist(w.o),!common(w.kind),w.kind==CRAWLER,priority,w.clip);
        const int level = quality.level;
        string path;
        solo_render::infectedModel(path, name, level);
        const int anim = w.clip | ANIM_DYNALLOC | (view.squads ? ANIM_INFECTED : 0) |
                         (oneshot ? 0 : ANIM_LOOP) | (level ? ANIM_NOINTERP : 0);
        const int base = quality.poseBase(lastmillis,w.since,i);
        const int before = view.models;
        w.wounds = !level && (w.stains.pending || w.stains.tint.length()) ? &w.stains : NULL;
        float recoil = 0;
        if(w.hp && lastmillis < w.flinchUntil)
        {
            float t = (w.flinchUntil-lastmillis)/180.f;
            recoil = sinf(t*PI)*(w.kind == WALKER ? 6.f : 3.f);
        }
        rendermodel(path, anim, 0,0,foot,recoil*w.flinchSide,w.yaw,-recoil,0,base,&w);
        if(view.active && view.models > before) view.infected[level]++;
    }
}
