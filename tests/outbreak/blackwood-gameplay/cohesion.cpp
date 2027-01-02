// Four-survivor formation probe. Reuse the pressure study's Walker pursuit,
// attack model and flat floor, with collision checks at the doorway.
#define BLACKWOOD_SCENARIO
#include "../blackwood-decisions/cases.cpp"

namespace cohesion {
using namespace lab;
enum Scenario { QUIET, SMALL, HORDE, OBSTACLE, SPLIT, LOST, CLEAR, HUMAN, DOOR, RETURN };
constexpr const char *names[]={"quiet","small","horde","obstacle","split","lost","clear","human","door","return"};
constexpr int duration=24000;
struct Member {
    vec last=vec(0,0,0);
    int apart=-1, leader=-1;
    bool retreat=false;
    std::mt19937 bullets;
};
struct Measures {
    int samples=0, far=0, logged=0, loggedFar=0, bouts=0, recovered=0, recoveryMs=0;
    int blockedSteps=0, reversals=0, regroup=0, failedRoutes=0, waiting=0, retreat=0, shots=0;
    int visibleRegroup=0, escaping=0, fighting=0, offGrid=0;
    float sum=0, peak=0;
};
void trial(Scenario scene,int style,int seed){
    const bool human=scene==HUMAN || scene==DOOR;
    const bool wall=scene==DOOR || scene==OBSTACLE;
    reset(wall?T07:T01,style,seed);
    // Rebuild the graph only on a change of geometry. Invalidate all cached
    // paths that may refer to the previous scene's node numbering.
    static int previous=-1;
    if(previous!=int(wall)){grid<71>();previous=wall;}
    for(auto &path:paths)path=route();
    nextpath=0;
    const int leader=human?0:1;
    const int ids[]={leader,5,9,13};
    if(human)bot.isonrightmap=false;
    const int start=clockMs;
    const float x=human?-50:scene==OBSTACLE?25:0;
    const float y=human?12:0;
    add(leader,x,y);
    add(5,x-6,y+6);add(9,x-6,y-6);add(13,x+5,y);
    if(scene==RETURN){
        locate(13,at(-146,78));
        roster[13].state.spawn=start;
    }
    if(scene==SPLIT)locate(13,at(54,0));
    if(scene==OBSTACLE){
        locate(5,at(-12,3));locate(9,at(-15,12));locate(13,at(-18,6));
    }
    if(scene==SMALL)pack(2,20,0,13);
    if(scene==HORDE || scene==CLEAR || scene==SPLIT)pack(14,18,0,13);
    if(scene==OBSTACLE)pack(14,-32,0,13);
    for(int k=0;k<infectedCount;k++){
        auto &z=zombie(k);
        z.target=z.aim=bodypoint(roster[z.focus]);z.forget=start+7000;
        assert(!blocked(z.o));
    }
    study::Moving m;
    m.w.start=start;
    Member members[SLOTS];
    Measures s;
    int slot=0;
    for(int id:ids){
        patrol[id]=route();
        members[id].bullets.seed(2417u+seed+id*1000);
        roster[id].life.slot=slot++;
        arm(id,GUN_ASSAULT,30,0);
        roster[id].state.mag[GUN_KNIFE]=1;
        assert(!blocked(bodies[id].o));
    }
    for(int ms=0;ms<duration;ms+=tick){
        setClock(start+ms);
        if(scene==LOST && ms==6000){bot.life.eliminated=true;bot.isonrightmap=false;}
        if(scene==CLEAR && ms==6000)for(int k=0;k<infectedCount;k++)zombie(k).hp=0;
        Command cmd[SLOTS];
        int damage[14]={};
        for(int id:ids)if(id && standing(id)){
            auto &b=minds[id];
            auto &c=roster[id];
            auto &a=members[id];
            int prior=b.formationAt;
            randomStream.seed(100000u*seed+ms/tick+id*1000);
            cmd[id]=decision(b.shot,id);
            int k=cmd[id].fire;
            if(k>=0){
                const bool melee=c.state.gunselect==GUN_KNIFE;
                if(!melee){++s.shots;--c.state.mag[GUN_ASSAULT];}
                if(!friendlyInLine(c,bodies[id].o,zombie(k).o)){
                    if(melee)damage[k]+=50;
                    else if(a.bullets()%100<65)damage[k]+=22;
                }
            }
            const auto *lead=squadleader(c);
            if(!lead){s.waiting+=cmd[id].name=="wait for squad";continue;}
            const int who=lead->clientnum;
            const float gap=dist(c.state.o,lead->state.o);
            s.samples++;s.sum+=gap;s.peak=max(s.peak,gap);
            if(prior!=b.formationAt){s.logged++;s.loggedFar+=int(gap)>42;}
            // Never credit a new leader's proximity as a recovered split.
            if(who!=a.leader){a.leader=who;a.apart=-1;a.retreat=false;}
            const bool fleeing=b.fallback>=0 || minds[who].fallback>=0;
            s.retreat+=fleeing;
            if(gap>42){
                s.far++;
                s.offGrid+=horde_routes::node(bodypoint(c))<0;
                s.escaping+=b.fallback>=0 || clockMs<b.retreatUntil;
                s.fighting+=cmd[id].name=="engage" || cmd[id].name=="cover teammate" ||
                            cmd[id].name=="clear firing lane";
                if(a.apart<0){a.apart=ms;s.bouts++;}
                a.retreat|=fleeing;
                if(cmd[id].name=="regroup" && b.fallback<0){
                    s.regroup++;
                    s.visibleRegroup+=visible(bodies[id].o,nodes[b.goal]);
                    s.failedRoutes+=b.next<0;
                    s.reversals+=a.last.dot(cmd[id].direction)<-.7f;
                }
            }
            if(gap<28 && a.apart>=0){
                s.recovered++;s.recoveryMs+=ms-a.apart;a.apart=-1;a.retreat=false;
            }
        }
        for(int k=0;k<infectedCount;k++)if(damage[k]){
            auto &z=zombie(k);z.hp=max(0,z.hp-damage[k]);alertwalkers(z,clockMs);
        }
        if(human){
            // A run through the doorway, brief pause, left turn and hold.
            vec goal=at(90,ms<11000?12:80), old=roster[0].state.o;
            goTo(0,goal,16*step);
            bodies[0].vel=unit(vec(roster[0].state.o).sub(old));
            assert(!blocked(roster[0].state.o));
        }
        for(int id:ids)if(id && standing(id)){
            vec dir=cmd[id].direction;
            members[id].last=dir;
            vec next=vec(roster[id].state.o).add(vec(dir).mul(16*step));
            if(blocked(next)){++s.blockedSteps;dir=vec(0,0,0);}
            bodies[id].vel=dir;
            go(id,dir,16*step);
        }
        vec old[14];
        for(int k=0;k<infectedCount;k++)old[k]=zombie(k).o;
        walker_grid::dirty=true;
        study::advancePack(m);
        for(int k=0;k<infectedCount;k++)if(blocked(zombie(k).o))zombie(k).o=old[k];
    }
    int alive=0,abandoned=0;
    for(int id:ids){alive+=standing(id);abandoned+=members[id].retreat;}
    assert(s.samples && s.recovered<=s.bouts && s.loggedFar<=s.logged);
    std::cout<<names[scene]<<','<<styleName[style]<<','<<seed<<','<<s.samples<<','<<s.sum/s.samples<<','
             <<s.peak<<','<<s.far<<','<<s.logged<<','<<s.loggedFar<<','<<s.bouts<<','<<s.recovered<<','
             <<s.recoveryMs<<','<<alive<<','<<abandoned<<','<<s.regroup<<','<<s.failedRoutes<<','
             <<s.blockedSteps<<','<<s.reversals<<','<<s.waiting<<','<<s.retreat<<','<<s.shots<<','
             <<m.w.stats.damage+m.w.stats.allyDamage<<','<<s.visibleRegroup<<','<<s.escaping<<','
             <<s.fighting<<','<<s.offGrid<<'\n';
}
}
int main(int argc,char **argv){
    using namespace cohesion;
    int first=argc>1?std::stoi(argv[1]):0,count=argc>2?std::stoi(argv[2]):8;
    if(first<0 || count<=0 || argc>4)return 2;
    std::cout<<"scenario,style,seed,samples,avg_gap,max_gap,far,formation,formation_far,splits,recovered,"
               "recovery_ms,survivors,abandoned,regroup_ticks,no_route,blocked_steps,reversals,wait_ticks,"
               "retreat_samples,shots,damage,visible_regroup,far_escape,far_fight,far_off_grid\n";
    bool found=false;
    for(int n=0;n<int(std::size(names));n++)if(argc<4 || !strcmp(argv[3],names[n])){
        found=true;
        for(int style=0;style<4;style++)for(int i=0;i<count;i++)trial(Scenario(n),style,first+i);
    }
    return found?0:2;
}
