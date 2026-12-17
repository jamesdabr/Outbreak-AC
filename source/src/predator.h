#ifndef OUTBREAK_PREDATOR_H
#define OUTBREAK_PREDATOR_H
#include "browser_map_profile.h"
#include "farmhand.h"

// One local encounter per walkthrough. The two escorts exist before a scream.
struct predator_actor : farmhand_actor
{
    enum kind { SCREAMER, BRUTE, APEX };
    enum phase { TRACK, WINDUP, SCREAM, SPIT, CHARGE, SLAM, RECOVER, DEAD };
    kind species;
    phase stage;
    int elapsed, hp, maximum, alert, pool, impact, wave;
    bool spitnext, stunned, burning;
    vec direction, acid, origin;
    farmhand_actor escorts[2];

    predator_actor() : stage(TRACK), elapsed(0), alert(0), pool(0), impact(0), wave(0),
        spitnext(false), stunned(false), burning(false), direction(0,1,0), acid(0,0,0), origin(0,0,0)
    {
        using namespace ob_browser_map;
        species = walksite == apex_hunt ? APEX : walksite == brute_hunt ? BRUTE : SCREAMER;
        maximum = hp = species == APEX ? 16 : species == BRUTE ? 8 : 5;
        radius = species == APEX ? 1.65f : species == BRUTE ? 1.4f : 1;
        eyeheight = maxeyeheight = species == APEX ? 8.0f : species == BRUTE ? 6.1f : 5.4f;
        aboveeye = 1;
        o = species == APEX ? vec(512,456,eyeheight) : vec(176,818,eyeheight);
        yaw = 180;
        loopi(2)
        {
            escorts[i].o = vec(176+(i ? 8 : -8), 822, escorts[i].eyeheight);
            escorts[i].yaw = 180;
        }
    }

    void enter(phase next)
    {
        static const int clips[] = { ANIM_IDLE, ANIM_CROUCH_IDLE, ANIM_ATTACK, ANIM_JUMP,
                                     ANIM_ATTACK, ANIM_ATTACK, ANIM_PAIN, ANIM_DEATH };
        stage = next;
        elapsed = 0;
        stunned = false;
        animate(clips[next]);
        if(next == DEAD) alert = pool = wave = impact = 0;
    }
    void shot(const vec &from, const vec &to);
};

inline predator_actor &predator()
{
    static predator_actor actor;
    return actor;
}
#endif
