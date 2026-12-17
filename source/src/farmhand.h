#ifndef OUTBREAK_FARMHAND_H
#define OUTBREAK_FARMHAND_H

// A single local walkthrough actor, never registered as a survivor or CPU.
// The embedded server moves it and MD3 uses its animation history for blending.
struct farmhand_actor : playerent
{
    int clip, since, previous, started, lastseen, waypoint;
    vec target;
    bool pursuing;

    farmhand_actor() : clip(ANIM_IDLE), since(0), previous(-1), started(0), lastseen(-1), waypoint(-1),
                       target(182, 828, 0), pursuing(false)
    {
        o = vec(170, 828, eyeheight);
        yaw = 90;
        aboveeye = 1.45f;
    }

    void animate(int next)
    {
        if(next == clip) return;
        clip = next;
        since = lastmillis;
    }
};

inline farmhand_actor &farmhand()
{
    static farmhand_actor actor;
    return actor;
}
#endif
