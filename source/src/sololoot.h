#ifndef OUTBREAK_SOLO_LOOT_H
#define OUTBREAK_SOLO_LOOT_H
#include "browser_map_profile.h"

namespace sololoot
{
    inline bool enabled() { return ob_browser_map::checkpoint && !ob_browser_map::walkthrough; }
    inline int gun(int item) { return item == I_AMMO ? GUN_ASSAULT : item == I_CLIPS ? GUN_PISTOL : -1; }
    inline void start(playerstate &p)
    {
        p.primary = GUN_ASSAULT;
        p.gunselect = GUN_KNIFE;
        loopi(NUMGUNS) if(i != GUN_KNIFE) p.mag[i] = p.ammo[i] = 0;
    }
    // Both sides apply this after the stock ammo award. Load from that award,
    // never create extra ammunition on pickup.
    inline int load(playerstate &p, int item)
    {
        int g = gun(item);
        if(g < 0 || p.mag[g] || !p.ammo[g]) return -1;
        p.mag[g] = min(p.ammo[g], int(guns[g].magsize));
        p.ammo[g] -= p.mag[g];
        return g;
    }
}
#endif
