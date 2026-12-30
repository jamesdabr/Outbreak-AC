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

    enum approach { AGGRESSIVE, CAUTIOUS, OPPORTUNIST, OBJECTIVE };
    struct encounter
    {
        int style = CAUTIOUS, threat = UNKNOWN;
        int friendly = 1, opposing = 1;
        int standing = 0, seats = 0;
        bool retaliation = false, downed = false, vulnerable = false;
        bool rebuilding = false, contested = false, nearExit = false, inRing = false;
    };

    inline reason assess(const encounter &e, int now, float distance)
    {
        if(e.retaliation) return RETALIATE;
        if(e.downed) return PASS;
        const bool aggressive = e.style == AGGRESSIVE;
        const bool outnumbered = e.friendly < e.opposing;
        const bool advantage = e.friendly > e.opposing;
        const bool exit = outbreak_round::exit_open(now);
        // Pressure on the approach depends on the actual shortage. Inside
        // the ring even a cautious survivor will contest the last seat.
        if(exit && e.nearExit && e.seats > 0 && e.standing > e.seats)
        {
            const bool critical = e.seats == 1 || e.seats < e.friendly + e.opposing;
            if(e.inRing && (critical || distance < 8)) return SEATS;
            if(!e.vulnerable && (!outnumbered || critical) &&
               (e.threat >= HOSTILE || (aggressive && distance < 36) ||
                (e.style == OBJECTIVE && (e.inRing || critical)) ||
                (e.style == OPPORTUNIST && (advantage || critical)) ||
                (e.inRing && advantage))) return SEATS;
        }
        if(e.threat >= HOSTILE && distance < (e.threat == RUTHLESS ? 40 : 28))
        {
            if(e.vulnerable || (outnumbered && distance > 10) ||
               (e.threat == RUTHLESS && !aggressive && !advantage && distance > 12)) return AVOID;
            return THREAT;
        }
        if(e.vulnerable || exit) return PASS;
        if(outnumbered) return distance < 24 ? AVOID : PASS;
        if(e.rebuilding && distance > 10) return PASS;
        if(now < outbreak_round::PHASE_MS)
            return e.contested && aggressive && distance < 12 ? SUPPLIES : PASS;

        // During the run, contest a shared destination more readily than
        // a passing stranger. Cautious groups need backup or a warning.
        if(e.contested && (aggressive || e.style == OBJECTIVE ||
           (e.style == OPPORTUNIST && (advantage || distance < 22)) ||
           (e.style == CAUTIOUS && (advantage || e.threat == SUSPICIOUS) && distance < 14)))
            return SUPPLIES;
        if((aggressive && distance < 26) ||
           (e.style == OPPORTUNIST && advantage && distance < 16)) return ENCOUNTER;
        return PASS;
    }
}
#endif
