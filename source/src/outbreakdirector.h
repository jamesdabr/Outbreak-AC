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
