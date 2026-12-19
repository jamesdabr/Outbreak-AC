#ifndef OUTBREAK_SOLO_RUN_H
#define OUTBREAK_SOLO_RUN_H
#include "outbreakround.h"

namespace solo_run
{
    enum task { NONE, RECON, SIREN, CACHE };
    static const task stations[] = {RECON,SIREN};
    const int PHASE = outbreak_round::PHASE_MS;
    const int TWO_SITES = PHASE*8/5, EARLY = TWO_SITES-PHASE/10;
    const int SIREN_MS = 45000, COOLDOWN_MS = 45000;
    inline bool active(int now) { return outbreak_round::phase(now) == outbreak_round::RUN; }

    // Two 90-second windows. Give Command time to announce the eliminated
    // exit before offering its abandoned supplies. Neither window overlaps boarding.
    inline int wave(int now)
    {
        if(now >= PHASE*11/10 && now < PHASE*14/10) return 1;
        if(now >= PHASE*33/20 && now < PHASE*39/20) return 2;
        return 0;
    }
    inline int deadline(int wave) { return wave == 1 ? PHASE*14/10 : PHASE*39/20; }
    inline int duration(task t) { return t == RECON ? 5000 : 3000; }
    inline int intelTime(int now, bool secured)
    {
        return secured && now >= EARLY && now < TWO_SITES ? TWO_SITES : now;
    }
    inline int abandoned(int mask)
    {
        return mask == 6 ? 0 : mask == 5 ? 1 : mask == 3 ? 2 : -1;
    }

    struct interaction
    {
        task action = NONE;
        int started = 0;
        void begin(task t, int now)
        {
            if(action != t) { action = t; started = now; }
        }
        bool complete(int now) const { return action != NONE && now-started >= duration(action); }
    };
}
#endif
