// Local observations and event sinks. .inc files are verbatim engine source ranges from run.py.
#include <algorithm>
#include <array>
#include <cassert>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <iostream>
#include <random>
#include <string>
#include <vector>
using std::min; using std::max; using std::clamp; using std::swap;
using uchar = unsigned char;
constexpr float RAD=3.14159265359f/180;
constexpr int MAXCLIENTS=64, ENT_PLAYER=0, ENT_CAMERA=2, CS_ALIVE=0, ST_EMPTY=0;
enum {ANIM_CROUCH_WALK, ANIM_RUN, ANIM_JUMP, ANIM_PAIN, ANIM_IDLE, ANIM_LAND};
// Synthetic decision scenarios have a single flat terrain floor.
constexpr int SPACE=0;
struct sqr { int type=SPACE, floor=0, ceil=127; };
static const sqr *S(int,int) { static const sqr ground; return &ground; }
static bool OUTBORD(int x,int y) { return x<0 || y<0 || x>=1024 || y>=1024; }
constexpr bool m_fourteam=true;
#define loopi(n) for(int i=0;i<(n);++i)
#define loopj(n) for(int j=0;j<(n);++j)
#define loopv(v) loopi((v).length())
#define loopvj(v) loopj((v).length())
template<class T> struct vector: std::vector<T> {
    int length()const {return this->size();}
    bool inrange(int i)const {return i>=0 && i<length();}
    int find(T t)const {loopv(*this) if((*this)[i]==t)return i;return -1;}
    void remove(int i){this->erase(this->begin()+i);}
    void add(T t){this->push_back(t);}
    void pad(int n){this->resize(n);}
};
static std::mt19937 randomStream;
static int rnd(int n){return randomStream()%n;}
static int pactRequest=-1, offerSeen=-1;
static void publish(int offer,int){offerSeen=offer;}
template<typename... T> void publish(T...){}
#define EM_ASM(body,...) publish(__VA_ARGS__)
#define EM_ASM_INT(...) pactRequest
#include "vec.inc"
#include "ids.inc"
#include "outbreakteams.h"
#include "solosafety.h"
#include "solorelations.h"
#include "solocombat.h"
#include "solosupply.h"
#include "solowalker.h"
#include "solopopulation.h"
#include "soloextraction.h"
static const char* behindpath(const char *s){return s;}
#include "outbreaklayout.h"
namespace ob_browser_map { bool checkpoint=true,walkthrough=false,rogues=false; int walksite=0; }
struct physent {
    vec o,vel;
    int type=ENT_PLAYER,state=CS_ALIVE;
    bool cancollide=true, onfloor=true, crouching=false, onladder=false, inwater=false;
    float radius=1.1f,eyeheight=4.5f,aboveeye=.7f;
};
struct playerent:physent {
    int clientnum=-1;
    struct weapon { int type; void ondeselecting(){} };
    weapon *weaponsel=nullptr,*nextweaponsel=nullptr;
    bool scoping=false;
    int weaponchanging=0,mag[NUMGUNS]={},ammo[NUMGUNS]={};
    float yaw=90,pitch=0;
    int move=0,strafe=0,gunselect=GUN_ASSAULT;
    bool jumpnext=false;
    void selectweapon(int gun){gunselect=gun;}
};
struct playerstate {
    int health=100,armour=50,primary=GUN_ASSAULT,gunselect=GUN_ASSAULT;
    int mag[NUMGUNS]={},ammo[NUMGUNS]={};
    bool canpickup(int type) const {
        if(type==I_HEALTH)return health<100;
        if(type==I_ARMOUR||type==I_HELMET)return armour<100;
        return false;
    }
};
struct clientstate:playerstate {
    vec o;
    int state=CS_ALIVE,spawn=1,lastshot=0,lifesequence=1;
};
enum {GE_SHOT=1,GE_HIT,GE_RELOAD};
struct shotevent {int type,gun,id,millis;float from[3],to[3];};
struct hitevent {int type,target,lifesequence,info;float dir[3];};
struct reloadevent {int type,gun,millis;};
struct event {shotevent shot{};hitevent hit{};reloadevent reload{};};
struct client {
    #include "life.inc"
    clientstate state;
    int clientnum=0,team=0,type=1,outbreakpositionmillis=-1;
    bool outbreakextracted=false,isauthed=true,isonrightmap=false;
    vector<event> events;
    event &addevent(){return events.emplace_back();}
};
struct entity {int type=0,attr2=0,spawntime=0;float x=0,y=0,z=0;bool spawned=true;};
using server_entity=entity;
struct game {
    int gamemillis=0,outbreaknextupdate=0,outbreakwinners=0,areas[4]={0,1,2,3};
    vec outbreakexit=vec(512,456,0);
    bool outbreakexitset=true;
    vector<server_entity> sents;
} world, *sg=&world;
client roster[MAXCLIENTS];
playerent bodies[MAXCLIENTS],*player1=bodies;
vector<playerent*> players;
vector<client*> clients;
vector<entity> ents;
playerent* getclient(int i){return &bodies[i];}
static int aimed=-1;
void solo_event(const char* kind,int,int target,int,int){if(!strcmp(kind,"cpuAim"))aimed=target;}
static int lastmillis=0;
// Only these two weapons ask for a fixed post-shot delay in solo::fire.
// The loadout probe takes one decision, so it never advances the cooldown.
static int attackdelay(int gun){
    if(gun==GUN_SHOTGUN)return 880;
    if(gun==GUN_SNIPER)return 1500;
    std::abort();
}
static int reloadtime(int){std::abort();}
static int magsize(int){std::abort();}
static bool corridor=false, corner=false, shelter=false;
static vec origin;
static bool blocked(vec p) {
    p.sub(origin);
    if(corridor)return (p.x>19 || fabsf(p.y)>19) && !(p.x<0 && fabsf(p.y)<4);
    if(corner)return p.x < -1 || p.y < -1;
    // Two sections of facade with an opening by the leader in T07.
    return shelter && p.x>8 && p.x<14 && (p.y<10 || p.y>16);
}
bool collide(physent *p,bool){return blocked(p->o);}
void intersectgeometry(const vec& from,vec& end){
    if(!corridor && !corner && !shelter)return;
    const vec ray=vec(end).sub(from);
    int steps=int(ceil(ray.magnitude()*2));
    for(int j=1;j<=steps;++j){
        vec p=vec(from).add(vec(ray).mul(float(j)/steps));
        if(blocked(p)){end=p;return;}
    }
}
#include "weapons.inc"
#include "sololoot.h"
#include "server.inc"
#include "solorunstate.h"
namespace solo_run {static void picked(int,int){std::abort();}}
namespace sololoot {
    int spawntime(int){std::abort();}
    void leave(client&,firearm){std::abort();}
    void scavenge(client&){}
    void grenadeinput(bool){std::abort();}
    #include "handling.inc"
    void clipShot(const vec& from,vec& end){intersectgeometry(from,end);}

}
#include "contacts.inc"
namespace solo_run {
    #include "missions.inc"
}
namespace solo {void underfire(int,int);}
namespace solo_director {
    #include "director.inc"
}
namespace solo_render { struct Wounds {}; }
struct farmhand_actor:playerent {
    vec target;
    int clip=ANIM_IDLE,waypoint=-1;
    void animate(int next){clip=next;}
};
namespace solo {
    #include "brain.inc"
    static void hearfire(const vec&,int){}
    #include "movement.inc"
    #include "actors.inc"
    #include "control.inc"
    namespace horde_routes {
        #include "grid.inc"
    }
    #include "soloclimb.h"
    #include "pursuit.inc"
    #include "tree.inc"
}
