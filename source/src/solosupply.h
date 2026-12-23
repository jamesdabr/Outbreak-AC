#ifndef OUTBREAK_SOLO_SUPPLY_H
#define OUTBREAK_SOLO_SUPPLY_H

namespace solo_supply
{
    // One search per life. Keep a useful approach through small detours,
    // but give another cache a turn if a wall or prop stops progress.
    struct search
    {
        int target = -1, progress = 0, skip = -1, retry = 0;
        float best = 0;
        void observe(int id, float distance, int now)
        {
            if(target != id || distance < best-2)
            {
                target = id;
                best = distance;
                progress = now;
            }
            else if(id != -1 && now-progress >= 7000)
            {
                skip = id;
                retry = now+15000;
                target = -1;
            }
        }
        bool blocked(int id, int now) const { return skip == id && now < retry; }
    };

    inline float radius(bool dry, bool regroup, bool fleeing, bool exit, bool running, bool cautious)
    {
        if(exit) return 20;
        if(dry) return fleeing ? 65 : 300;
        if(fleeing || regroup) return 12;
        return running ? 36 : cautious ? 160 : 100;
    }
}
#endif
