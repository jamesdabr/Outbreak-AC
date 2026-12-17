#ifndef OUTBREAK_DIRECTOR_H
#define OUTBREAK_DIRECTOR_H

// Included by the local browser server only. This observer never accepts a
// command from JavaScript or touches the server's random sequence.
#include <emscripten/emscripten.h>
namespace director_preview
{
    static bool enabled()
    {
        return m_fourteam && ob_browser_map::checkpoint && !ob_browser_map::walkthrough;
    }

    static void activity(const client &c, bool down)
    {
        if(!enabled() || !outbreakfreshposition(&c)) return;
        EM_ASM({
            if(Module.director) Module.director.activity($0, $1, $2, $3);
        }, sg->gamemillis, c.state.o.x, c.state.o.y, int(down));
    }

    static void publish(int phase)
    {
        if(!enabled()) return;
        const bool revealed = phase != outbreak_round::GATHER && sg->outbreakexitset;
        const vec exit = revealed ? sg->outbreakexit : vec(0,0,0);
        EM_ASM({
            if(Module.director) Module.director.begin($0, $1, $2 ? [$3,$4,$5] : null);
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
        EM_ASM({ if(Module.director) Module.director.finish(); });
    }
}
#endif
