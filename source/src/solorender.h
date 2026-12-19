#ifndef OUTBREAK_SOLO_RENDER_H
#define OUTBREAK_SOLO_RENDER_H

#include "browser_map_profile.h"
#include <emscripten/emscripten.h>

namespace solo_render
{
    // Only active for the main Blackwood view, after minimap and reflection passes.
    struct View
    {
        bool active;
        struct Side { float x, y, z, offset; } sides[4];
        double start, simulation, visibility, terrain, props, actors, objects;
        int draws, models, rejected;
        float nearest;
        string model;

        void begin()
        {
            active = ob_browser_map::checkpoint && !minimap && !editmode;
            if(!active) return;
            draws = models = rejected = 0;
            nearest = 1e9f;
            model[0] = 0;
            // Clip-space inequalities w +/- x >= 0 and w +/- y >= 0.
            loopi(4)
            {
                const int axis = i/2, sign = i%2 ? -1 : 1;
                Side &s = sides[i];
                s.x = mvpmatrix[3] + sign*mvpmatrix[axis];
                s.y = mvpmatrix[7] + sign*mvpmatrix[4+axis];
                s.z = mvpmatrix[11] + sign*mvpmatrix[8+axis];
                s.offset = mvpmatrix[15] + sign*mvpmatrix[12+axis];
            }
        }

        bool outside(float x, float y, float z, float halfxy, float halfz) const
        {
            loopi(4)
            {
                const Side &s = sides[i];
                float farthest = s.offset + x*s.x + y*s.y + z*s.z
                               + halfxy*(fabsf(s.x)+fabsf(s.y)) + halfz*fabsf(s.z);
                if(farthest < -0.01f) return true;
            }
            return false;
        }
    };
    extern View view;
}
#endif
