#ifndef OUTBREAK_SOLO_EXTRACTION_H
#define OUTBREAK_SOLO_EXTRACTION_H

#include "outbreakround.h"

namespace solo_director
{
    // The round chooses one of the other two sites with equal probability.
    // Callers share this choice so polling the HUD cannot reveal a third mask.
    inline int visibleSites(int now, int actual, int alternate)
    {
        const int phase = outbreak_round::phase(now);
        if(phase == outbreak_round::GATHER || phase == outbreak_round::RESULTS || actual < 0 || actual >= 3) return 0;
        if(phase == outbreak_round::EXIT) return 1 << actual;
        if(now < outbreak_round::PHASE_MS*8/5) return 7;
        return (1 << actual) | (1 << ((actual+1+alternate)%3));
    }

    struct defenseClock
    {
        enum { HOLD_MS = 60000, GRACE_MS = 10000, RADIUS = 32 };
        int remaining = HOLD_MS, last = -1, vacantSince = -1, openedAt = 0;
        bool occupied = false;

        bool paused() const { return vacantSince >= 0 && !openedAt; }
        int deadline() const { return openedAt ? openedAt : occupied ? last+remaining : 0; }

        // Count only intervals bracketed by a standing defender. An empty
        // sample cannot open boarding on the tick the last defender leaves.
        void update(int now, bool present)
        {
            if(openedAt) return;
            if(occupied && present)
            {
                remaining -= now-last;
                if(remaining <= 0)
                {
                    remaining = 0;
                    openedAt = now;
                }
            }
            if(occupied && !present) vacantSince = now;
            if(!occupied && vacantSince >= 0 && now > vacantSince+GRACE_MS)
            {
                int start = last > vacantSince+GRACE_MS ? last : vacantSince+GRACE_MS;
                remaining += now-start;
                if(remaining >= HOLD_MS) remaining = HOLD_MS;
            }
            if(present) vacantSince = -1;
            occupied = present;
            last = now;
        }
    };
}
#endif
