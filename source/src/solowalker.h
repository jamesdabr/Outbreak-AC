#ifndef OUTBREAK_SOLO_WALKER_H
#define OUTBREAK_SOLO_WALKER_H

namespace solo_walker
{
    constexpr int HIT_DAMAGE = 14, COOLDOWN_MS = 1050;

    // Each listener must hear two distinct victims. Responding to an alarm
    // is silent, so a crowd can't relay one fight across the map.
    struct alarm
    {
        enum { RANGE = 48, WINDOW_MS = 4000, RUN_MS = 6000 };
        int last = -1, heard = 0, until = 0;

        bool running(int now) const { return now < until; }

        // Return true only on onset. More fighting can extend the run
        // without repeatedly tearing down an investigation route.
        bool hear(int victim, float distanceSquared, int now)
        {
            if(distanceSquared > RANGE*RANGE) return false;
            const bool pair = last >= 0 && last != victim && now-heard <= WINDOW_MS;
            last = victim;
            heard = now;
            if(!pair) return false;
            bool start = !running(now);
            until = now+RUN_MS;
            return start;
        }
    };
}
#endif
