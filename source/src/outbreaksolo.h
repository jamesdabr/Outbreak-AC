// Included only by the browser solo build's embedded mode 22 server.
// Slot zero is the local browser. CPU slots share its map and physics, but have
// their own server weapons, team membership, life timers and extraction state.
#include "stalker.h"
#include "predator.h"
#include <emscripten/emscripten.h>

namespace solo
{
    enum { MAX_NODES = 32767, SLOTS = OUTBREAK_TEAM_COUNT * OUTBREAK_TEAM_CAPACITY };
    static int nodecount;
    static vec nodes[MAX_NODES];
    static vector<int> offsets;
    static vector<short> incoming;
    static short queue[MAX_NODES];

    struct route
    {
        int target;
        vector<short> next;
        route() : target(-1) {}

        int step(int here, int goal)
        {
            if(target == goal) return next[here];
            target = goal;
            if(next.empty()) next.pad(nodecount);
            loopi(nodecount) next[i] = -1;
            next[goal] = goal;
            queue[0] = goal;
            for(int head = 0, tail = 1; head < tail; ++head)
            {
                int at = queue[head];
                for(int j = offsets[at]; j < offsets[at+1]; ++j)
                {
                    int from = incoming[j];
                    if(next[from] >= 0) continue;
                    next[from] = at;
                    queue[tail++] = from;
                }
            }
            return next[here];
        }
    };
    static route patrol[SLOTS], extraction;
    static bool ready = false;

    struct brain
    {
        int think, shot, goal, next, retarget, check, sequence, loot = -1;
        int hearduntil = 0, sidestepUntil = 0;
        vec heard, previous;
        brain() : think(0), shot(0), goal(-1), next(-1), retarget(0), check(0), sequence(-1), previous(0,0,0) {}
    };
    static brain minds[SLOTS];

    void hearshot(const client &shooter)
    {
        // Store a point in time, never a reference to a moving opponent.
        for(int i = 1; i < clients.length() && i < SLOTS; ++i)
        {
            const client &listener = *clients[i];
            if(listener.team == shooter.team || listener.life.locked() ||
               listener.state.o.dist(shooter.state.o) > 120) continue;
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
        ready = true;
    }

    static int nearest(const vec &foot)
    {
        vec center(foot);
        center.z += 2;
        float best = 1e10f;
        int choice = 0;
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
        return end.dist(to) < .15f;
    }

    static bool advance(farmhand_actor &, const vec &, float);
    #include "soloinfected.h"
}

// Resolve at the physics position, even if the thrower has switched weapons.
void sololoot::blast(const vec &origin)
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
        if(amount) solo::hurtinfected(w,amount,origin);
        else if(!w.strike && w.focus < 0 && origin.dist(body) <= 96) solo::investigate(w,origin,sg->gamemillis);
    }
    loopv(clients)
    {
        client *c = clients[i];
        if(!solo::attackable(c)) continue;
        vec body(c->state.o); body.z += 2;
        int amount = damage(body);
        if(amount) serverdamage(c,clients[0],amount,GUN_GRENADE,false);
    }
}

namespace solo
{

    static int choosegun(client &c)
    {
        sololoot::kit &k = sololoot::kits[c.clientnum];
        int best = sololoot::KNIFE_SLOT;
        loopi(2)
        {
            sololoot::firearm w = i == k.active ? sololoot::current(c) : k.slots[i];
            if(w.type < 0 || !(w.mag + w.reserve)) continue;
            if(best == sololoot::KNIFE_SLOT || w.type > k.type(best)) best = i;
        }
        if(k.doing == sololoot::READY)
        {
            // Two exhausted firearms leave no free slot. Select a spent
            // weapon at a cache so the normal ammo or swap action can run.
            if(best == sololoot::KNIFE_SLOT && k.type(0) >= 0 && k.type(1) >= 0)
            {
                sololoot::firearm item;
                if(sololoot::nearby(c,item) != -1) best = k.type(1) == item.type ? 1 : 0;
            }
            if(best != k.active) sololoot::draw(c.clientnum, best);
            else if(best != sololoot::KNIFE_SLOT && !c.state.mag[k.type(best)]) sololoot::reload(c.clientnum);
        }
        return k.type(k.active);
    }

    static int firearm(const clientstate &s)
    {
        if(s.mag[GUN_ASSAULT] || s.ammo[GUN_ASSAULT]) return GUN_ASSAULT;
        if(s.mag[GUN_PISTOL] || s.ammo[GUN_PISTOL]) return GUN_PISTOL;
        return GUN_KNIFE;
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
        float distance = d.o.dist(end);
        bool hit = gun == GUN_KNIFE || rnd(100) < (enemy ? clamp(53 - int(distance), 12, 45) : 65);
        if(!hit) { end.x += rnd(2) ? 2 : -2; end.z += 1; }
        shotevent &e = c.addevent().shot;
        e.type = GE_SHOT; e.millis = e.id = now; e.gun = gun;
        loopi(3) { e.from[i] = d.o[i]; e.to[i] = end[i]; }
        if(hit && enemy)
        {
            hitevent &h = c.addevent().hit;
            h.type = GE_HIT; h.target = enemy->clientnum;
            h.lifesequence = enemy->state.lifesequence; h.info = 0;
            vec dir = vec(end).sub(d.o).div(max(distance, .01f));
            loopi(3) h.dir[i] = dir[i];
        }
        b.shot = now + (gun == GUN_KNIFE ? 750 : 320 + rnd(360));
    }

    static int supply(client &c, int gun, int now, float radius)
    {
        int best = -1;
        float score = 170;
        loopv(sg->sents)
        {
            const server_entity &item = sg->sents[i];
            if(!item.spawned || !c.state.canpickup(item.type)) continue;
            float distance = c.state.o.dist(vec(item.x,item.y,0));
            if(distance > radius) continue;
            if(item.type == I_HEALTH && c.state.health < 80) distance *= c.state.health < 40 ? .2f : .65f;
            else if(sololoot::gun(item.type) >= 0)
            {
                if(gun == GUN_KNIFE) distance *= .3f;
                else if(c.state.mag[gun]+c.state.ammo[gun] >= 12) continue;
            }
            else if((item.type != I_ARMOUR && item.type != I_HELMET) || c.state.armour > 0) continue;
            // Spread squadmates over different caches. Leave the local player's
            // nearest approach clear during the opening scramble.
            if(now < 12000 && clients[0]->team == c.team &&
               clients[0]->state.o.dist(vec(item.x,item.y,0)) < 26) continue;
            for(int j = 1; j < SLOTS; ++j)
                if(j != c.clientnum && minds[j].loot == i && clients[j]->team == c.team && available(clients[j])) distance += 120;
            if(distance < score) { best = i; score = distance; }
        }
        return best;
    }

    #include "solotactics.h"

    static void think(client &c, playerent &d, brain &b, int now)
    {
        b.think = now + 130 + rnd(65);
        b.loot = -1;
        const bool blackwood = solo_director::enabled();
        const bool run = now >= outbreak_round::PHASE_MS;
        const bool exit = outbreak_round::exit_open(now);
        const bool board = blackwood && exit && solo_director::canboard();
        const bool defending = blackwood && exit && !board && inperimeter(c);
        const squadplan &plan = plans[team_base(c.team)];
        d.move = d.strafe = 0;
        if(blackwood) d.jumpnext = false;
        client *frienddown = NULL, *enemy = NULL, *finish = NULL;
        float rescue = 36, danger = 49, finishRange = plan.style == OPPORTUNIST ? 26 : 14;
        loopv(clients)
        {
            client *other = clients[i];
            if(&c == other || !outbreakfreshposition(other) || (blackwood && !attackable(other))) continue;
            float distance = c.state.o.dist(other->state.o);
            if(other->team == c.team)
            {
                if(other->life.bleedend && distance < rescue && (other->life.helper < 0 || other->life.helper == c.clientnum))
                { frienddown = other; rescue = distance; }
            }
            else if(blackwood && other->life.bleedend)
            {
                if(distance < finishRange && visible(d.o,bodypoint(*other))) { finish = other; finishRange = distance; }
            }
            else if(!other->life.locked() && distance < danger && visible(d.o, getclient(i)->o))
            { enemy = other; danger = distance; }
        }
        infected *threat = NULL;
        if(blackwood) loopi(POOL)
        {
            infected &w = zombie(i);
            if(!w.hp) continue;
            float distance = d.o.dist(w.o);
            if(distance < danger && distance < 32 && visible(d.o,w.o)) { threat = &w; danger = distance; }
        }
        // Protect the rescuer at close range. Other squad members remain
        // free to defend when a teammate already has a helper.
        bool immediate = blackwood && danger < 8;
        if(frienddown && !immediate && canassist(c, *frienddown) && visible(d.o, getclient(frienddown->clientnum)->o))
        {
            c.life.intent = frienddown->clientnum;
            return;
        }
        stopassisting(c);
        if(blackwood && sololoot::kits[c.clientnum].doing == sololoot::SWAP) return;
        const int gun = blackwood ? choosegun(c) : firearm(c.state);
        bool finishing = !frienddown && !threat && !enemy && finish && !board;
        if(finishing) { enemy = finish; danger = finishRange; }
        const float engagement[] = { 49, 18, 30, 24 };
        bool engage = blackwood ? (defending || finishing || danger < (board ? 8 : threat ? 32 : engagement[plan.style]))
                               : (!run || danger < 18) && (!exit || danger < 8);
        if((threat || enemy) && (!frienddown || immediate) && engage && (gun != GUN_KNIFE || danger < 3.5f))
        {
            vec aim = finishing ? bodypoint(*enemy) : threat ? threat->o : getclient(enemy->clientnum)->o;
            if(!finishing) aim.z -= .6f;
            vec delta = vec(aim).sub(d.o);
            d.yaw = atan2f(delta.y, delta.x)/RAD + 90;
            d.pitch = atan2f(delta.z, sqrtf(delta.sqrxy()))/RAD;
            fire(c, d, threat ? NULL : enemy, aim, gun, now);
            if(!board)
            {
                if(!defending && danger > 15) d.move = 1;
                else if(!defending && gun != GUN_KNIFE) d.strafe = (now/1300 + c.clientnum)%2 ? 1 : -1;
                return;
            }
        }
        int here = nearest(c.state.o);
        vec goal;
        if(frienddown)
        {
            goal = frienddown->state.o;
            b.goal = nearest(goal);
            b.retarget = 0;
        }
        else if(blackwood) goal = squadgoal(c,b,gun,now,plan,here);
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
        b.next = ((!blackwood && run && !frienddown) ? extraction : patrol[c.clientnum]).step(here, b.goal);
        vec direct = vec(goal); direct.z += d.eyeheight;
        bool close = d.o.dist(direct) < 11 && visible(d.o, direct);
        vec aim = close || b.next < 0 || here == b.goal ? direct : nodes[b.next];
        vec delta = vec(aim).sub(d.o);
        d.yaw = atan2f(delta.y, delta.x)/RAD + 90;
        d.pitch = 0;
        float stop = blackwood && !board && !frienddown && b.loot < 0 && (close || here == b.goal) ? 3.f : 1.f;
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
        if(s.previous < 0 && !EM_ASM_INT({ return document.pointerLockElement === Module.canvas; })) return;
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
        if(p.previous < 0 && !EM_ASM_INT({ return document.pointerLockElement === Module.canvas; })) return;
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
            moveinfected(now);
        }
        while(clients.length() < SLOTS)
        {
            client &cpu = addclient();
            cpu.type = ST_LOCAL;
            cpu.isauthed = cpu.haswelcome = true;
            formatstring(cpu.name)("CPU %02d", cpu.clientnum);
            copystring(cpu.hostname, "browser-cpu");
            if(!updateclientteam(cpu.clientnum, TEAM_ANYACTIVE, FTR_INFO)) fatal("CPU team allocation failed");
        }
        for(int i = 1; i < SLOTS; ++i)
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
                b = brain(); b.sequence = d.lifesequence;
                b.shot = now + 2500; b.think = now + rnd(500);
            }
            d.lastupdate = totalmillis;
            d.combat.downed = c.life.bleedend != 0;
            updatecrouch(&d, d.combat.downed);
            const bool decision = now >= b.think;
            if(d.combat.downed) { d.move = d.strafe = 0; d.jumpnext = false; }
            else if(decision) think(c, d, b, now);
            moveplayer(&d, 4, true);
            c.state.o = d.o;
            c.state.o.z -= d.eyeheight;
            c.outbreakpositionmillis = now;
            if(!d.combat.downed && decision)
            {
                if(sololoot::enabled() && c.life.intent < 0)
                {
                    sololoot::kit &k = sololoot::kits[i];
                    if(k.type(0) < 0 || k.type(1) < 0 || (k.active != sololoot::KNIFE_SLOT &&
                       c.state.mag[c.state.gunselect]+c.state.ammo[c.state.gunselect] < 4))
                        sololoot::interact(c);
                }
                loopvj(sg->sents)
                {
                    server_entity &item = sg->sents[j];
                    if(sololoot::enabled() && sololoot::manual(item.type)) continue;
                    if(!item.spawned || !ents.inrange(j) || !c.state.canpickup(item.type)) continue;
                    vec location(item.x, item.y, ents[j].z);
                    if(c.state.o.dist(location) < 3 && visible(d.o, vec(item.x,item.y,2))) serverpickup(j, i);
                }
            }
        }
    }
}

void renderinfected()
{
    using namespace solo;
    static const char *models[] = { NULL, "outbreak/stalker", "outbreak/screamer", "outbreak/brute", "outbreak/apex" };
    loopi(POOL)
    {
        infected &w = zombie(i);
        if(!w.hp && !w.falling()) continue;
        vec foot(w.o); foot.z -= w.eyeheight;
        const char *name = w.kind ? models[w.kind] : outbreak_layout::walker_models[w.variant];
        rendermodel(name, w.clip|ANIM_DYNALLOC|(w.strike || !w.hp ? 0 : ANIM_LOOP), 0,0,foot,0,w.yaw,0,0,w.since,&w);
    }
}
