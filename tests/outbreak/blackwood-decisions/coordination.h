// Two native squad decisions per tick. All experimental edits to commands live
// here, outside the game. No policy receives the case, seed or future events.
namespace lab::pairs {
struct Point {float x,y;};
struct Attacker {float x=0,y=0;bool chasesPartner=false;};
struct Scene {
    const char *id, *description;
    int hp;
    Attacker first,second;
    Point front={10,6}, partner={0,0};
    int bleed=0;
    bool assisting=false,fast=false,vary=false;
};
const Scene scenes[]={
    {"P1","One Walker chasing a wounded bot",28,{26,6},{}},
    {"P2","Two Walkers in the original wounded teammate setup",28,{26,6},{20,14}},
    {"P3","Same pair approaching from the west",28,{-26,6},{-20,14},{-10,6}},
    {"P4","Two Walkers approaching from opposite sides",28,{23,6},{-2,10}},
    {"P5","Two fast Walkers chasing a wounded bot",28,{26,6},{20,14},{10,6},{},0,false,true},
    {"P6","A wounded bot with a Walker already close",28,{17,6},{}},
    {"P7","One pursuer per healthy bot",100,{23,6},{-15,1,true}},
    {"P8","Two Walkers chasing a healthy bot",100,{26,6},{20,14}},
    {"P9","Wounded bot between two close fast Walkers",28,{14.7f,6},{5.3f,6},{10,6},{},0,false,true},
    {"P10","Same trap with one hit of health remaining",14,{14.7f,6},{5.3f,6},{10,6},{},0,false,true},
    {"R1","Quiet rescue with two eligible helpers",100,{},{},{10,6},{9,2},8000},
    {"R2","Wounded helper already reviving under pursuit",28,{24,8},{},{12,6},{},9000,true},
    {"R3","4.2 s to bleed-out and a blocked firing lane",100,{27,12},{},{12,6},{},4200,true},
    {"R4","Two pursuers interrupt an accepted revive",100,{27,12},{28,-2},{12,6},{},8200,true},
    {"R5","Same deadline as R3 with the guard off-axis",100,{27,12},{},{12,6},{0,14},4200,true},
    {"R6","Same deadline and lane as R3 with a 42 HP helper",42,{27,12},{},{12,6},{},4200,true},
    {"R7","Same as R3 with 9 s to bleed-out",100,{27,12},{},{12,6},{},9000,true},
    {"R8","Same as R3 with a 14 HP helper",14,{27,12},{},{12,6},{},4200,true},
    {"R9","Varied health, deadline and attacker positions",100,{},{},{12,6},{},4200,true,false,true},
};
struct Policy {
    const char *name;
    bool fallBack=false,cover=false,split=false,finish=false,risk=false;
};
const Policy policies[]={
    {"current"},{"retreat",true},{"cover",false,true},{"both",true,true},
    {"split",true,true,true},{"finish",true,true,true,true},
    {"risk",true,true,true,true,true},{"deadline",false,false,false,false,true}
};
constexpr int seeds=50, duration=9000;
constexpr int start=125000;

// Separate random stream for a robustness check after the fixed cases.
// The same 50 layouts run for every profile, slot assignment and policy.
Scene layout(Scene s,int seed){
    if(!s.vary)return s;
    std::mt19937 random(808013+seed);
    s.hp=14+random()%87;
    s.bleed=3200+200*(random()%15);
    s.partner.y=float(int(random()%25)-10);
    s.first={float(22+random()%13),float(int(random()%17)-2)};
    if(seed%2)s.second={float(20+random()%12),float(int(random()%15)-8)};
    return s;
}

void prepare(const Scene& s,int style,int seed,int front){
    reset(T01,style,seed);
    patrol[2]=route();
    add(2,0,0);
    for(int i:{1,2}){
        roster[i].state.armour=0;
        assert(planFor(roster[i]).style==style);
    }
    locate(front,at(s.front.x,s.front.y));
    locate(3-front,at(s.partner.x,s.partner.y));
    roster[front].state.health=s.hp;
    if(s.bleed){
        patient(0,11,4,s.bleed);
        if(s.assisting){
            roster[front].life.intent=0;
            roster[0].life.helper=front;
            roster[0].life.started=start;
            minds[front].patient=0;
            assert(canassist(roster[front],roster[0]));
        }
    }
    for(auto a:{s.first,s.second})if(a.x || a.y)
        walker(a.x,a.y,a.chasesPartner?3-front:front);
}

struct Log {
    int shots=0,coverShots=0,shared=0,interruptions=0,guardShots=0;
    int retreats=0,coverChanges=0,splits=0,holds=0,risks=0,reviveMs=-1;
    std::string opening[3];
};
bool armed(int id){
    return standing(id) && roster[id].state.mag[GUN_ASSAULT]>0 &&
           roster[id].life.intent<0 && !solorecovery(id) &&
           sololoot::kits[id].doing==sololoot::READY;
}
bool clearShot(int id,int target){
    const vec from=bodies[id].o,to=zombie(target).o;
    return dist(from,to)<=32 && visible(from,to) && !friendlyInLine(roster[id],from,to);
}

// Estimate the earliest visible attacker using just the current observation.
// Re-use the existing short cover signal when testing target distribution.
int threat(int id,int victim,bool requireLane,bool unclaimed=false){
    int target=-1,soonest=60000;
    for(int k=0;k<infectedCount;k++){
        const auto& z=zombie(k);
        if(!z.hp || (victim>=0 && z.focus!=victim) || z.focus<1 || !standing(z.focus))continue;
        if(dist(bodies[id].o,z.o)>32 || !visible(bodies[id].o,z.o))continue;
        if(requireLane && !clearShot(id,k))continue;
        if(unclaimed && covered(roster[id],k,clockMs))continue;
        int eta=contactMs(z,dist(z.o,bodies[z.focus].o));
        if(eta<soonest){target=k;soonest=eta;}
    }
    return target;
}

// Seek separation while staying near an armed partner. Reject steps that
// shorten the gap to the closest visible threat, including a flanking pack.
bool retreat(int id,int mate,Command& c){
    if(roster[id].state.health>=35 || !armed(mate) || !visible(bodies[id].o,bodies[mate].o))return false;
    int k=threat(id,id,false);
    if(k<0 || dist(bodies[id].o,zombie(k).o)>19 || dist(bodies[id].o,bodies[mate].o)>32)return false;
    const vec from=bodies[id].o;
    auto gap=[&](vec point){
        float nearest=33;
        for(int j=0;j<infectedCount;j++){
            const auto& z=zombie(j);
            if(z.hp && dist(from,z.o)<=32 && visible(from,z.o))nearest=min(nearest,dist(point,z.o));
        }
        return nearest;
    };
    float best=-1e6f;
    const float initial=gap(from);
    for(int dir=0;dir<16;dir++){
        float angle=dir*22.5f*RAD;
        vec stepDir(cosf(angle),sinf(angle),0);
        vec next=vec(from).add(vec(stepDir).mul(2));
        if(gap(next)<=initial || !visible(from,next) || dist(next,bodies[mate].o)<2.5f)continue;
        vec ahead=vec(from).add(vec(stepDir).mul(6));
        float score=gap(ahead)-.55f*fabsf(dist(ahead,bodies[mate].o)-7);
        if(score>best){best=score;c.direction=stepDir;}
    }
    return best>-1e6f;
}

// Only reconsider an already accepted revive. Never create another helper,
// extend the deadline or copy progress from an interrupted attempt.
bool guarded(int id,int mate,int patientId,int started){
    if(!armed(mate) || !canassist(roster[id],roster[patientId]))return false;
    int remaining=outbreak_round::REVIVE_MS-(clockMs-started);
    if(remaining<=0 || roster[patientId].life.bleedend-clockMs<=remaining)return false;
    int attacker=threat(id,id,false);
    if(attacker<0 || !clearShot(mate,attacker) || threat(mate,mate,false)>=0)return false;
    for(int k=0;k<infectedCount;k++){
        auto& z=zombie(k);
        if(k!=attacker && z.hp && z.focus==id && dist(z.o,bodies[id].o)<=32 && visible(bodies[id].o,z.o))return false;
    }
    return dist(zombie(attacker).o,bodies[id].o)>3.2f;
}

// Experimental HP reserves, independent of weapon accuracy or speed. Estimate
// the cost of finishing without assuming the partner will land a single shot.
bool lastChance(int id,int mate,int patientId,int started){
    const int left=roster[patientId].life.bleedend-clockMs;
    const int remaining=outbreak_round::REVIVE_MS-(clockMs-started);
    if(left>outbreak_round::REVIVE_MS+1500 || left<=remaining || remaining<=0 ||
       !armed(mate) || !canassist(roster[id],roster[patientId]))return false;
    int cost=0;
    for(int k=0;k<infectedCount;k++){
        const auto& z=zombie(k);
        float range=dist(bodies[id].o,z.o);
        if(!z.hp || z.focus!=id || range>32 || !visible(bodies[id].o,z.o))continue;
        int contact=max(z.cooldown-clockMs,contactMs(z,range));
        if(contact<=remaining)cost+=14*(1+(remaining-contact)/1050);
    }
    const int reserve[]={14,50,75,28};
    return roster[id].state.health-cost>=reserve[planFor(roster[id]).style];
}

struct Actor {
    int nextShot=0;
    std::mt19937 bullets;
};
Command choose(int id,const Policy& p,Actor& a,Log& log){
    auto& self=roster[id];
    auto& b=minds[id];
    const int mate=3-id,prior=self.life.intent;
    const bool accepted=prior>=0 && roster[prior].life.helper==id;
    const int started=accepted?roster[prior].life.started:0;
    const int oldCover=b.cover,oldUntil=b.coverUntil;
    Command c=decision(a.nextShot,id);
    if(clockMs==start)log.opening[id]=c.name;
    if(accepted && c.aid!=prior){
        bool guard=p.finish && guarded(id,mate,prior,started);
        if(guard || (p.risk && lastChance(id,mate,prior,started))){
            c={"finish revive",vec(0,0,0),-1,prior};
            self.life.intent=b.patient=prior;
            b.guard=-1;
            b.cover=oldCover;b.coverUntil=oldUntil;
            if(guard)log.holds++;
            else log.risks++;
        }else log.interruptions++;
    }
    if(c.aid>=0){
        auto& patient=roster[c.aid];
        assert(c.fire<0 && canassist(self,patient) && (patient.life.helper<0 || patient.life.helper==id));
        patient.life.helper=id;
        patient.life.started=accepted && prior==c.aid?started:clockMs;
        return c;
    }
    if(p.fallBack && retreat(id,mate,c))log.retreats++;
    if(clockMs<a.nextShot || !armed(id))return c;
    const int own=threat(id,id,false);
    const bool safe=own<0 || dist(bodies[id].o,zombie(own).o)>10;
    if(p.cover && safe && standing(mate) && (roster[mate].state.health<35 || roster[mate].life.intent>=0)){
        const int k=threat(id,mate,true);
        if(k>=0 && dist(bodies[mate].o,zombie(k).o)<=19 && c.fire!=k){
            c.fire=k;
            log.coverChanges++;
        }
    }
    if(p.split && safe && c.fire>=0 && covered(self,c.fire,clockMs)){
        const int other=threat(id,-1,true,true);
        if(other>=0){c.fire=other;log.splits++;}
    }
    if(c.fire>=0){
        b.cover=c.fire;b.coverUntil=clockMs+450;
    }
    return c;
}

void encounter(std::ostream& out,const Scene& s,int style,int seed,int front,const Policy& p){
    prepare(s,style,seed,front);
    World w;
    Log log;
    std::mt19937 variation(1229+seed);
    const float pace=(s.fast?8.32f:5.2f)*(.95f+.01f*(variation()%11));
    const float speed=10*(.95f+.01f*(variation()%11));
    Actor actors[3];
    // Keep shot rolls attached to the role, even with the slot assignments reversed.
    actors[front].bullets.seed(41933+seed);
    actors[3-front].bullets.seed(94631+seed);
    for(int ms=0;ms<duration;ms+=tick){
        setClock(start+ms);
        lives(w,ms);
        if(w.stats.revives && log.reviveMs<0)log.reviveMs=ms;
        Command cmd[3];
        for(int i:{1,2})if(standing(i)){
            randomStream.seed(73831+seed*101+ms/tick+(i==front?100000:0));
            cmd[i]=choose(i,p,actors[i],log);
        }
        assert(cmd[1].aid<0 || cmd[2].aid<0);
        // Resolve both requests against the same pre-movement geometry. A
        // simultaneous shot at an already doomed Walker still costs a round.
        int damage[2]={};
        assert(infectedCount<=2);
        for(int i:{1,2})if(standing(i)){
            int k=cmd[i].fire;
            if(k<0)continue;
            assert(k<infectedCount && zombie(k).hp && cmd[i].aid<0 && clockMs>=actors[i].nextShot && armed(i));
            if(friendlyInLine(roster[i],bodies[i].o,zombie(k).o))continue;
            if(zombie(k).focus==3-i)log.coverShots++;
            if(cmd[3-i].aid>=0)log.guardShots++;
            log.shots++;
            roster[i].state.mag[GUN_ASSAULT]--;
            actors[i].nextShot=clockMs+600;
            if(actors[i].bullets()%100<65)damage[k]+=22;
        }
        if(cmd[1].fire>=0 && cmd[1].fire==cmd[2].fire)log.shared++;
        for(int k=0;k<infectedCount;k++)zombie(k).hp=max(0,zombie(k).hp-damage[k]);
        for(int i:{1,2})if(standing(i) && cmd[i].aid<0)go(i,cmd[i].direction,speed*step);
        updateWalkers(w,pace);
    }
    bool clear=true;
    for(int k=0;k<infectedCount;k++)if(zombie(k).hp)clear=false;
    const bool alive=standing(1) && standing(2);
    const bool team=alive && (!s.bleed || standing(0));
    assert(log.reviveMs<0 || log.reviveMs>=outbreak_round::REVIVE_MS);
    out<<s.id<<','<<styleName[style]<<','<<seed<<','<<front<<','<<p.name<<','
       <<team<<','<<alive<<','<<clear<<','<<w.stats.damage+w.stats.allyDamage<<','
       <<log.shots<<','<<log.coverShots<<','<<log.shared<<','<<log.guardShots<<','
       <<log.reviveMs<<','<<log.interruptions<<','<<log.retreats<<','<<log.coverChanges<<','
       <<log.splits<<','<<log.holds<<','<<log.risks<<','<<log.opening[front]<<','<<log.opening[3-front]<<'\n';
}

void run(){
    std::ofstream out("coordination.csv"), index("pair-scenes.csv");
    out<<"id,style,seed,front_slot,policy,team_up,bots_up,clear,damage,shots,cover_shots,same_target_ticks,"
         "guard_shots,revive_ms,interruptions,retreat_steps,cover_changes,redirects,holds,risk_steps,front_opening,partner_opening\n";
    index<<"id,situation\n";
    for(const auto& scene:scenes){
        index<<scene.id<<",\""<<scene.description<<"\"\n";
        for(int style=0;style<4;style++)for(int seed=0;seed<seeds;seed++){
            Scene s=layout(scene,seed);
            for(int front:{1,2})for(const auto& p:policies)
                if((!p.finish && !p.risk) || s.assisting)encounter(out,s,style,seed,front,p);
        }
    }
    out.close();index.close();assert(out && index);
}
}
