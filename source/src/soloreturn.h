#ifndef OUTBREAK_SOLO_RETURN_H
#define OUTBREAK_SOLO_RETURN_H
#include "outbreakround.h"

namespace solo_return
{
    // The wait is set on death. All outstanding returns land by the
    // start of extraction, before the Director chooses the seat count.
    inline int deadline(int now)
    {
        const int phase = outbreak_round::phase(now);
        if(phase >= outbreak_round::EXIT) return 0;
        const int due = now + (phase == outbreak_round::GATHER ? 20000 : 30000);
        const int cutoff = 2*outbreak_round::PHASE_MS;
        return due < cutoff ? due : cutoff;
    }
}
#endif
