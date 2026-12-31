#ifndef OUTBREAK_DIRECTOR_H
#define OUTBREAK_DIRECTOR_H

// Only the embedded Blackwood server owns the infected pool.
namespace solo
{
    void underfire(int victim, int attacker);
    void hearshot(const client &shooter);
    void resetinfected();
    bool protectedFromGrab(int cn);
    void directinfected();
    bool hitinfected(client &c, shotevent &shot);
}
extern bool infectedintersection(const vec &, const vec &, const playerent &, float &);
#include <emscripten/emscripten.h>
#include "soloextraction.h"
#include "solorelations.h"
#include "solosafety.h"
#include "solorunstate.h"
namespace solo_director
{
    static bool enabled()
    {
        return m_fourteam && ob_browser_map::checkpoint && !ob_browser_map::walkthrough;
    }

    static solo_safety::history conduct[MAXCLIENTS];
    static bool rebuilding = false;
    static void incident(int actor, int victim, bool death)
    {
        auto &h = conduct[actor];
        int now = sg->gamemillis;
        const auto before = h.level(now);
        if(death) h.death(now);
        else h.down(now);
        if(before != h.level(now)) solo_event("trust",actor,victim,h.level(now),0);
    }
    static unsigned visited[OUTBREAK_TEAM_COUNT];
    static solo_relations::pair relations[OUTBREAK_TEAM_COUNT][OUTBREAK_TEAM_COUNT];

    static solo_relations::reputation standings[OUTBREAK_TEAM_COUNT];
    static void recordAggression(int attacker, int victim, bool finish)
    {
        if(attacker == victim) return;
        auto &r = standings[attacker];
        if(r.record(sg->gamemillis,victim,relations[attacker][victim],relations[victim][attacker],finish))
            solo_event("reputation",attacker,victim,r.level,int(finish));
    }

    // Update the same pair for targeting, visibility, rescue and reporting.
    // Announce only the affected pair to the HUD. Each survivor owns a seat.
    static void pactEvent(const char *kind, int a, int b)
    {
        if(a<0 || b<0) return;
        clients[a]->life.intent=clients[b]->life.intent=-1;
        clients[a]->life.helper=clients[b]->life.helper=-1;
        sg->outbreaknextupdate=0;
        solo_event(kind,a,b,soloFaction(*clients[a]),soloFaction(*clients[b]));
    }
    static void leavePact(int a)
    {
        if(ob_browser_map::rogues) pactEvent("pactEnd",a,pacts.leave(a));
    }

    static void opponentHit(const client &target, const client &actor, int damage)
    {
        if(damage <= 0 || !team_isactive(target.team) || !team_isactive(actor.team)) return;
        if(ob_browser_map::rogues)
        {
            if(&target==&actor) return;
            const int a=actor.clientnum, b=target.clientnum;
            const bool split=pacts.hit(a,b,sg->gamemillis,outbreak_round::DURATION_MS);
            if(split) pactEvent("pactBroken",a,b);
            if(!target.life.locked()) solo::underfire(b,a);
            if(!split) EM_ASM({ if(Module.director) Module.director.pvp($0,$1,$2,$3); },
                sg->gamemillis,target.state.o.x,target.state.o.y,damage);
            return;
        }
        if(&target != &actor && !rescueteam(target,actor) && !target.life.locked())
            solo::underfire(target.clientnum,actor.clientnum);
        int victim = team_base(target.team), attacker = team_base(actor.team);
        if(victim == attacker || solorogue(target.clientnum) || solorogue(actor.clientnum)) return;
        recordAggression(attacker,victim,false);
        relations[victim][attacker].attacked(sg->gamemillis);
        EM_ASM({
            if(Module.director) Module.director.pvp($0,$1,$2,$3);
        }, sg->gamemillis, target.state.o.x, target.state.o.y, damage);
    }

    static int seats, boarding, alternate;
    static defenseClock defense;
    static bool defending[MAXCLIENTS];

    static int candidateMask(int now)
    {
        if(!enabled() || !sg->outbreakexitset) return 0;
        loopi(3)
        {
            const outbreak_layout::point &p = outbreak_layout::checkpoint_exits[i];
            if(p.x == sg->outbreakexit.x && p.y == sg->outbreakexit.y)
                return visibleSites(now,i,alternate);
        }
        return 0;
    }

    static bool canboard() { return defense.openedAt != 0; }

    static int knownSites(int now, const client &c)
    {
        return candidateMask(solo_run::intelTime(now,solo_run::informed(c)));
    }

    static void presence(int cn, bool present)
    {
        if(defending[cn] == present) return;
        defending[cn] = present;
        solo_event("presence",cn,cn,int(present),defense.remaining);
    }

    static void reset()
    {
        seats = boarding = 0;
        pacts.reset();
        if(ob_browser_map::rogues)
        {
            loopi(solo_pacts::PLAYERS) roguePads[i]=i;
            for(int i=solo_pacts::PLAYERS-1;i>0;--i) swap(roguePads[i],roguePads[rnd(i+1)]);
#ifndef OUTBREAK_AUTHORITY
            // Give the CPU playlist's human the independent pad closest to
            // the selected squad start. Keep online Rogues randomized.
            const auto &start=outbreak_layout::active_starts().squads[ob_browser_map::startdistrict][0];
            int closest=0, distance=INT_MAX;
            loopi(solo_pacts::PLAYERS)
            {
                const auto &p=outbreak_layout::active_starts().rogue[roguePads[i]];
                int d=abs(p.x-start.x)+abs(p.y-start.y);
                if(d<distance) { closest=i; distance=d; }
            }
            swap(roguePads[0],roguePads[closest]);
#endif
        }
        solo_run::state = solo_run::roundstate();
        rebuilding = false;
        loopi(MAXCLIENTS)
        {
            betrayals[i] = 0;
            friendlyDown[i] = -1;
            conduct[i] = solo_safety::history();
        }
        loopi(OUTBREAK_TEAM_COUNT)
        {
            standings[i] = solo_relations::reputation();
            visited[i] = 0;
            loopj(OUTBREAK_TEAM_COUNT) relations[i][j] = solo_relations::pair();
        }
        alternate = enabled() ? rnd(2) : 0;
        defense = defenseClock();
        loopi(MAXCLIENTS) defending[i] = false;
        EM_ASM({
            Module.extractionTime = undefined;
            if(Module.director) Module.director.reset();
        });
    }

    // Lock the Director's offer once. Rescues and deaths never move the goalposts.
    static void updateboarding()
    {
        int alive = 0, teams = 0;
        bool represented[OUTBREAK_TEAM_COUNT+MAXCLIENTS] = {};
        bool present[MAXCLIENTS] = {}, occupied = false;
        loopv(clients)
        {
            client &c = *clients[i];
            if(c.type == ST_EMPTY || !c.isauthed || !team_isactive(c.team) ||
               c.outbreakextracted || c.life.eliminated || c.life.redeployAt) continue;
            // The local survivor can still be acknowledging the cutoff spawn.
            // Count the issued life, but require a fresh position for defense.
            if(c.state.state != CS_ALIVE && c.state.lastspawn < 0) continue;
            ++alive;
            int team = soloFaction(c);
            if(!represented[team]) { represented[team] = true; ++teams; }
            if(!c.life.locked() && outbreakfreshposition(&c) &&
               vec(c.state.o).sub(sg->outbreakexit).sqrxy() <= defenseClock::RADIUS*defenseClock::RADIUS)
                present[i] = occupied = true;
        }
        if(!seats && alive)
            seats = clamp(EM_ASM_INT({ return Module.director.open($0,$1); }, alive, teams), 1, alive);
        const bool open = canboard();
        if(!open && occupied != defense.occupied) sg->outbreaknextupdate = 0;
        defense.update(sg->gamemillis,occupied);
        boarding = defense.deadline();
        loopi(MAXCLIENTS) presence(i,present[i]);
        if(!open && canboard())
        {
            sg->outbreaknextupdate = 0;
            solo_event("board",-1,-1,1,0);
        }
    }

    static bool finished()
    {
        if(seats && sg->outbreakwinners >= seats) return true;
        loopv(clients)
        {
            client &c = *clients[i];
            if(c.type != ST_EMPTY && c.isauthed && team_isactive(c.team) &&
               !c.life.locked() && !c.outbreakextracted && c.state.state == CS_ALIVE) return false;
        }
        return true;
    }

    static void activity(const client &c, bool down)
    {
        if(!enabled() || !outbreakfreshposition(&c)) return;
        if(!down) { solo::hearshot(c); solo_event("roundFired",c.clientnum,-1,1,c.state.gunselect); }
        EM_ASM({
            if(Module.director) Module.director.activity($0, $1, $2, $3, $5);
            if(!$3 && $4 && Module.onGunfire) Module.onGunfire($0, $1, $2, $5, $6, $7);
        }, sg->gamemillis, c.state.o.x, c.state.o.y, int(down), int(c.clientnum && !rescueteam(c,*clients[0])), c.clientnum,
           clients[0]->state.o.x, clients[0]->state.o.y);
    }

    static void publish(int phase)
    {
        if(!enabled() || !EM_ASM_INT({ return Module.director ? 1 : 0; })) return;
        const int now = outbreak_round::elapsed(sg->gamemillis);
        solo_run::publish(now);
        const outbreak_layout::point *options = outbreak_layout::checkpoint_exits;
        EM_ASM({
            if(Module.onExitOptions) Module.onExitOptions($0,[[$1,$2],[$3,$4],[$5,$6]],$7);
        }, candidateMask(now), options[0].x, options[0].y, options[1].x, options[1].y, options[2].x, options[2].y,
           clients.length() && team_isactive(clients[0]->team) ? knownSites(now,*clients[0]) : 0);
        if(seats) EM_ASM({
            Module.director.defend($0,$1,!!$2);
        }, boarding, defense.remaining, int(defense.paused()));
        const bool revealed = phase == outbreak_round::EXIT && sg->outbreakexitset;
        const vec exit = revealed ? sg->outbreakexit : vec(0,0,0);
        EM_ASM({
            if(Module.director) Module.director.begin(Module.extractionTime ?? $0, $1, $2 ? [$3,$4,$5] : null);
        }, now, phase, int(revealed), exit.x, exit.y, exit.z);
        loopv(sg->sents)
        {
            const server_entity &item = sg->sents[i];
            if(!item.spawned) continue;
            int kind = sololoot::gun(item.type) >= 0 ? 0 : item.type == I_HEALTH ? 1 :
                       item.type == I_ARMOUR || item.type == I_HELMET ? 2 : -1;
            if(kind >= 0) EM_ASM({ Module.director.supply($0,$1,$2); }, int(item.x),int(item.y),kind);
        }
        loopv(clients)
        {
            const client &c = *clients[i];
            if(c.type == ST_EMPTY || !c.isauthed || !team_isactive(c.team)) continue;
            const int life = c.outbreakextracted ? 3 : c.life.eliminated ? 2 : c.life.redeployAt ? 4 : c.life.bleedend ? 1 :
                             c.state.state == CS_ALIVE ? 0 : 4;
            const bool fresh = life < 2 && outbreakfreshposition(&c);
            if(!fresh || phase == outbreak_round::RESULTS) presence(i,false);
            // First standing arrival per squad and hub, independent of loot
            // availability. A planned route alone is not evidence of a visit.
            if(fresh && life == 0 && !solorogue(i))
            {
                const int team = team_base(c.team);
                loopj(4)
                {
                    if(visited[team] & (1u<<j)) continue;
                    const outbreak_layout::point &hub = outbreak_layout::checkpoint_hubs[j];
                    if(c.state.o.dist(vec(hub.x,hub.y,0)) > 90) continue;
                    visited[team] |= 1u<<j;
                    solo_event("hub",i,team,j,0);
                }
            }
            const sololoot::kit &kit = sololoot::kits[i];
            const int gun = kit.type(kit.active);
            const bool firearm = kit.active < sololoot::KNIFE_SLOT;
            EM_ASM({
                if(Module.onLoadout) Module.onLoadout(Module.extractionTime ?? $0,$1,$2,$3,$4,$5,$6,$7);
            }, now, i, sololives(i), life == 2 || life == 4 ? 0 : c.state.armour,
               gun, firearm ? c.state.mag[gun] : 0, firearm ? c.state.ammo[gun] : 0, kit.grenades);
            // The equipped slot has live engine counters. Holstered guns
            // retain their own magazines, even when both are the same type.
            int rounds = 0;
            loopj(2)
            {
                const sololoot::firearm &slot = kit.slots[j];
                if(slot.type < 0) continue;
                rounds += j == kit.active ? c.state.mag[slot.type]+c.state.ammo[slot.type] : slot.mag+slot.reserve;
            }
            EM_ASM({
                Module.director.player($0,$1,$2,$3,$4,$5 ? [$6,$7,$8] : null,$9,$10,$11,!!$12);
            }, i, soloFaction(c), life, c.state.health, c.life.helper, int(fresh), c.state.o.x, c.state.o.y, c.state.o.z, rounds, c.state.armour, sololives(i), int(solo::protectedFromGrab(i)));
        }
        solo::directinfected();
    }
}
#endif
