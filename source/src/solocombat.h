#ifndef OUTBREAK_SOLO_COMBAT_H
#define OUTBREAK_SOLO_COMBAT_H

namespace solo_combat
{
    // Remember identity only. The ordinary scan still requires a fresh,
    // visible, standing opponent before the CPU can aim or seek cover.
    struct attacker
    {
        int id = -1, until = 0;
        void hit(int cn, int now) { id = cn; until = now+4000; }
        bool recent(int cn, int now) const { return cn >= 0 && cn == id && now < until; }
    };

    inline bool engage(float range, float normal, bool retaliating, bool defending, bool boarding)
    {
        if(boarding) return range < 8;
        return defending || retaliating || range < normal;
    }

    enum target { NONE, INFECTED, SURVIVOR };
    inline target select(bool rival, bool infected, bool urgent)
    {
        if(infected && (urgent || !rival)) return INFECTED;
        return rival ? SURVIVOR : NONE;
    }
}
#endif
