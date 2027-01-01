#ifndef OUTBREAK_SOLO_RENDER_H
#define OUTBREAK_SOLO_RENDER_H

#include "browser_map_profile.h"
#include "solodetail.h"
#include <emscripten/emscripten.h>

namespace solo_town { void load(); }

namespace solo_render
{
    // Stain individual actors without touching shared skins or pose buffers.
    // Anchor each impact to the closest animated vertex once, then keep the
    // same vertex colors through gait changes and the collapse animation.
    struct Wounds
    {
        vec impacts[3];
        int pending = 0;
        vector<uchar> tint;

        void clear() { pending = 0; tint.setsize(0); }
        void hit(const vec &point)
        {
            if(pending < 3) impacts[pending++] = point;
        }

        void project(const glmatrixf &matrix, const vec *vertices, int count)
        {
            if(tint.length() != count)
            {
                tint.setsize(0);
                loopi(count) tint.add(0);
            }
            while(pending)
            {
                const vec &point = impacts[--pending];
                int nearest = 0;
                float best = 1e9f;
                loopi(count)
                {
                    const vec &v = vertices[i];
                    vec world(matrix.transformx(v),matrix.transformy(v),matrix.transformz(v));
                    float dist = world.sub(point).squaredlen();
                    if(dist < best) { best = dist; nearest = i; }
                }
                loopi(count)
                {
                    float r2 = vec(vertices[i]).sub(vertices[nearest]).squaredlen();
                    if(r2 < .13f) tint[i] = max(int(tint[i]), int(245*(1-r2/.13f)));
                }
            }
        }
    };

    inline void infectedModel(string &path, const char *base, int level)
    {
        if(level) formatstring(path)("%s/lod%d", base, level);
        else copystring(path, base);
    }

    // Only active for the main Blackwood view, after minimap and reflection passes.
    struct View
    {
        bool active, squads;
        Crowd crowd;
        struct Side { float x, y, z, offset; } sides[4];
        double start, simulation, visibility, terrain, props, ray, actors, objects;
        int draws, models, rejected, infected[4];
        float nearest;
        string model;
        int townVertices;

        Quality infectedQuality(const vec &foot, float distance, bool predator, bool crawler,
                                bool priority, int clip) const
        {
            // A restraint can keep playing the attack after strike clears.
            if(squads && (clip==ANIM_ATTACK || clip==ANIM_CROUCH_ATTACK)) priority = true;
            bool peripheral = false;
            if(active && squads && crowd.dense && !predator && !priority && distance>=20)
            {
                // Keep the original detail near the crosshair. The body
                // envelope includes the head and widens slightly with range.
                vec delta = vec(foot).sub(camera1->o);
                delta.z += crawler ? .9f : 3.f;
                const float depth = delta.dot(camdir);
                const float radius = (crawler ? 1.8f : 3.4f)+.025f*depth;
                peripheral = depth<=0 || delta.squaredlen()-depth*depth > radius*radius;
            }
            return quality(distance,predator,priority,peripheral,clip==ANIM_IDLE);
        }

        void begin()
        {
            active = ob_browser_map::checkpoint && !minimap && !editmode;
            if(!active) return;
            if(squads) crowd.observe(infected[0]+infected[1]+infected[2]+infected[3],lastmillis);
            draws = models = rejected = townVertices = 0;
            loopi(4) infected[i] = 0;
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
