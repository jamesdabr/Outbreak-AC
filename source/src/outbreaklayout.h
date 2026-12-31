#ifndef OUTBREAKLAYOUT_H
#define OUTBREAKLAYOUT_H

#ifdef OUTBREAK_BROWSER_SOLO
#include "browser_map_profile.h"
#endif

namespace outbreak_layout
{
    // Coordinates refer to the floor of the official ac_desert map.
    struct point { int x, y, z; };
    static const point starts[4][4] = {
        { {86,86,2}, {82,88,2}, {88,90,2}, {91,86,2} },
        { {166,110,0}, {162,108,0}, {164,114,0}, {170,108,0} },
        { {89,148,-8}, {85,146,-8}, {91,152,-8}, {93,146,-8} },
        { {167,178,5}, {169,174,5}, {169,182,5}, {162,178,5} }
    };
    static const int yaw[] = { 135, 225, 45, 315 };
    static const point exits[] = { {85,117,0}, {120,122,-2}, {160,147,0} };
#ifdef OUTBREAK_BROWSER_SOLO
    #include "checkpoint_layout.h" // generated alongside the solo map by checkpoint.py
    inline int &townplan()
    {
        static int selected = 0;
        return selected;
    }
    inline const town_starts &active_starts() { return layout_for(townplan()); }
#endif
    inline bool configured(const char *name)
    {
#ifdef OUTBREAK_BROWSER_SOLO
        return ob_browser_map::name_matches(behindpath(name));
#else
        return !strcmp(behindpath(name), "ac_desert");
#endif
    }
    inline const point &start(int area, int slot)
    {
#ifdef OUTBREAK_BROWSER_SOLO
        if(ob_browser_map::checkpoint)
            return ob_browser_map::walkthrough ? active_starts().walks[ob_browser_map::walksite] : active_starts().squads[area][slot];
#endif
        return starts[area][slot];
    }
    inline int facing(int area)
    {
#ifdef OUTBREAK_BROWSER_SOLO
        if(ob_browser_map::checkpoint)
        {
            if(!ob_browser_map::walkthrough) return active_starts().yaw[area];
            int district = ob_browser_map::walksite - 3;
            return district >= 0 && district < 4 ? active_starts().yaw[district] : 0;
        }
#endif
        return yaw[area];
    }
}
#endif
