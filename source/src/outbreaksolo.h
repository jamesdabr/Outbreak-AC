// Included only by the browser solo build's embedded mode 22 server.
// Slot zero is the local browser. CPU slots share its map and physics, but have
// their own server weapons, team membership, life timers and extraction state.
#include "stalker.h"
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
        int think, shot, goal, next, retarget, check, sequence;
        vec previous;
        brain() : think(0), shot(0), goal(-1), next(-1), retarget(0), check(0), sequence(-1), previous(0,0,0) {}
    };
    static brain minds[SLOTS];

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

    static void fire(client &c, playerent &d, client &enemy, int now)
    {
        brain &b = minds[c.clientnum];
        if(now < b.shot) return;
        if(!c.state.mag[GUN_ASSAULT])
        {
            if(c.state.ammo[GUN_ASSAULT] > 0)
            {
                reloadevent &r = c.addevent().reload;
                r.type = GE_RELOAD; r.gun = GUN_ASSAULT; r.millis = now;
                b.shot = now + reloadtime(GUN_ASSAULT);
            }
            return;
        }
        playerent *target = getclient(enemy.clientnum);
        vec end(target->o);
        end.z -= 0.6f;
        float distance = d.o.dist(end);
        bool hit = rnd(100) < clamp(53 - int(distance), 12, 45);
        if(!hit) { end.x += rnd(2) ? 2 : -2; end.z += 1; }
        shotevent &e = c.addevent().shot;
        e.type = GE_SHOT; e.millis = e.id = now; e.gun = GUN_ASSAULT;
        loopi(3) { e.from[i] = d.o[i]; e.to[i] = end[i]; }
        if(hit)
        {
            hitevent &h = c.addevent().hit;
            h.type = GE_HIT; h.target = enemy.clientnum;
            h.lifesequence = enemy.state.lifesequence; h.info = 0;
            vec dir = vec(end).sub(d.o).div(max(distance, .01f));
            loopi(3) h.dir[i] = dir[i];
        }
        b.shot = now + 320 + rnd(360);
    }

    static void think(client &c, playerent &d, brain &b, int now)
    {
        b.think = now + 130 + rnd(65);
        client *frienddown = NULL, *enemy = NULL;
        float rescue = 36, danger = 49;
        loopv(clients)
        {
            client *other = clients[i];
            if(&c == other || !outbreakfreshposition(other)) continue;
            float distance = c.state.o.dist(other->state.o);
            if(other->team == c.team)
            {
                if(other->life.bleedend && distance < rescue && (other->life.helper < 0 || other->life.helper == c.clientnum))
                { frienddown = other; rescue = distance; }
            }
            else if(!other->life.locked() && distance < danger && visible(d.o, getclient(i)->o))
            { enemy = other; danger = distance; }
        }
        d.move = d.strafe = 0;
        if(frienddown && canassist(c, *frienddown) && visible(d.o, getclient(frienddown->clientnum)->o))
        {
            c.life.intent = frienddown->clientnum;
            return;
        }
        stopassisting(c);
        const bool run = now >= outbreak_round::PHASE_MS;
        const bool exit = outbreak_round::exit_open(now);
        if(enemy && !frienddown && (!run || danger < 18) && (!exit || danger < 8))
        {
            vec delta = vec(getclient(enemy->clientnum)->o).sub(d.o);
            d.yaw = atan2f(delta.y, delta.x)/RAD + 90;
            d.pitch = atan2f(delta.z, sqrtf(delta.sqrxy()))/RAD;
            fire(c, d, *enemy, now);
            if(danger > 15) d.move = 1;
            else d.strafe = (now/1300 + c.clientnum)%2 ? 1 : -1;
            return;
        }
        // Patrol during Gather. Prefer a nearby rescue, then converge on the
        // revealed exit. Do not route toward the secret site before reveal.
        int here = nearest(c.state.o);
        vec goal;
        if(frienddown || run)
        {
            goal = frienddown ? frienddown->state.o : sg->outbreakexit;
            b.goal = nearest(goal);
            b.retarget = 0;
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
        b.next = (run && !frienddown ? extraction : patrol[c.clientnum]).step(here, b.goal);
        vec direct = vec(goal); direct.z += d.eyeheight;
        bool close = d.o.dist(direct) < 11 && visible(d.o, direct);
        vec aim = close || b.next < 0 || here == b.goal ? direct : nodes[b.next];
        vec delta = vec(aim).sub(d.o);
        d.yaw = atan2f(delta.y, delta.x)/RAD + 90;
        d.pitch = 0;
        d.move = delta.sqrxy() > 1 ? 1 : 0;
        if(now >= b.check)
        {
            if(d.move && d.o.dist(b.previous) < 1.5f)
            {
                d.jumpnext = true;
                d.strafe = rnd(2) ? -1 : 1;
                b.retarget = 0;
            }
            b.check = now + 750;
            b.previous = d.o;
        }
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

    static void update()
    {
        if(!clients.length() || !clients[0]->isauthed || !clients[0]->isonrightmap ||
           !team_isactive(clients[0]->team)) return;
        if(ob_browser_map::walkthrough)
        {
            if(ob_browser_map::walker_moving() && player1->state == CS_ALIVE)
                movefarmhand(sg->gamemillis);
            if(ob_browser_map::hunting() && player1->state == CS_ALIVE) movestalker(sg->gamemillis);
            return;
        }
        if(!ready) load();
        const int now = sg->gamemillis;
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
                loopvj(sg->sents)
                {
                    server_entity &item = sg->sents[j];
                    if(!item.spawned || !ents.inrange(j) || !c.state.canpickup(item.type)) continue;
                    vec location(item.x, item.y, ents[j].z);
                    if(c.state.o.dist(location) < 3) serverpickup(j, i);
                }
            }
        }
    }
}
