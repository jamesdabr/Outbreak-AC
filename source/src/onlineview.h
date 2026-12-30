#ifndef OUTBREAK_ONLINE_VIEW_H
#define OUTBREAK_ONLINE_VIEW_H

// Browser presentation only. No local Director, loot simulation or AI runs
// during an online round. The first row always belongs to the viewer.
#include "farmhand.h"
#include "solopopulation.h"
namespace onlineview
{
    enum { SURVIVORS=32, INFECTED=solo_population::TOTAL, PROPS=112 };
    struct survivor
    {
        float present,x,y,z,yaw,moving,hp,shot,life,team,eye,gun,first,second,slot,sequence;
    };
    struct infected { float present,x,y,z,yaw,kind,variant,clip,once,hp; };
    struct prop { float x,y,z,type; };
    struct snapshot
    {
        survivor people[SURVIVORS];
        infected horde[INFECTED];
        prop objects[PROPS];
        float count,exit,scope;
    };
    static snapshot world;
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

    void frame()
    {
        const bool updated=EM_ASM_INT({
            return Module.coop.frame($0,$1,$2,$3,$4,$5);
        },&world,sizeof(world)/sizeof(float),player1->yaw,player1->pitch,pickups.getbuf(),pickups.length());
        if(!updated) return;
        loopv(ents) if(isitem(ents[i].type)) ents[i].spawned=pickups[i]!=0;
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
            if(p.shot)
            {
                d.lastaction=lastmillis;
                d.lastattackweapon=d.weaponsel;
            }
        }
    }

    void render()
    {
        for(int i=1;i<SURVIVORS;++i) if(world.people[i].present) renderclientp(actors[i]);
        static farmhand_actor actorsInfected[INFECTED];
        static const char *models[]={NULL,"outbreak/stalker","outbreak/screamer","outbreak/brute","outbreak/apex","outbreak/crawler"};
        loopi(INFECTED)
        {
            const infected &p=world.horde[i];
            if(!p.present) continue;
            farmhand_actor &w=actorsInfected[i];
            w.animate(int(p.clip));
            int kind=clamp(int(p.kind),0,5);
            int variant=clamp(int(p.variant),0,constarraysize(outbreak_layout::walker_models)-1);
            vec foot(p.x,p.y,p.z);
            solo_render::View &view = solo_render::view;
            const auto quality = view.infectedQuality(foot,camera1->o.dist(foot),kind!=0 && kind!=5,kind==5,
                                                      kind==4 || p.once || player1->scoping,w.clip);
            const int level = quality.level;
            string path;
            solo_render::infectedModel(path,kind ? models[kind] : outbreak_layout::walker_models[variant],level);
            int flags=ANIM_DYNALLOC | (p.once ? 0 : ANIM_LOOP) | (level ? ANIM_NOINTERP : 0);
            const int before = view.models;
            if(view.squads) flags |= ANIM_INFECTED;
            rendermodel(path,w.clip|flags,0,0,foot,0,p.yaw,0,0,quality.poseBase(lastmillis,w.since,i),&w);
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
            if(!p.present || p.team!=world.people[0].team) continue;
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
