// Controlled states for the unchanged production think() function. The moving
// model uses the existing lab's flat floor. See round.cjs for real Blackwood.
namespace lab::study {
constexpr int width=101, extent=6*(width/2);
constexpr int loads[]={0,1,2,3,5,10,15,25,50,100};
constexpr int clocks[]={840,660,540,420,300,180,60,30}; // seconds left
enum Support { ALONE, NEAR, FAR, WOUNDED, DOWN, RETURNING };
const char *supportNames[]={"alone","near","far","wounded","down","returning"};
enum Pack { IDLE, CHASE, WOUNDED_PACK, WAVE };
const char *packNames[]={"idle","chase","wounded","wave"};
enum Side { FRONT, BACK, SURROUND, BLOCK };
const char *sideNames[]={"front","back","surround","blocking"};
struct State {
    bool rogue;
    int style, left, walkers;
    Support support;
    Side side;
    Pack pack;
    bool doorway=false;
    int seed=51;
};
// Each larger pack contains the previous one. Do not stack 100 bodies at
// one point or equate all of them with the CPU's 25-unit pressure count.
void populate(const State& s){
    for(int i=0;i<s.walkers;i++){
        int row=s.side==SURROUND ? i/4 : i;
        int width=s.side==SURROUND ? 5 : 7;
        int j=row%width;
        float x=(s.side==BLOCK && row<7) ? 6 : 16+3*(row/width);
        float y=3*((j+1)/2)*(j%2 ? 1 : -1);
        if(s.side==SURROUND){
            if(i%4>=2) x=-x;
            if(i%2) std::swap(x,y);
        }else if(s.side==BACK)x=-x;
        walker(x,y,s.pack==IDLE?-1:subject);
        auto& w=zombie(i);
        assert(!blocked(w.o));
        if(s.pack==WOUNDED_PACK) w.hp=18;
        if(s.pack==WAVE) w.waveUntil=clockMs+30000;
    }
}
void setupState(const State& s){
    reset(s.rogue?I01:S01,s.style,s.seed);
    setClock(outbreak_round::DURATION_MS-1000*s.left);
    // A is 84 units east. Early decisions still see only the public mask.
    origin=vec(428,456,0);
    shelter=s.doorway;
    static int previous=-1;
    const int index=2*int(s.rogue)+int(s.doorway);
    if(index!=previous){grid<width>();previous=index;}
    locate(subject,origin);
    bot.state.armour=0;
    arm(subject,GUN_ASSAULT,30,0);
    if(s.left==60) solo_director::defense.remaining=20000;
    if(s.left==30){
        solo_director::defense.remaining=0;
        solo_director::defense.openedAt=clockMs-1000;
    }
    if(s.support!=ALONE){
        auto& mate=add(2,0,s.support==FAR?50:5);
        mate.life.slot=1;
        mate.state.armour=0;
        arm(2,GUN_ASSAULT,30,0);
        patrol[2]=route();
        if(s.rogue){
            independentPlans[2]=independentPlans[subject];
            assert(pacts.join(subject,2,clockMs));
        }
        if(s.support==WOUNDED)mate.state.health=25;
        if(s.support==DOWN){
            mate.state.health=50;
            mate.life.bleedend=clockMs+outbreak_round::bleedtime(outbreak_round::phase(clockMs));
        }
        if(s.support==RETURNING)mate.life.redeployAt=clockMs+10000;
    }
    populate(s);
    assert(dist(bot.state.o,sg->outbreakexit)==84);
}

void describe(std::ostream& f,const State& s){
    f<<(s.rogue?"Rogues":"Squads")<<','<<styleName[s.style]<<','<<s.left<<','<<s.walkers<<','
     <<supportNames[s.support]<<','<<sideNames[s.side]<<','<<packNames[s.pack]<<','
     <<(s.doorway?"doorway":"open")<<','<<s.seed;
}
const char* dimensions="mode,profile,left,walkers,support,side,pack,layout,seed";
void sample(std::ostream& f,const State& s,const char* test,int gap=84,int mates=-1,int lateral=0,const char* opponent="none"){
    pressure p;p.observe(body,subject);
    int gun=bot.state.gunselect;
    int ammo=bot.state.mag[gun];
    auto c=decision(0);
    describe(f,s);
    f<<','<<test<<','<<gap<<','<<(mates<0?int(s.support!=ALONE):mates)<<','
     <<(lateral?lateral:s.support==ALONE?0:s.support==FAR?50:5)<<','<<bot.state.health<<','
     <<gun<<','<<ammo<<','<<opponent<<','<<p.count<<','<<p.chasing<<','<<c.name<<','
     <<(c.fire==-2?"rival":c.fire>=0?"walker":"none")<<','<<c.aid<<','
     <<std::lround(100*c.direction.x)<<','<<std::lround(100*c.direction.y)<<','
     <<max(0,mind.retreatUntil-clockMs)<<'\n';
}
void snapshots(){
    std::ofstream f("states.csv");
    f<<dimensions<<",test,exit_gap,mates,mate_gap,hp,gun,mag,opponent,nearby,chasing,action,shot,aid,dx,dy,retreat_ms\n";
    for(bool rogue:{false,true})for(bool wall:{false,true})
    for(int style=0;style<4;style++)for(int left:clocks)for(int n:loads)
    for(auto mate:{ALONE,NEAR,FAR,WOUNDED,DOWN})for(auto side:{FRONT,BACK,SURROUND,BLOCK})
    for(auto pack:{IDLE,CHASE,WOUNDED_PACK,WAVE}){
        State s{rogue,style,left,n,mate,side,pack,wall};
        setupState(s);
        sample(f,s,"core");
    }
    // Isolate objective distance and teammate spacing. A single Rogue can
    // have one partner. A waiting survivor is only possible before 05:00.
    for(bool rogue:{false,true})for(int style=0;style<4;style++)for(int n:loads){
        for(int left:{300,180,60,30})for(int gap:{0,25,100,250,500}){
            State s{rogue,style,left,n,ALONE,FRONT,CHASE};
            setupState(s);
            sg->outbreakexit=at(gap,0);
            sample(f,s,"zone",gap);
        }
        for(int left:clocks){
            if(left>300){
                State s{rogue,style,left,n,RETURNING,FRONT,CHASE};
                setupState(s);sample(f,s,"return");
            }
            for(int distance:{5,25,50,100,250})for(int count=1;count<=(rogue?1:3);count++){
                State s{rogue,style,left,n,NEAR,FRONT,CHASE};
                setupState(s);
                locate(2,at(0,distance));
                if(count>=2)add(3,0,-distance);
                if(count>=3)add(4,-distance,0);
                sample(f,s,"spacing",84,count,distance);
            }
        }
    }
    // Repeat identical scenes with a rival at 16 units across the lane.
    // Recent hostility is set before the observation, not sent as fresh damage.
    const int guns[][2]={{GUN_KNIFE,1},{GUN_PISTOL,20},{GUN_SHOTGUN,7},{GUN_SNIPER,5},
                        {GUN_ASSAULT,30},{GUN_ASSAULT,12},{GUN_ASSAULT,3},{GUN_ASSAULT,0}};
    for(bool rogue:{false,true})for(int style=0;style<4;style++)for(int left:{660,420,180,30})
    for(int n:{0,2,5})for(int hp:{100,75,50,25,10})for(auto& g:guns)
    for(int rival=0;rival<=2;rival++){
        State s{rogue,style,left,n,ALONE,FRONT,CHASE};
        setupState(s);bot.state.health=hp;
        arm(subject,g[0],g[1],0);
        if(rival)add(0,0,-16,TEAM_CLA);
        if(rival==2)solo_director::opponentHit(bot,roster[0],10);
        sample(f,s,"loadout",84,0,0,rival==0?"none":rival==1?"neutral":"hostile");
    }
    f.close();assert(f);
}
// 200 ms flat-floor encounters. Production targeting, reaction range, gait,
// attack reach and wound alarms. No collision resolution or new arrivals.
// Movement, hit resolution, damage and life accounting are lab assumptions.
struct Moving {
    World w;
    int first=-1, fleeing=0, backs=0, active=0, shots=0, covers=0, attempts=0, hits=0;
    bool retreat=false, leftGrid=false;
    float travel=0, best=84;
};
void advancePack(Moving& m){
    downSince[2]=roster[2].life.bleedend?m.w.start:0;
    for(int i=0;i<infectedCount;i++){
        auto& z=zombie(i);
        if(!z.hp)continue;
        if(z.strike){
            if(clockMs<z.strike)continue;
            z.strike=z.think=0;
            if(z.focus>=0 && attackable(&roster[z.focus]) && inreach(z,roster[z.focus],3.2f)){
                if(z.focus==subject)m.hits++;
                hurt(z.focus,solo_walker::HIT_DAMAGE,m.w.stats);
            }
            z.cooldown=clockMs+solo_walker::COOLDOWN_MS;
        }
        if(clockMs>=z.think)track(z,clockMs);
        if(z.forget<=clockMs)continue;
        if(z.focus>=0 && attackable(&roster[z.focus]) && inreach(z,roster[z.focus],2.85f)){
            if(clockMs>=z.cooldown){
                if(z.focus==subject)m.attempts++;
                z.strike=clockMs+400;
            }
            continue;
        }
        z.o.add(unit(vec(z.aim).sub(z.o)).mul(min(dist(z.o,z.aim),gait(z).speed*step)));
    }
}
void episode(std::ostream &f,const State& s){
    setupState(s);
    Moving m;
    m.w.start=clockMs;
    auto& result=m.w.stats;
    const int duration=min(s.left,90)*1000;
    // These trials have exactly one unopposed group at extraction.
    solo_director::seats=s.support==ALONE?1:2;
    interceptExit=true;
    for(int i:{1,2})roster[i].state.mag[GUN_KNIFE]=1;
    for(int i=0;i<infectedCount;i++){
        auto& z=zombie(i);
        z.target=z.aim=bodypoint(bot);
        z.forget=clockMs+30000;
        z.eyeheight=4.5f;
    }
    std::mt19937 bullets[]={std::mt19937(8123+s.seed),std::mt19937(2417+s.seed)};
    for(int ms=0;ms<=duration;ms+=tick){
        setClock(m.w.start+ms);
        lives(m.w,ms);
        if(!standing(subject) || ms==duration)break;
        if(inperimeter(bot) && m.first<0)m.first=ms;
        Command cmd[3];
        int damage[100]={};
        for(int id:{1,2})if(standing(id)){
            auto& c=roster[id];
            const int prior=c.life.intent;
            const int began=prior>=0?roster[prior].life.started:0;
            randomStream.seed(s.seed*100000+ms/tick+id*1000);
            cmd[id]=decision(minds[id].shot,id);
            if(cmd[id].aid>=0){
                auto& patient=roster[cmd[id].aid];
                assert(canassist(c,patient));
                patient.life.helper=id;
                patient.life.started=prior==cmd[id].aid?began:clockMs;
            }
            int k=cmd[id].fire;
            if(k<0)continue;
            assert(k<infectedCount && zombie(k).hp);
            const bool melee=c.state.gunselect==GUN_KNIFE;
            if(!melee){
                assert(c.state.mag[GUN_ASSAULT]>0);
                c.state.mag[GUN_ASSAULT]--;
                if(id==1)m.shots++;
                if(zombie(k).focus==3-id)m.covers++;
            }
            if(friendlyInLine(c,bodies[id].o,zombie(k).o))continue;
            if(melee)damage[k]+=50;
            else if(bullets[id-1]()%100<65)damage[k]+=22;
        }
        for(int k=0;k<infectedCount;k++)if(damage[k]){
            auto& z=zombie(k);
            z.hp=max(0,z.hp-damage[k]);
            alertwalkers(z,clockMs);
        }
        if(!ms)result.first=cmd[1].name;
        const bool retreat=cmd[1].name=="escape horde";
        if(retreat && !m.retreat)++m.backs;
        m.retreat=retreat;
        m.fleeing+=retreat;
        m.active++;
        vec previous=bot.state.o;
        for(int id:{1,2})if(standing(id) && cmd[id].aid<0 && clockMs>=roster[id].life.recoveruntil){
            go(id,cmd[id].direction,16*step);
            vec offset=vec(roster[id].state.o).sub(origin);
            m.leftGrid |= fabsf(offset.x)>extent || fabsf(offset.y)>extent;
        }
        m.travel+=dist(previous,bot.state.o);
        m.best=min(m.best,dist(bot.state.o,sg->outbreakexit));
        advancePack(m);
    }
    if(m.first<0 && (result.board || (standing(subject) && inperimeter(bot))))m.first=clockMs-m.w.start;
    assert(m.hits<=m.attempts && m.active && (!result.board || m.first>=0));
    describe(f,s);
    f<<','<<result.first<<','<<m.first<<','<<m.active*tick<<','<<m.fleeing*tick<<','<<m.backs
     <<','<<m.travel<<','<<m.best<<','<<dist(bot.state.o,sg->outbreakexit)<<','<<m.leftGrid
     <<','<<m.shots<<','<<m.covers<<','<<m.attempts<<','<<m.hits<<','<<result.damage
     <<','<<result.revives<<','<<result.openMs<<','<<result.board<<','<<result.teamBoard
     <<','<<(standing(1)||result.board)<<','<<(standing(2)||result.teamBoard)<<'\n';
}
void run(){
    snapshots();
    std::ofstream f("progress.csv");
    f<<dimensions<<",first,ring_ms,active_ms,retreat_ms,retreats,travel,best_gap,final_gap,outside_grid,"
        "shots,pair_cover_shots,attempts,hits,damage,revives,open_ms,boarded,mate_boarded,alive,mate_alive\n";
    for(bool rogue:{false,true})for(int style=0;style<4;style++)
    for(int left:{300,60,30})for(int n:loads)for(auto mate:{ALONE,NEAR,FAR,DOWN})
    for(auto side:{FRONT,BACK,SURROUND})for(auto pack:{CHASE,WAVE})for(int seed:{51,52})
        episode(f,{rogue,style,left,n,mate,side,pack,false,seed});
    f.close();assert(f);
}
}
