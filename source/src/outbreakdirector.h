#ifndef OUTBREAK_DIRECTOR_H
#define OUTBREAK_DIRECTOR_H

// Only the embedded Blackwood server owns the infected pool.
namespace solo
{
    void hearshot(const client &shooter);
    void resetinfected();
    void directinfected();
    bool hitinfected(client &c, shotevent &shot);
}
extern bool infectedintersection(const vec &, const vec &, const playerent &, float &);
#include <emscripten/emscripten.h>
namespace solo_director
{
    static bool enabled()
    {
        return m_fourteam && ob_browser_map::checkpoint && !ob_browser_map::walkthrough;
    }

    static int seats, boarding;
    static void reset()
    {
        seats = boarding = 0;
        EM_ASM({
            Module.extractionTime = undefined;
            if(Module.director) Module.director.reset();
        });
    }

    // Lock the Director's offer once. Rescues and deaths never move the goalposts.
    static void updateboarding()
    {
        int alive = 0, teams = 0;
        bool represented[OUTBREAK_TEAM_COUNT] = {};
        bool approaching = false;
        loopv(clients)
        {
            client &c = *clients[i];
            if(c.type == ST_EMPTY || !c.isauthed || !team_isactive(c.team) ||
               c.outbreakextracted || c.life.eliminated || c.state.state != CS_ALIVE) continue;
            ++alive;
            int team = team_base(c.team);
            if(!represented[team]) { represented[team] = true; ++teams; }
            if(!c.life.locked() && outbreakfreshposition(&c) &&
               vec(c.state.o).sub(sg->outbreakexit).sqrxy() <= 80*80) approaching = true;
        }
        if(!seats && alive)
            seats = clamp(EM_ASM_INT({ return Module.director.open($0,$1); }, alive, teams), 1, alive);
        if(!boarding && approaching)
        {
            boarding = sg->gamemillis + 30000;
            EM_ASM({ Module.director.defend($0); }, boarding);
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
        if(!down) solo::hearshot(c);
        EM_ASM({
            if(Module.director) Module.director.activity($0, $1, $2, $3);
            if(!$3 && $4 && Module.onGunfire) Module.onGunfire($0, $1, $2, $5);
        }, sg->gamemillis, c.state.o.x, c.state.o.y, int(down), int(c.team != clients[0]->team), c.clientnum);
    }

    static void publish(int phase)
    {
        if(!enabled() || !EM_ASM_INT({ return Module.director ? 1 : 0; })) return;
        const bool revealed = phase != outbreak_round::GATHER && sg->outbreakexitset;
        const vec exit = revealed ? sg->outbreakexit : vec(0,0,0);
        EM_ASM({
            if(Module.director) Module.director.begin(Module.extractionTime ?? $0, $1, $2 ? [$3,$4,$5] : null);
        }, outbreak_round::elapsed(sg->gamemillis), phase, int(revealed), exit.x, exit.y, exit.z);
        loopv(clients)
        {
            const client &c = *clients[i];
            if(c.type == ST_EMPTY || !c.isauthed || !team_isactive(c.team)) continue;
            const int life = c.outbreakextracted ? 3 : c.life.eliminated ? 2 : c.life.bleedend ? 1 :
                             c.state.state == CS_ALIVE ? 0 : 4;
            const bool fresh = life < 2 && outbreakfreshposition(&c);
            EM_ASM({
                if(Module.director) Module.director.player($0, $1, $2, $3, $4, $5 ? [$6,$7,$8] : null);
            }, i, team_base(c.team), life, c.state.health, c.life.helper, int(fresh), c.state.o.x, c.state.o.y, c.state.o.z);
        }
        solo::directinfected();
    }
}
#endif
