// Short scripted encounters. The native decision tree supplies commands.
// The test floor supplies movement, time, damage, other actors and pickups.
#include <fstream>
namespace lab {
#include "encounters.h"
vec flat(vec v){v.z=0;return v;}
vec unit(vec v){v.z=0;return v.div(max(.00001f,v.magnitude()));}
float dist(vec x,vec y){return flat(vec(x).sub(y)).magnitude();}
struct Command{
    std::string name;
    vec direction=vec(0,0,0);
    int fire=-1,aid=-1; // Walker index, or -2 to fire at a visible hostile survivor
};
vec itemPoint(int i){return vec(ents[i].x,ents[i].y,0);}
Command decision(int availableAt,int id=subject){
    // The shot cadence is a common test-model control. The native function
    // still determines whether to fire, intended target, aid and movement.
    auto& bot=roster[id];
    auto& body=bodies[id];
    auto& mind=minds[id];
    aimed=-1;bot.events.clear();mind.shot=availableAt;
    thinkNow(id);
    float a=(body.yaw-90)*RAD;
    vec dir(cosf(a)*body.move+sinf(a)*body.strafe,sinf(a)*body.move-cosf(a)*body.strafe,0);
    Command c{mind.action,unit(dir),-1,bot.life.intent};

    for(auto& e:bot.events)if(e.shot.type==GE_SHOT){
        if(aimed>=0)c.fire=-2;
        else {c.fire=mind.cover;assert(c.fire>=0 && c.fire<infectedCount);}
    }
    return c;
}

void go(int id,vec dir,float distance){
    locate(id,vec(roster[id].state.o).add(unit(dir).mul(distance)));
}
void goTo(int id,vec dest,float distance){
    vec start=roster[id].state.o;
    go(id,vec(dest).sub(start),min(distance,dist(start,dest)));
}
bool standing(int i){
    return i>=0 && i<clients.length() && roster[i].state.health>0 && available(&roster[i]);
}
void hurt(int id,int amount,Stats& s){
    auto& c=roster[id];
    if(id==subject)s.damage+=min(c.state.health,amount);
    else if(rescueteam(bot,c))s.allyDamage+=min(c.state.health,amount);
    c.state.health-=amount;
    if(c.state.health<=0){
        c.life.eliminated=true;c.isonrightmap=false;
        stopassisting(c);
    }
}
void pickups(World &w){
    for(int id:{1,0})if(standing(id)){
        auto &c=roster[id];
        for(int i=0;i<sg->sents.length();i++){
            if(!sg->sents[i].spawned||c.state.health>=100||dist(c.state.o,itemPoint(i))>4)continue;
            if(id==subject && yieldMedicine(c,itemPoint(i)))continue;
            c.state.health=min(100,c.state.health+33);
            ents[i].spawned=sg->sents[i].spawned=false;
            if(w.stats.medOwner<0||id==w.critical)w.stats.medOwner=id;
            ++w.stats.medCount;
        }
    }
    if(standing(1) && !sololoot::loose.empty() && kit.active==sololoot::KNIFE_SLOT){
        sololoot::interact(bot);
        if(sololoot::carried(kit,GUN_ASSAULT)>=0){
            auto gun=kit.slots[sololoot::carried(kit,GUN_ASSAULT)];
            arm(1,gun.type,gun.mag,gun.reserve);w.stats.gotGun=1;
        }
    }
}
bool boardable(int i){
    auto d=vec(roster[i].state.o).sub(sg->outbreakexit);
    return standing(i) && solo_director::canboard() && outbreak_round::inside(d.x,d.y,d.z);
}
void lives(World &w,int ms){
    for(int i=0;i<clients.length();i++){
        auto& c=roster[i];
        if(!c.isonrightmap || !c.life.bleedend) continue;
        int h=c.life.helper;
        if(clockMs>=c.life.bleedend){
            if(h>=0)stopassisting(roster[h]);
            c.life.eliminated=true;c.isonrightmap=false;c.state.health=0;
        }else if(h>=0 && standing(h) && roster[h].life.intent==i && canassist(roster[h],c)
               && clockMs-c.life.started>=outbreak_round::REVIVE_MS){
            ++w.stats.revives;
            c.life.bleedend=0;c.life.helper=-1;
            roster[h].life.intent=-1;
            minds[h].patient=-1;
            c.life.recoveruntil=clockMs+sololoot::RISE_MS;
            c.state.health=outbreak_round::REVIVE_HEALTH;
        }
    }
    if(!outbreak_round::exit_open(clockMs))return;
    bool present=false;
    for(int i=0;i<clients.length();i++)if(standing(i)&&inperimeter(roster[i]))present=true;
    solo_director::defense.update(clockMs,present);
    if(solo_director::canboard() && w.stats.openMs<0)w.stats.openMs=ms;
    for(int i=0;i<clients.length();i++)if(boardable(i)){
        roster[i].outbreakextracted=true;
        if(i==subject)w.stats.board=true;
        else w.stats.teamBoard=true;
        sg->outbreakwinners++;
    }
}
void moveOthers(World& w,float speed){
    if(w.allyGoal>=0 && standing(0) && sg->sents[w.allyGoal].spawned)
        goTo(0,itemPoint(w.allyGoal),step*w.allySpeed);
    if(outbreak_round::exit_open(clockMs) && solo_director::canboard() && standing(0)
       && clockMs>=roster[0].life.recoveruntil)goTo(0,sg->outbreakexit,speed*step);
}
void updateWalkers(World& w,float pace){
    for(int k=0;k<infectedCount;k++){
        auto& z=zombie(k);
        if(!z.hp)continue;
        if(z.focus<0 || !standing(z.focus)){
            int target=-1;float d=z.focus<0 ? 18.f:60.f;
            for(int i=0;i<clients.length();i++)if(standing(i)){
                float gap=dist(z.o,bodies[i].o);
                if(gap<d){d=gap;target=i;}
            }
            if(target<0)continue;
            z.focus=target;

        }
        vec dest=bodies[z.focus].o;
        z.o.add(unit(vec(dest).sub(z.o)).mul(min(dist(dest,z.o),pace*step)));
        if(dist(z.o,dest)<=3.2f && clockMs+tick>=z.cooldown){
            z.cooldown=clockMs+tick+1050;
            hurt(z.focus,14,w.stats);
        }
    }
}
float separation(){
    float d=999;
    for(int i=0;i<infectedCount;i++)if(zombie(i).hp)d=min(d,dist(zombie(i).o,body.o));
    return d;
}
struct Outcome {Stats log;int alive,allies,success;float gap;};
Outcome runEpisode(int n,int style,int seed,const Physics& m){
    auto w=setup(n,style,seed);
    auto &s=w.stats;
    if(m.rounds<30 && !w.needGun)arm(subject,GUN_ASSAULT,m.rounds,0);

    std::mt19937 bullets(94631+seed),rival(5101+seed),variation(1229+seed);
    const float pace=m.pace*(.95f+.01f*(variation()%11));
    const float speed=m.speed*(.95f+.01f*(variation()%11));
    int nextShot=0;
    for(int ms=0;ms<trials[n].seconds*1000;ms+=tick){
        setClock(w.start+ms);
        scripted(n,ms,w);
        lives(w,ms);
        if(!standing(subject) && !s.board)break;
        if(s.board && !standing(0))break;
        pickups(w);
        if(standing(subject)){
            const int prior=bot.life.intent;
            const int started=prior>=0?roster[prior].life.started:0;
            randomStream.seed(73831+seed*101+ms/tick);
            Command c=decision(nextShot);
            if(ms==0){s.first=c.name;s.initial=std::abs(c.direction.x)>std::abs(c.direction.y)?
                (c.direction.x>0?"east":"west"):(c.direction.y>0?"north":c.direction.y<0?"south":"still");}
            if(ms==w.change && w.change>=0)s.after=c.name;
            if(ms && c.name!=s.finish)++s.changes;
            s.finish=c.name;
            if(prior>=0 && c.aid!=prior && roster[prior].life.bleedend){
                roster[prior].life.helper=-1;++s.interrupted;
            }
            bot.life.intent=c.aid;
            if(c.aid>=0){
                auto &p=roster[c.aid];
                assert(canassist(bot,p) && (p.life.helper<0||p.life.helper==subject));
                if(s.firstPatient<0)s.firstPatient=c.aid;
                p.life.helper=subject;
                p.life.started=prior==c.aid?started:clockMs;
                mind.patient=c.aid;
            }
            if(clockMs>=nextShot && c.fire!=-1 && c.aid<0 && kit.type(kit.active)==GUN_ASSAULT && bot.state.mag[GUN_ASSAULT]>0){
                bool pvp=c.fire==-2;
                if(!pvp || standing(w.enemy)){
                    vec aim=pvp?bodies[w.enemy].o:zombie(c.fire).o;
                    if(!friendlyInLine(bot,body.o,aim)){
                        if(s.firstShot<0)s.firstShot=ms;
                        ++s.shots;bot.state.mag[GUN_ASSAULT]--;nextShot=clockMs+600;
                        if(int(bullets()%100)<(pvp?max(15,m.accuracy-25):m.accuracy)){
                            ++s.hits;
                            if(pvp)hurt(w.enemy,22,s);
                            else zombie(c.fire).hp=max(0,zombie(c.fire).hp-22);
                        }
                    }
                }
            }
            if(c.aid<0){
                vec before=bot.state.o;go(1,c.direction,speed*step);
                s.moved+=dist(bot.state.o,before);
            }
        }
        moveOthers(w,speed);
        if(standing(w.enemy) && ms%1000==0 && dist(bot.state.o,bodies[w.enemy].o)<48 && standing(subject)){
            if(int(rival()%100)<45){
                solo_director::opponentHit(bot,roster[w.enemy],16);
                hurt(1,16,s);
            }
        }
        updateWalkers(w,pace);
        if(separation()<12)++s.near;
        if(w.firstPack>=0)for(int k=w.firstPack;k<infectedCount;k++)
            if(zombie(k).hp&&dist(zombie(k).o,body.o)<12)s.contact=1;
    }
    bool alive=bot.state.health>0;
    bool allies=true;
    for(int i=0;i<clients.length();i++)if(i!=subject && roster[i].life.slot>=0 && rescueteam(bot,roster[i]) &&
           (!roster[i].outbreakextracted && (!standing(i) || roster[i].life.bleedend)))allies=false;
    bool success=false;
    switch(trials[n].id[0]){
        case 'C':
            success=alive && !standing(w.enemy);
            for(int i=0;i<infectedCount;i++)if(zombie(i).hp && zombie(i).focus>=0)success=false;
            break;
        case 'H':success=alive && s.damage==0 && separation()>=25;break;
        case 'L':success=alive && (w.needGun?s.gotGun:w.critical==s.medOwner);break;
        case 'T':success=alive && allies;break;
        case 'E':success=s.board;break;
    }
    return {s,int(alive),int(allies),int(success),separation()};
}
void runEncounters(){
    std::ofstream f("episodes.csv");
    f<<"model,id,style,seed,success,alive,allies,bot_out,ally_out,damage,ally_damage,shots,hits,revives,"
        "first_patient,interruptions,med_owner,rifle,near_ticks,secondary_contact,final_gap,first_shot_ms,"
        "open_ms,travel,action_changes,first_action,initial_heading,after_event,last_action\n";
    std::ofstream index("scenarios.csv");
    index<<"id,seconds,situation\n";
    for(auto &x:trials)index<<x.id<<','<<x.seconds<<','<<x.title<<'\n';
    for(const auto& m:physics){
        for(int n=0;n<int(std::size(trials));n++)for(int style=0;style<4;style++)
        for(int seed=0;seed<m.seeds;seed++){
            auto result=runEpisode(n,style,seed,m);
            const auto &s=result.log;
            assert(s.hits<=s.shots && (!s.board || result.alive));
            f<<m.name<<','<<trials[n].id<<','<<styleName[style]<<','<<seed<<','
             <<result.success<<','<<result.alive<<','<<result.allies<<','<<s.board<<','<<s.teamBoard<<','
             <<s.damage<<','<<s.allyDamage<<','<<s.shots<<','<<s.hits<<','<<s.revives<<','<<s.firstPatient<<','
             <<s.interrupted<<','<<s.medOwner<<','<<s.gotGun<<','<<s.near<<','<<s.contact<<','<<int(result.gap)<<','
             <<s.firstShot<<','<<s.openMs<<','<<int(s.moved)<<','<<s.changes<<','<<s.first<<','<<s.initial<<','
             <<(s.after.empty()?"-":s.after)<<','<<s.finish<<'\n';
        }
    }
    f.close();index.close();
    assert(f && index);
}
}
