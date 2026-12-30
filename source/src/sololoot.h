#ifndef OUTBREAK_SOLO_LOOT_H
#define OUTBREAK_SOLO_LOOT_H
#include "browser_map_profile.h"

#ifdef OUTBREAK_AUTHORITY
static constexpr int MAX_HUMANS = 16;
extern int humanPlayers;
#else
static constexpr int humanPlayers = 1;
#endif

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
    enum action { READY, RELOAD, SWAP, RISE };
    // Radius on a plane one unit in front of the muzzle. Keep the heat on
    // the firearm so tapping the slot keys cannot reset burst accuracy.
    struct bloom
    {
        int fired = -1000;
        float heat = 0;
        float remaining(int time) const
        {
            return max(0.f, heat - max(0,time-fired-120)/320.f);
        }
        void shot(int time)
        {
            heat = min(1.f, remaining(time)+.34f);
            fired = time;
        }
        float radius(int time, int gun, bool moving, bool airborne, bool crouching) const
        {
            if(gun != GUN_ASSAULT && gun != GUN_PISTOL) return 0;
            const float motion = airborne ? .016f : moving ? .008f : 0.f;
            return (motion + remaining(time)*(gun == GUN_ASSAULT ? .027f : .016f)) *
                   (crouching && !airborne ? .8f : 1.f);
        }
    };
    struct firearm
    {
        int type, mag, reserve;
        firearm(int t = -1, int m = 0, int r = 0) : type(t), mag(m), reserve(r) {}
    };
    struct kit
    {
        firearm slots[2];
        bloom spread[KNIFE_SLOT];
        int active = KNIFE_SLOT;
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
    };
    extern kit kits[MAXCLIENTS];
    float aimRadius();
    bool teammate(int cn, int mover=0);
    bool passThrough(int mover, int other);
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
