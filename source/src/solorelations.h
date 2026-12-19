#ifndef OUTBREAK_SOLO_RELATIONS_H
#define OUTBREAK_SOLO_RELATIONS_H
#include "outbreakround.h"

// CPU willingness to initiate combat. Damage, line of sight and weapon range
// stay with the server and the ordinary target selector.
namespace solo_relations
{
    enum reason { PASS, RETALIATE, SUPPLIES, ENCOUNTER, SEATS };
    struct pair
    {
        int until = 0, nextReport = 0, last = -1;
        void attacked(int now) { until = now + 60000; }
    };

    inline reason assess(const pair &memory, int now, float distance, bool aggressive,
                         bool opportunist, bool contested, bool scarce, bool nearExit,
                         bool downed, bool vulnerable)
    {
        if(now < memory.until) return RETALIATE;
        if(downed) return PASS;
        if(outbreak_round::exit_open(now) && scarce && nearExit) return SEATS;
        if(vulnerable) return PASS;
        if(contested && ((aggressive && distance < 24) || (opportunist && distance < 12))) return SUPPLIES;
        if(now >= outbreak_round::PHASE_MS && ((aggressive && distance < 36) ||
           (opportunist && distance < 20))) return ENCOUNTER;
        return PASS;
    }
}
#endif
