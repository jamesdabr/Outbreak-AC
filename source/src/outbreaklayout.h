#ifndef OUTBREAKLAYOUT_H
#define OUTBREAKLAYOUT_H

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
    inline bool configured(const char *name) { return !strcmp(behindpath(name), "ac_desert"); }
}
#endif
