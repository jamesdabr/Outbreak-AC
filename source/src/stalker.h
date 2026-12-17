#ifndef OUTBREAK_STALKER_H
#define OUTBREAK_STALKER_H
#include "browser_map_profile.h"
#include "farmhand.h"

// Local encounter only. No survivor slot, network messages or round state.
struct stalker_actor : farmhand_actor
{
    enum phase { HUNT, COIL, LEAP, PIN, RECOVER, DEAD };
    phase stage;
    int elapsed, taps, hits;
    float lift;
    vec launch;
    stalker_actor() : stage(HUNT), elapsed(0), taps(0), hits(0), lift(0), launch(0,0,0)
    {
        o = vec(172, 819, 2.6f);
        eyeheight = maxeyeheight = 2.6f;
        aboveeye = .65f;
        yaw = 168;
    }

    void enter(phase next)
    {
        static const int clips[] = { ANIM_IDLE, ANIM_CROUCH_IDLE, ANIM_JUMP, ANIM_ATTACK, ANIM_PAIN, ANIM_DEATH };
        stage = next;
        elapsed = taps = 0;
        waypoint = -1;
        lift = 0;
        aboveeye = .65f;
        animate(clips[next]);
    }

    void shot(const vec &from, const vec &to);
};

inline stalker_actor &stalker()
{
    static stalker_actor actor;
    return actor;
}
#endif
