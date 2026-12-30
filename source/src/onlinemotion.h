#ifndef OUTBREAK_ONLINE_MOTION_H
#define OUTBREAK_ONLINE_MOTION_H

// The same fixed-size movement slice runs in the authority and in the
// owning browser. Only the latter sets replay, and never runs serverslice.
namespace online_motion
{
    enum { STEP=5, SLICES=10, MAX_REPLAY=48, MAX_BODIES=256, REVISION=2 };
    struct command { float forward, right, yaw, pitch, buttons; };
    struct body { float x,y,z,eye,walker; };
    struct checkpoint
    {
        float x,y,z,vx,vy,vz,eye,eyevel,floor,air,ladder,water,crouch,aircrouch,
              jumped,lastjump,jumpheight,speed,pitchvel,roll,clock;
        void capture(const playerent &d, float movement)
        {
            *this={d.newpos.x,d.newpos.y,d.newpos.z,d.vel.x,d.vel.y,d.vel.z,d.eyeheight,d.eyeheightvel,
                float(d.onfloor),float(d.timeinair),float(d.onladder),float(d.inwater),
                float(d.crouching),float(d.crouchedinair),float(d.jumpd),float(d.lastjump),
                d.lastjumpheight,movement,d.pitchvel,d.movroll,float(lastmillis)};
        }
        void restore(playerent &d) const
        {
            d.o=vec(x,y,z+eye);
            d.vel=vec(vx,vy,vz);
            d.eyeheight=eye;
            d.eyeheightvel=eyevel;
            d.onfloor=floor!=0;
            d.timeinair=int(air);
            d.onladder=ladder!=0;
            d.inwater=water!=0;
            d.crouching=d.trycrouch=crouch!=0;
            d.crouchedinair=aircrouch!=0;
            d.jumpd=jumped!=0;
            d.lastjump=int(lastjump);
            d.lastjumpheight=jumpheight;
            d.pitchvel=pitchvel;
            d.movroll=roll;
            d.resetinterp();
        }
    };
    static_assert(sizeof(checkpoint)==21*sizeof(float),"online checkpoint layout");
    struct prediction
    {
        checkpoint state;
        command steps[MAX_REPLAY];
        body bodies[MAX_BODIES];
        int count;
    };
    extern prediction *replay;

    // Use the weapon table for physical impulse and pitch, independently
    // of the authoritative ray/spread roll. Prediction never rolls damage.
    inline void kick(playerent &d, int gun, int burst)
    {
        if(gun!=GUN_PISTOL && gun!=GUN_ASSAULT && gun!=GUN_SNIPER && gun!=GUN_SHOTGUN) return;
        const guninfo &g=guns[gun];
        const float yaw=(d.yaw-90)*RAD,pitch=d.pitch*RAD;
        const float scale=(d.crouching?.75f:1.f)*(d.scoping && gun==GUN_SNIPER?1.f/3:1.f);
        d.vel.add(vec(cosf(yaw)*cosf(pitch),sinf(yaw)*cosf(pitch),sinf(pitch)).mul(-.01f*g.recoil*scale));
        const float rise=float(burst)/max(1,int(g.recoilincrease));
        d.pitchvel=min(rise*rise+g.recoilbase/10.f,g.maxrecoil/10.f);
    }

    inline void advance(playerent &d, const command &cmd, int clock, float &recoil)
    {
        const int saved=lastmillis;
        lastmillis=clock;
        d.yaw=cmd.yaw;
        d.pitch=clamp(cmd.pitch+recoil,-90.f,90.f);
        const float before=d.pitch;
        d.trycrouch=d.combat.downed || (int(cmd.buttons)&16);
        updatecrouch(&d,d.trycrouch);
        d.jumpnext=(int(cmd.buttons)&8) && !d.trycrouch;
        d.move=int(cmd.forward);
        d.k_up=d.move>0;
        d.k_down=d.move<0;
        d.strafe=-int(cmd.right);
        moveplayer(&d,4,true,STEP);
        recoil=clamp(recoil+d.pitch-before,0.f,90.f);
        if(d.pitchvel<=0) recoil=max(0.f,recoil-STEP*.008f);
        if(!recoil && d.pitchvel<0)d.pitchvel=0;
        lastmillis=saved;
    }
}
#endif
