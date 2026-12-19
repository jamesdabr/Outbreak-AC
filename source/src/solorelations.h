#ifndef OUTBREAK_SOLO_RELATIONS_H
#define OUTBREAK_SOLO_RELATIONS_H
#include "outbreakround.h"

// CPU willingness to initiate combat. Damage, line of sight and weapon range
// stay with the server and the ordinary target selector.
namespace solo_relations
{
    enum reason { PASS, RETALIATE, SUPPLIES, ENCOUNTER, SEATS, THREAT, AVOID };
    struct pair
    {
        int until = 0, nextReport = 0, last = -1;
        void attacked(int now) { until = now + 60000; }
    };

    enum standing { UNKNOWN, SUSPICIOUS, HOSTILE, RUTHLESS };
    struct reputation
    {
        int incidents = 0, executions = 0, level = UNKNOWN;
        unsigned victims = 0;

        // Bursts count once. A new exchange requires a minute without damage
        // in either direction. A deliberate finish is a separate decision.
        bool record(int now, int foe, const pair &ours, const pair &theirs, bool finish)
        {
            if(!finish && (now < ours.until || now < theirs.until)) return false;
            if(finish) ++executions;
            else ++incidents;
            victims |= 1u << foe;
            int score = incidents + executions*2;
            bool multiple = (victims & (victims-1)) != 0;
            int next = score >= 4 && (multiple || executions) ? RUTHLESS :
                       score >= 2 ? HOSTILE : SUSPICIOUS;
            if(next <= level) return false;
            level = next;
            return true;
        }
    };

    inline reason assess(const pair &memory, int now, float distance, bool aggressive,
                         bool opportunist, bool contested, bool scarce, bool nearExit,
                         bool downed, bool vulnerable, int threat = UNKNOWN)
    {
        if(now < memory.until) return RETALIATE;
        if(downed) return PASS;
        if(outbreak_round::exit_open(now) && scarce && nearExit) return SEATS;
        if(threat >= HOSTILE && distance < (threat == RUTHLESS ? 40 : 28))
        {
            if(vulnerable || (threat == RUTHLESS && !aggressive && distance > 12)) return AVOID;
            return THREAT;
        }
        if(vulnerable) return PASS;
        if(threat == SUSPICIOUS && !aggressive && distance > 10) return PASS;
        if(contested && ((aggressive && distance < 24) || (opportunist && distance < 12))) return SUPPLIES;
        if(now >= outbreak_round::PHASE_MS && ((aggressive && distance < 36) ||
           (opportunist && distance < 20))) return ENCOUNTER;
        return PASS;
    }
}
#endif
