#ifndef OUTBREAK_SOLO_DETAIL_H
#define OUTBREAK_SOLO_DETAIL_H

namespace solo_render
{
    // Base the next view on actual submissions. Count once per main view,
    // so actor slot order, the minimap and offscreen hordes cannot set quality.
    struct Crowd
    {
        bool dense = false;
        int quietSince = -1;

        void observe(int submitted, int now)
        {
            if(submitted>=40) dense = true;
            if(!dense || submitted>=28) quietSince = -1;
            else if(quietSince<0 || now<quietSince) quietSince = now;
            else if(now-quietSince>=250) { dense = false; quietSince = -1; }
        }
    };

    struct Quality
    {
        int level, hz;

        // Only sample the looping pose clock. Actors still move every frame.
        int poseBase(int now, int since, int slot) const
        {
            if(!level) return since;
            const int phase = (slot % (level==1 ? 4 : 2))*137;
            const int sampled = int((long long)now*hz/1000*1000/hz);
            return now - sampled - phase;
        }
    };

    inline Quality quality(float distance, bool predator, bool priority, bool peripheral, bool idle)
    {
        if(priority || distance<20) return {0,0};
        if(predator)
        {
            // The three non-Apex predator rigs only ship two reduced meshes.
            if(distance<50) return {0,0};
            return distance<100 ? Quality{1,30} : Quality{2,15};
        }
        if(peripheral)
        {
            if(distance<32) return {1,24};
            if(distance<64) return {2,12};
            return {3,idle ? 6 : 8};
        }
        if(distance<50) return {1,30};
        return distance<100 ? Quality{2,15} : Quality{3,8};
    }
}
#endif
