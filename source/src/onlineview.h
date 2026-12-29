#ifndef OUTBREAK_ONLINE_VIEW_H
#define OUTBREAK_ONLINE_VIEW_H

// Included by main.cpp for the browser build. The dedicated service owns the
// round. A frame contains the viewer, partner and up to 16 Walker slots.
#include "farmhand.h"
namespace onlineview
{
    enum { WIDTH = 8, WALKERS = 16 };
    struct pose
    {
        float x, y, yaw, moving, health, action, present, variant;
    };
    static_assert(sizeof(pose) == WIDTH*sizeof(float), "Online view layout changed");
    static pose actors[2+WALKERS];
    static playerent *partner;

    void start()
    {
        gamemode = GMODE_OUTBREAKTEAMS;
        partner = newplayerent();
        playerent *survivors[] = {player1, partner};
        for(playerent *d : survivors)
        {
            d->team = TEAM_CLA;
            d->state = CS_ALIVE;
            d->onfloor = true;
            d->eyeheight = d->maxeyeheight;
            d->o = vec(512,572,d->eyeheight);
            d->yaw = d->pitch = 0;
            d->selectweapon(GUN_ASSAULT);
            d->mag[GUN_ASSAULT] = 30;
        }
        player1->clientnum = 0;
        partner->clientnum = 1;
        EM_ASM({ Module.coop.loaded(); });
    }

    void frame()
    {
        // Only camera angles and button states leave the browser. No
        // predicted position or local damage is sent to the service.
        const bool updated = EM_ASM_INT({
            return Module.coop.frame($0, $1, $2, $3);
        }, actors, WIDTH*(2+WALKERS), player1->yaw, player1->pitch);
        if(!updated) return;
        loopi(2)
        {
            const pose &p = actors[i];
            playerent &d = i ? *partner : *player1;
            if(i) d.yaw = p.yaw;
            d.o = vec(p.x,p.y,d.eyeheight);
            d.move = p.moving ? 1 : 0;
            d.strafe = 0;
            d.timeinair = 0;
            d.attacking = false;
            d.combat.downed = p.health <= 0;
            if(p.health < d.health) d.lastpain = lastmillis;
            d.health = int(p.health);
            if(p.action)
            {
                d.lastaction = lastmillis;
                d.lastattackweapon = d.weaponsel;
            }
        }
    }

    void render()
    {
        if(actors[1].present) renderclientp(partner);
        static farmhand_actor walkers[WALKERS];
        loopi(WALKERS)
        {
            const pose &p = actors[i+2];
            if(!p.present) continue;
            farmhand_actor &w = walkers[i];
            const int variant = clamp(int(p.variant), 0, constarraysize(outbreak_layout::walker_models)-1);
            w.animate(p.health <= 0 ? ANIM_DEATH : p.action ? ANIM_ATTACK : p.moving ? ANIM_RUN : ANIM_IDLE);
            const int flags = ANIM_DYNALLOC | (p.health > 0 && !p.action ? ANIM_LOOP : 0);
            rendermodel(outbreak_layout::walker_models[variant], w.clip | flags, 0, 0,
                        vec(p.x,p.y,0), 0, p.yaw, 0, 0, w.since, &w);
        }
    }

    void waypoint()
    {
        vec4 clip;
        vec point(outbreak_layout::checkpoint_exits[0].x, outbreak_layout::checkpoint_exits[0].y, 6);
        mvpmatrix.transform(point, clip);
        const float x = clip.w > .01f ? clip.x/clip.w : (clip.x < 0 ? -2.f : 2.f);
        const float y = clip.w > .01f ? clip.y/clip.w : 0.f;
        EM_ASM({ Module.onExitMarker($0,$1,$2); }, x, y, int(sqrtf(point.sub(player1->o).sqrxy())));
    }
}
#endif
