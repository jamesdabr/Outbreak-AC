#ifndef OUTBREAK_SOLO_SAFETY_H
#define OUTBREAK_SOLO_SAFETY_H

namespace solo_safety
{
    // Independent of the server's permanent friendly-death counter. A
    // revived down can still warn the squad about a second incident.
    enum trust { NORMAL, CAUTIOUS, DISTRUST };
    struct history
    {
        int last = -1, waryUntil = 0, avoidUntil = 0;
        trust level(int now) const
        {
            return now < avoidUntil ? DISTRUST : now < waryUntil ? CAUTIOUS : NORMAL;
        }
        void down(int now)
        {
            if(last >= 0 && now-last < 60000) avoidUntil = now+60000;
            last = now;
            waryUntil = now+20000;
        }
        void death(int now) { avoidUntil = now+60000; }
    };

    inline bool withdraw(int health, int armour, int rivals, int friends, bool armed)
    {
        return rivals > 0 && (!armed || (health < 45 && armour < 25) || rivals > friends+1);
    }

    // The four starting districts form a square. Pick one adjacent hub
    // per district in clockwise or anticlockwise order without exit data.
    inline int separateHub(bool east, bool south, bool reverse)
    {
        return ((east != south) != reverse) ? (east ? 3 : 2) : (south ? 1 : 0);
    }
}
#endif
