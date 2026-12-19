#ifndef OUTBREAK_SOLO_LOOT_H
#define OUTBREAK_SOLO_LOOT_H
#include "browser_map_profile.h"

namespace sololoot
{
    void clipShot(const vec &from, vec &end);
    void shotgunRays(int localId, const vec &from, const vec &to, vec *rays);
    bool takeShot(int id, int gun, float *from, float *to);
    inline bool enabled() { return ob_browser_map::checkpoint && !ob_browser_map::walkthrough; }
    // Blackwood reserves the unused akimbo pickup ID for sniper rifles.
    inline int gun(int item) { return item == I_AKIMBO ? GUN_SNIPER : item == I_AMMO ? GUN_ASSAULT : item == I_CLIPS ? GUN_PISTOL : -1; }
    // Map and server entities share indices in the embedded game. Only
    // Blackwood tags shotgun pickups in the unused ammo variant field.
    inline int gun(const entity &e) { return e.type == I_AMMO && e.attr2 == GUN_SHOTGUN ? GUN_SHOTGUN : gun(e.type); }
    inline bool manual(int item) { return gun(item) >= 0 || item == I_GRENADE; }
    inline const char *groundmodel(int g)
    {
        return g == GUN_SHOTGUN ? "outbreak/ground_shotgun" : g == GUN_SNIPER ? "outbreak/ground_sniper" : g == GUN_ASSAULT ? "outbreak/ground_assault" : "outbreak/ground_pistol";
    }
    inline void start(playerstate &p)
    {
        p.primary = GUN_ASSAULT;
        p.gunselect = GUN_KNIFE;
        loopi(NUMGUNS) if(i != GUN_KNIFE) p.mag[i] = p.ammo[i] = 0;
    }

    enum { KNIFE_SLOT = 2, GRENADE_SLOT = 3, SLOT_COUNT = 4, MAX_GRENADES = 2, FUSE_MS = 3000, SWAP_MS = 750, RISE_MS = 900 };
    enum action { READY, DRAW, RELOAD, SWAP, RISE };
    struct firearm
    {
        int type, mag, reserve;
        firearm(int t = -1, int m = 0, int r = 0) : type(t), mag(m), reserve(r) {}
    };
    struct kit
    {
        firearm slots[2];
        int active = KNIFE_SLOT, destination = KNIFE_SLOT;
        int grenades = 0, previous = KNIFE_SLOT, fuseEnd = 0;
        action doing = READY;
        int started = 0, duration = 0, target = -1;
        int type(int slot) const { return slot == GRENADE_SLOT ? GUN_GRENADE : slot == KNIFE_SLOT ? GUN_KNIFE : slots[slot].type; }
        void begin(action a, int now, int ms)
        {
            doing = a;
            started = now;
            duration = ms;
        }
        int shown(int now) const
        {
            return doing == DRAW && (now-started)*2 >= duration ? destination : active;
        }
    };
    extern kit kits[MAXCLIENTS];
    int now();
    void grenadeinput(bool held);
    void blast(const vec &origin);
    void choose(int slot);
    void cycle(int direction);
    void take(bool held);
    void drop();
    bool reload(int cn);
    const char *prompt();
    void renderdrops();
    bool pose(int cn, int &anim, int &base, float &speed);
}
#endif
