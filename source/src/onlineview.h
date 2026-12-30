#ifndef OUTBREAK_ONLINE_VIEW_H
#define OUTBREAK_ONLINE_VIEW_H

// Browser presentation only. No local Director, loot simulation or AI runs
// during an online round. The first row always belongs to the viewer.
#include "farmhand.h"
#include "solopopulation.h"
#include "onlinemotion.h"
namespace onlineview
{
    enum { SURVIVORS=32, INFECTED=solo_population::TOTAL, PROPS=112 };
    struct survivor
    {
        float present,x,y,z,yaw,moving,hp,shot,life,team,eye,gun,first,second,slot,sequence;
    };
    struct infected { float present,x,y,z,yaw,kind,variant,clip,once,hp,generation; };
    struct impact { float id,generation,x,y,z,side,head,kill; };
    static impact hits[64];
    struct visual : farmhand_actor
    {
        solo_render::Wounds stains;
        int generation=-1, until=0;
        float side=0;
        void bind(int life)
        {
            if(generation==life) return;
            generation=life;
            stains.clear();
            until=0;
            since=lastmillis;
            previous=-1;
        }
    };
    static visual &infectedActor(int id)
    {
        static visual pool[INFECTED];
        return pool[id];
    }
    static float displayedKick=0;
    extern "C" EMSCRIPTEN_KEEPALIVE void online_look(int dx,int dy)
    {
        if(!ob_browser_map::online || !player1 || !player1->weaponsel) return;
        mousemove(dx,dy);
        EM_ASM({ Module.coop.aim($0,$1); },player1->yaw,player1->pitch-displayedKick);
    }
    struct prop { float x,y,z,type; };
    struct snapshot
    {
        survivor people[SURVIVORS];
        infected horde[INFECTED];
        prop objects[PROPS];
        float count,exit,scope;
    };
    static snapshot world;
    bool teammate(int cn)
    {
        // The engine's four display teams alias unrelated Rogues.
        return cn > 0 && cn < SURVIVORS && world.people[cn].present &&
               world.people[cn].team == world.people[0].team;
    }
    static playerent *actors[SURVIVORS];
    static int sequence=-1;
    static vector<uchar> pickups;

    void start()
    {
        gamemode=GMODE_OUTBREAKTEAMS;
        actors[0]=player1;
        player1->clientnum=0;
        player1->team=TEAM_CLA;
        player1->state=CS_ALIVE;
        player1->o=vec(512,572,player1->maxeyeheight);
        player1->yaw=player1->pitch=0;
        player1->selectweapon(GUN_KNIFE);
        loopv(ents) pickups.add(0);
        world.exit=-1;
        EM_ASM({ Module.coop.loaded(); });
    }

    // Only replay the owner's movement. The simulation clock, recoil and
    // collision proxies below all come from the same private checkpoint.
    static void predict(playerent &d, float yaw, float pitch, bool reset)
    {
        using namespace online_motion;
        static prediction pred;
        static float recoil;
        static int through;
        const int n=EM_ASM_INT({
            return Module.coop.predict($0,$1,$2,$3,$4,$5,$6,$7);
        },&pred.state,pred.steps,pred.bodies,&pred.count,&recoil,&through,MAX_REPLAY,MAX_BODIES);
        displayedKick=0;
        d.pitch=pitch;
        if(n<0 || n>MAX_REPLAY || pred.count>MAX_BODIES) { d.resetinterp(); return; }
        // Compare at identical slice boundaries. Keep presentation error out
        // of the simulation and erase it across generations and restraints.
        static vec past[MAX_REPLAY+1], offset(0,0,0);
        static int first=0, last=-1, corrected=0;
        pred.state.restore(d);
        if(reset || !through || !pred.state.speed || through<first || through>last)
        {
            offset=vec(0,0,0);
            corrected=0;
        }
        else if(through!=first)
        {
            vec error=vec(past[through-first]).sub(d.o);
            const float distance=error.magnitude();
            EM_ASM({ Module.coop.correction($0,$1); },through,distance);
            if(distance>.25f) offset=vec(0,0,0);
            else if(distance>.001f)
            {
                offset=error;
                corrected=lastmillis;
            }
        }
        first=through;
        last=through+n;
        past[0]=d.o;
        replay=&pred;
        {
            solo_collision_batch collisions;
            loopi(n)
            {
                command &cmd=pred.steps[i];
                const int burst=int(cmd.buttons)>>9;
                if(burst)
                {
                    d.yaw=cmd.yaw;
                    d.pitch=cmd.pitch+recoil;
                    kick(d,int(world.people[0].gun),burst);
                }
                advance(d,cmd,int(pred.state.clock)+(i+1)*STEP,recoil);
                past[i+1]=d.o;
            }
            d.resetinterp();
            if(lastmillis-corrected<100 && !offset.iszero())
            {
                const vec at=d.o;
                d.o.add(vec(offset).mul(1.f-(lastmillis-corrected)/100.f));
                if(collide(&d,false,0) || d.o.dist(at)>.25f) d.o=at;
            }
        }
        replay=NULL;
        d.yaw=yaw;
        d.pitch=clamp(pitch+recoil,-90.f,90.f);
        displayedKick=d.pitch-pitch;
        EM_ASM({ Module.coop.pose($0,$1,$2,$3,$4); },last,d.newpos.x,d.newpos.y,d.newpos.z,displayedKick);
    }

    void frame()
    {
        const float raw=clamp(player1->pitch-displayedKick,-90.f,90.f);
        const int updated=EM_ASM_INT({
            return Module.coop.frame($0,$1,$2,$3,$4,$5);
        },&world,sizeof(world)/sizeof(float),player1->yaw,raw,pickups.getbuf(),pickups.length());
        if(!updated) return;
        if(updated==2) loopv(ents) if(isitem(ents[i].type)) ents[i].spawned=pickups[i]!=0;
        const bool reset=sequence!=int(world.people[0].sequence);
        loopi(SURVIVORS)
        {
            const survivor &p=world.people[i];
            if(!p.present) continue;
            if(!actors[i]) actors[i]=newplayerent();
            playerent &d=*actors[i];
            d.clientnum=i;
            d.team=team_frombase(int(p.team)%OUTBREAK_TEAM_COUNT);
            d.state=CS_ALIVE;
            if(i || sequence!=int(p.sequence))
            {
                d.yaw=p.yaw;
                d.pitch=0;
                if(!i) sequence=int(p.sequence);
            }
            d.eyeheight=p.eye;
            d.crouching=p.eye<d.maxeyeheight-.1f;
            d.o=vec(p.x,p.y,p.z+p.eye);
            d.move=p.moving ? 1 : 0;
            d.strafe=0;
            d.onfloor=true;
            d.timeinair=0;
            d.attacking=false;
            d.combat.downed=p.life==1;
            if(p.hp<d.health) d.lastpain=lastmillis;
            d.health=int(p.hp);
            sololoot::kit &k=sololoot::kits[i];
            k.slots[0].type=int(p.first);
            k.slots[1].type=int(p.second);
            k.active=int(p.slot);
            if(!d.weaponsel || d.weaponsel->type!=int(p.gun))
            {
                if(d.weaponsel) d.weaponsel->ondeselecting();
                d.selectweapon(int(p.gun));
            }
            if(!i && int(p.gun)==GUN_SNIPER)
                static_cast<sniperrifle *>(d.weaponsel)->setscope(world.scope!=0);
            if(!i)
            {
                if(p.life<2) predict(d,d.yaw,reset?0:raw,reset);
                else { d.pitch=raw; displayedKick=0; d.resetinterp(); }
            }
            if(p.shot)
            {
                d.lastaction=lastmillis;
                d.lastattackweapon=d.weaponsel;
            }
        }
        const int count=EM_ASM_INT({ return Module.coop.effects($0,$1); },hits,64);
        loopi(count)
        {
            const impact &h=hits[i];
            int id=int(h.id);
            if(id<0 || id>=INFECTED) continue;
            const infected &p=world.horde[id];
            if(!p.present || h.generation!=p.generation) continue;
            visual &w=infectedActor(id);
            w.bind(int(p.generation));
            const vec point(p.x+h.x,p.y+h.y,p.z+h.z);
            particle_splash(PART_BLOOD,h.kill && h.head ? 18 : 5,380,point);
            if(player1->o.dist(point)<20 || player1->scoping) w.stains.hit(point);
            w.until=lastmillis+180;
            w.side=h.side;
        }
    }

    void render()
    {
        for(int i=1;i<SURVIVORS;++i) if(world.people[i].present) renderclientp(actors[i]);
        static const char *models[]={NULL,"outbreak/stalker","outbreak/screamer","outbreak/brute","outbreak/apex","outbreak/crawler"};
        loopi(INFECTED)
        {
            const infected &p=world.horde[i];
            if(!p.present) continue;
            visual &w=infectedActor(i);
            w.bind(int(p.generation));
            w.animate(int(p.clip));
            int kind=clamp(int(p.kind),0,5);
            int variant=clamp(int(p.variant),0,constarraysize(outbreak_layout::walker_models)-1);
            vec foot(p.x,p.y,p.z);
            solo_render::View &view = solo_render::view;
            const auto quality = view.infectedQuality(foot,camera1->o.dist(foot),kind!=0 && kind!=5,kind==5,
                                                      kind==4 || p.once || player1->scoping || lastmillis<w.until,w.clip);
            const int level = quality.level;
            string path;
            solo_render::infectedModel(path,kind ? models[kind] : outbreak_layout::walker_models[variant],level);
            int flags=ANIM_DYNALLOC | (p.once ? 0 : ANIM_LOOP) | (level ? ANIM_NOINTERP : 0);
            const int before = view.models;
            if(view.squads) flags |= ANIM_INFECTED;
            w.wounds=!level && (w.stains.pending || w.stains.tint.length()) ? &w.stains : NULL;
            float flinch=p.hp && lastmillis<w.until ? sinf((w.until-lastmillis)*PI/180.f)*(kind?3.f:6.f) : 0;
            rendermodel(path,w.clip|flags,0,0,foot,flinch*w.side,p.yaw,-flinch,0,quality.poseBase(lastmillis,w.since,i),&w);
            if(view.active && view.models>before) view.infected[level]++;
        }
        loopi(int(world.count))
        {
            const prop &p=world.objects[i];
            vec point(p.x,p.y,p.z);
            switch(int(p.type))
            {
                case -1: rendermodel("weapons/grenade/world",ANIM_MAPMODEL,0,0,point,0,0,0); break;
                case -2: case -5: case -6: break; // Floor effects rendered separately.
                case -3: rendermodel("mapmodels/toca/radarconsole",ANIM_MAPMODEL,0,0,point.add(vec(3.3f,0,0)),0,180,0,0,0,NULL,NULL,.55f); break;
                case -4:
                    rendermodel("mapmodels/cleaner/elecbox/elecbox1",ANIM_MAPMODEL,0,0,point.add(vec(3.5f,0,0)),0,180,0);
                    rendermodel("mapmodels/cleaner/alarm_bell",ANIM_MAPMODEL,0,0,point.add(vec(-1.12f,0,3.4f)),0,180,0);
                    break;
                default: rendermodel(sololoot::groundmodel(int(p.type)),ANIM_MAPMODEL,0,0,point,0,30,0);
            }
        }
    }

    void zones(void (*ring)(const vec &,float,float))
    {
        loopi(int(world.count))
        {
            const prop &p=world.objects[i];
            vec point(p.x,p.y,p.z+.08f);
            switch(int(p.type))
            {
                case -2: glColor4f(.58f,.94f,.08f,.48f); ring(point,0,4); break;
                case -3: glColor4f(.36f,.86f,.97f,.82f); ring(point,4,4.5f); break;
                case -4: glColor4f(1,.48f,.27f,.85f); ring(point,4,4.5f); break;
                case -5: glColor4f(1,.21f,.05f,.85f); ring(point,8.6f,9); break;
                case -6: glColor4f(.85f,1,.22f,.85f); ring(point,3.8f,4); break;
            }
        }
    }

    void waypoint()
    {
        for(int i=1;i<SURVIVORS;i++)
        {
            const survivor &p=world.people[i];
            if(!teammate(i)) continue;
            vec4 clip;
            mvpmatrix.transform(vec(p.x,p.y,p.z+p.eye+1.5f),clip);
            EM_ASM({ Module.coop.pin($0,$1,$2,$3); },i,clip.x,clip.y,clip.w);
        }
        int id=int(world.exit);
        if(id<0 || id>=3)
        {
            EM_ASM({ Module.onExitMarker(null); });
            return;
        }
        vec4 clip;
        vec point(outbreak_layout::checkpoint_exits[id].x,outbreak_layout::checkpoint_exits[id].y,6);
        mvpmatrix.transform(point,clip);
        const float x=clip.w>.01f ? clip.x/clip.w : (clip.x<0 ? -2.f : 2.f);
        const float y=clip.w>.01f ? clip.y/clip.w : 0.f;
        EM_ASM({ Module.onExitMarker($0,$1,$2); },x,y,int(sqrtf(point.sub(player1->o).sqrxy())));
    }
}
#endif
