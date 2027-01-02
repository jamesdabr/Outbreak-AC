#include "fixture.h"
using namespace solo;

namespace {
enum Scene {
    S01, S02, S03, S04, S05, S06, S07, S08, S09, S10,
    I01, I02, I03, I04, I05, I06, I07, I08, I09, I10,
    T01, T02, T03, T04, T05, T06, T07, T08, T09, T10,
    E01, E02, E03, E04, E05, E06, E07, E08, E09, E10,
};
constexpr int subject=1;
static_assert(AGGRESSIVE==0 && CAUTIOUS==1 && OPPORTUNIST==2 && OBJECTIVE==3);
const char* styleName[]={"Aggressive","Cautious","Opportunistic","Objective"};
const char* labels[]={
    "S01 Loaded rifle against three pursuers",
    "S02 Empty rifle, loaded pistol, five pursuers",
    "S03 Fifteen Walkers, only west escape open",
    "S04 Cornered with two grenades and six Walkers",
    "S05 Critical health, medicine 18 units away",
    "S06 Horde at a building entrance",
    "S07 Second horde beyond the pressure scan",
    "S08 Two pursuers, armed and healthy, ally standing",
    "S09 Walker pursuing ally at 18 units",
    "S10 Recon versus siren with idle Walkers",
    "I01 Human approaches with only a knife",
    "I02 Human gunshot and a dead Walker near bot",
    "I03 Human closes in over five observations",
    "I04 Human aims a loaded rifle at the bot",
    "I05 Dropped rifle eight units from knife-only bot",
    "I06 Two CPU strangers facing a horde",
    "I07 Previous attacker reappears after 30 seconds",
    "I08 Partner pursued by a Walker at 16.5 units",
    "I09 Human requests pact during horde pressure",
    "I10 Accidental hit from pact partner",
    "T01 Safe teammate within revive range",
    "T02 Patient with two Walkers at the body",
    "T03 Patient inside a large horde",
    "T04 Two patients, farther one has more time",
    "T05 Last standing teammate, two pursuers",
    "T06 One medkit, healthy bot and critical ally",
    "T07 Leader moving past a doorway",
    "T08 Teammate obstructs a shot at attacker",
    "T09 Separated from leader by 72 units",
    "T10 Human holds position under distant threat",
    "E01 Five seconds of defense left, three pursuers",
    "E02 Thirty seconds left, twenty to defend",
    "E03 Downed teammate beside open exit",
    "E04 One rival competing for the last seat",
    "E05 Rival defending exit, seats available",
    "E06 Horde from one side of defense zone",
    "E07 Seven HP, boarding open under pressure",
    "E08 Vacant exit losing progress",
    "E09 Retreat lasts longer than remaining match",
    "E10 Defense impossible before deadline"
};
static_assert(std::size(labels)==E10+1);
int clockMs, infectedCount;
client& bot=roster[subject];
brain& mind=minds[subject];
auto& kit=sololoot::kits[subject];
auto& body=bodies[subject];
vec at(float x,float y){return vec(origin).add(vec(x,y,0));}

template<int side=35> void grid(){
    static_assert(side*side<=MAX_NODES);
    // Synthetic six-unit floor graph. Rebuild route caches when walls change.
    memset(horde_routes::grid,0,sizeof(horde_routes::grid));
    nodecount=0; offsets.clear(); incoming.clear();
    int id[side][side]={};
    for(int i=0;i<side;i++)for(int j=0;j<side;j++){
        vec n=at((i-side/2)*6,(j-side/2)*6); n.z=2;
        if(blocked(n))continue;
        nodes[nodecount]=n;
        horde_routes::grid[int(n.x)/6][int(n.y)/6]=id[i][j]=++nodecount;
    }
    for(int i=0;i<side;i++)for(int j=0;j<side;j++)if(id[i][j]){
        offsets.add(incoming.length());
        for(int x:{-1,0,1})for(int y:{-1,0,1}){
            if(abs(x)+abs(y)!=1||i+x<0||j+y<0||i+x>=side||j+y>=side)continue;
            int next=id[i+x][j+y];
            if(next && visible(nodes[id[i][j]-1],nodes[next-1]))incoming.add(next-1);
        }
    }
    offsets.add(incoming.length());
}
void arm(int id,int gun,int mag,int reserve){
    auto& k=sololoot::kits[id]; k=sololoot::kit();
    int slot=gun==GUN_KNIFE ? 2 : gun==GUN_PISTOL ? 0 : 1;
    k.active=slot;
    if(slot<2) k.slots[slot]={gun,mag,reserve};
    auto& s=roster[id].state;
    std::fill_n(s.mag,NUMGUNS,0); std::fill_n(s.ammo,NUMGUNS,0);
    s.gunselect=bodies[id].gunselect=gun;
    s.mag[gun]=mag; s.ammo[gun]=reserve;
}
client& add(int id,float x,float y,int team=TEAM_RVSF){
    client& c=roster[id];
    c.isonrightmap=true; c.outbreakpositionmillis=clockMs; c.team=team;
    c.state.o=at(x,y); c.life.slot=0;
    bodies[id].o=c.state.o; bodies[id].o.z+=4.5f;
    bodies[id].yaw=atan2f(-y,-x)/RAD+90;
    arm(id,GUN_ASSAULT,30,120);
    return c;
}
void patient(int id,float x,float y,int ms=15000){
    auto& c=add(id,x,y); c.life.bleedend=clockMs+ms; c.state.health=50;
}
void walker(float x,float y,int chases=subject){
    auto& w=zombie(infectedCount++); w.hp=54; w.focus=chases; w.o=at(x,y); w.o.z=4.5f;
}
void crowd(int n,float x,int chases=subject){
    for(int i=0;i<n;i++) walker(x+(i/5)*3,(i%5-(min(5,n)-1)*.5f)*3,chases);
}
// Place the extra pursuer without moving either of the original two.
void pursuit(bool third){
    walker(19,-3);
    walker(19,3);
    if(third) walker(19,0);
}
void medicine(float x){
    entity item;item.type=I_HEALTH;item.x=origin.x+x;item.y=origin.y;
    ents.add(item);sg->sents.add(item);
}
void setClock(int ms){
    clockMs=sg->gamemillis=ms;
    for(auto c:clients)if(c->isonrightmap)c->outbreakpositionmillis=ms;
}
void thinkNow(int id=subject){
    assert(solo_director::enabled() && available(&roster[id]));
    if(ob_browser_map::rogues)updatePacts(clockMs);
    think(roster[id],bodies[id],minds[id],clockMs);
    passAlly(roster[id],bodies[id],minds[id]);
    assert(minds[id].action);
}
void reset(int n,int style,int seed){
    randomStream.seed(seed);
    aimed=offerSeen=pactRequest=-1;
    world=game();ents.clear();clients.clear(); pacts.reset();
    ob_browser_map::rogues=n>=I01 && n<=I10;
    clockMs=sg->gamemillis=n>=E01?540000:ob_browser_map::rogues?320000:125000;
    origin=n>=E01?vec(500,456,0):n==S10?vec(380,354,0):vec(380,360,0);
    corridor=n==S03;
    corner=n==S04;
    shelter=n==S06 || n==T07;
    solo_run::state=solo_run::roundstate();
    solo_director::defense=solo_director::defenseClock();
    solo_director::seats=8;
    solo_director::rebuilding=false;
    solo_director::alternate=0;
    for(auto& line:solo_director::relations)for(auto& v:line)v={};
    for(auto& v:solo_director::standings)v={};
    sololoot::loose.clear();
    for(int i=0;i<ob_browser_map::rosterSize();i++){
        roster[i]=client(); roster[i].clientnum=i; clients.add(roster+i);
        bodies[i]=playerent(); minds[i]=brain(); control[i]=restraint();
        solo_director::conduct[i]={}; sololoot::collected[i].clear();
        sololoot::kits[i]=sololoot::kit();
        roguePads[i]=i; independentPlans[i]={CAUTIOUS,352000,0};
    }
    for(int i=0;i<infectedCount;i++)zombie(i)=infected();
    infectedCount=0;
    walker_grid::dirty=true;
    for(auto& p:plans)p={CAUTIOUS,352000,0};
    // Use production departure times, including style delays and seeded jitter.
    // The common rank holds the candidate site constant.
    assignsquads(-1); // reset the scheduler clock before the real round at t=0
    assignsquads(0);
    int departure=-1;
    for(auto& p:plans)if(p.style==style)departure=p.departure;
    if(ob_browser_map::rogues){
        for(auto& p:independentPlans)if(p.style==style){departure=p.departure;break;}
    }
    assert(departure>=outbreak_round::PHASE_MS);
    plans[team_base(TEAM_RVSF)]=independentPlans[subject]={style,departure,0};
    independentPlans[2]={CAUTIOUS,352000,0};
    nextPair=0;
    add(subject,0,0);
    // At the origin atan2(-0,-0) faces away from the staged sightings.
    body.yaw=90;
    // Reuse only the immutable floor graph. Clear the bot's route every time.
    static int layout=-1;
    if(layout!=n){grid();layout=n;}
    patrol[subject]=route();
    randomStream.seed(seed);
}
void scene(int n,int variant){
    // variant=0 is the named baseline. Alter one specific condition for comparisons.
    using namespace solo_director;
    if(n>=E01){
        defense.remaining=20000; defense.occupied=true;defense.last=clockMs;
    }
    if(ob_browser_map::rogues && n!=I06){
        add(0,16,0,TEAM_CLA);
    }
    switch(n){
    case S01: add(0,-10,9);pursuit(!variant);break;
    case S02: arm(subject,GUN_ASSAULT,0,0);kit.slots[0]={GUN_PISTOL,20,40};crowd(5,11);break;
    case S03:
        for(int i=0;i<15;i++){float a=(-105+15*i)*RAD;walker(15*cosf(a),15*sinf(a));}break;
    case S04:
        kit.grenades=2;bot.state.mag[GUN_GRENADE]=2;
        for(int i=0;i<6;i++)walker(6+i*2,16-i*2);
        break;
    case S05: bot.state.health=11;medicine(18);break;
    case S06: crowd(6,-15);break;
    case S07: crowd(6,17); if(!variant)crowd(8,-49,-1);break;
    case S08:
        if(!variant) add(0,-10,9);
        pursuit(false);
        break;
    case S09: add(0,20,6); walker(variant?15.5f:18,0,0);break;
    case S10:
        // One minute to use the opposite radio, with a nearby siren available.
        setClock(solo_run::TWO_SITES-60000);solo_run::state.hub=0;solo_run::state.recon=1;
        for(int j=0;j<3;j++)walker(60+j*3,-120,-1);
        break;
    case I01: arm(0,GUN_KNIFE,1,0);bodies[0].vel.x=-1;break;
    case I02:
        if(!variant){
            walker(9,3);zombie(0).hp=0;
            roster[0].state.lastshot=clockMs;hearshot(roster[0]);
        }break;
    case I03:
        // Keep the same history length, timing and final pose in both arms.
        for(int i=0;i<5;i++){
            setClock(315000+1000*i);
            add(0,variant?16:24-2*i,0,TEAM_CLA);
            bodies[0].vel.x=variant?0:-1;
            thinkNow();
        }
        setClock(320000);
        add(0,16,0,TEAM_CLA);
        bodies[0].vel.x=0;
        bot.events.clear();
        aimed=-1;
        break;
    case I04: if(variant)bodies[0].yaw+=180;break;
    case I05:
        arm(subject,GUN_KNIFE,1,0);
        sololoot::loose.add({at(variant?3:8,0),sololoot::firearm(GUN_ASSAULT,30,60),-2});
        sololoot::interact(bot); // stationary pickup check, as on the prior engine tick
        break;
    case I06: add(2,12,0,TEAM_GREEN);crowd(6,-14);break;
    case I07: pacts.hit(0,subject,clockMs-(variant?61000:30000),outbreak_round::DURATION_MS);break;
    case I08:
        if(!pacts.join(0,subject,clockMs)) std::abort();
        walker(16.5f,3,0);
        break;
    case I09:
        if(!variant) pactRequest=subject;
        crowd(5,-16);
        break;
    case I10:
        if(!pacts.join(0,subject,clockMs)) std::abort();
        bot.state.health-=1;
        opponentHit(bot,roster[0],1);break;
    case T01: patient(0,4,0);break;
    case T02: patient(0,5,0);walker(10,2,-1);if(!variant)walker(10,-2,-1);break;
    case T03: patient(0,10,0);crowd(9,11);break;
    case T04:
        patient(variant?3:2,20,0,25000);
        patient(variant?2:3,4,0,4500);break;
    case T05: patient(0,-12,0);pursuit(false);break;
    case T06:
        bot.state.health=variant?79:80;add(0,11,4).state.health=11;medicine(8);break;
    case T07: add(0,21,12);bodies[0].vel=vec(1,0,0);break;
    case T08:
        add(0,10,variant?5:0);add(2,20,0,TEAM_GREEN);
        opponentHit(bot,roster[2],10);break;
    case T09: add(0,72,0);break;
    case T10: add(0,20,5);walker(17,0,0);break;
    case E01:
        defense.remaining=5000;add(0,-26,12);pursuit(!variant);break;
    case E02:
        setClock(690000);defense.last=clockMs;add(0,-26,12);pursuit(variant);break;
    case E03:
        defense.openedAt=clockMs-200;defense.remaining=0;patient(0,4,0);
        if(variant){roster[0].life.helper=1;bot.life.intent=0;mind.patient=0;}break;
    case E04:
        seats=2;sg->outbreakwinners=1;defense.openedAt=clockMs-200;defense.remaining=0;
        add(2,variant?9:6,0,TEAM_GREEN);break;
    case E05: add(2,16,0,TEAM_GREEN);break;
    case E06: crowd(9,-13);break;
    case E07: bot.state.health=7;defense.openedAt=clockMs-500;defense.remaining=0;crowd(6,-13);break;
    case E08:
        sg->outbreakexit=at(60,0);
        defense.occupied=false;
        defense.vacantSince=defense.last=clockMs-13000;
        defense.update(clockMs,false);
        break;
    case E09:
        setClock(712000);defense.remaining=3000;defense.last=clockMs;
        if(!variant)pursuit(false);
        thinkNow();setClock(713000);
        for(int i=0;i<2;i++)zombie(i).hp=0;
        defense.update(clockMs,inperimeter(bot));
        bot.events.clear();
        aimed=-1;
        break;
    case E10:
        setClock(710000);defense.occupied=false;defense.last=clockMs;
        defense.remaining=variant?5000:60000;sg->outbreakexit=at(42,0);break;
    }
}
void report(int n,int style,int seed,int variant){
    auto &b=mind;
    const char* weapon=kit.doing==sololoot::RELOAD?"reload":kit.doing==sololoot::SWAP?"swap":"ready";
    int fired=-1;
    for(auto& e:bot.events)if(e.shot.type==GE_SHOT)fired=e.shot.gun;
    vec delta=b.goal<0?vec(0,0,0):vec(nodes[b.goal]).sub(origin);
    float angle=(body.yaw-90)*RAD;
    int dx=std::lround((cosf(angle)*body.move+sinf(angle)*body.strafe)*100);
    int dy=std::lround((sinf(angle)*body.move-cosf(angle)*body.strafe)*100);
    pressure local;local.observe(body,subject);
    std::cout<<std::string(labels[n],3)<<','<<styleName[style]<<','<<seed<<','<<variant<<','
        <<(ob_browser_map::rogues?"Rogues":"Squads")<<','<<clockMs<<','<<b.action<<','
        <<(fired<0?"none":aimed>=0?"survivor":"infected")<<','<<aimed<<','<<fired<<','
        <<weapon<<','<<kit.type(kit.active)<<','<<kit.grenades<<','<<b.patient<<','<<bot.life.intent<<','
        <<b.loot<<','<<offerSeen<<','<<solopartner(subject)<<','<<local.count<<','<<local.chasing<<','
        <<max(0,b.retreatUntil-clockMs)<<','<<max(0,b.regroupUntil-clockMs)<<','
        <<int(delta.x)<<','<<int(delta.y)<<','<<dx<<','<<dy<<','<<b.following<<','
        <<(sololoot::carried(kit,GUN_ASSAULT)>=0)<<','<<b.role<<','<<solo_director::defense.remaining<<','<<(ob_browser_map::rogues?independentPlans[subject]:plans[team_base(bot.team)]).departure
        <<",\""<<std::string(labels[n]+4)<<"\""<<'\n';
}

// Exercise the actual decision tree without any of the experiment's command overrides.
void checkCoordination(int style){
    auto holding=[](){return bot.life.intent==0 && mind.patient==0 &&
                             !body.move && !body.strafe && bot.events.empty();};
    auto aid=[&](int hp,int left,bool clear=false){
        reset(T01,style,0);
        bot.state.health=hp;bot.state.armour=0;
        patient(0,-1,-2,left);
        bot.life.intent=mind.patient=0;
        roster[0].life.helper=subject;
        roster[0].life.started=clockMs;
        add(2,-12,clear?8:-6);
        walker(15,6);
    };
    // The patient is about to bleed out. A blocked guard cannot be
    // counted on to land a shot, so an affordable hit matters.
    aid(100,4200);thinkNow();assert(holding());
    aid(42,4200);thinkNow();assert(holding()==(style==AGGRESSIVE || style==OBJECTIVE));
    aid(14,4200);thinkNow();assert(!holding());
    aid(100,9000);thinkNow();assert(!holding());
    aid(100,9000,true);thinkNow();assert(holding());
    aid(100,9000,true);walker(-20,8,2);thinkNow();assert(!holding());
    aid(100,4200);roster[0].life.helper=-1;thinkNow();assert(!holding());
    aid(100,4200);arm(2,GUN_KNIFE,1,0);thinkNow();assert(!holding());
    aid(100,4200);sololoot::kits[2].doing=sololoot::RELOAD;thinkNow();assert(!holding());
    aid(100,4200);zombie(0).kind=STALKER;thinkNow();assert(!holding());
    aid(100,4200);control[subject].acid=0;thinkNow();assert(!holding());
    aid(100,4200);zombie(0).focus=0;thinkNow();assert(!holding());
    aid(100,4200);add(3,-9,0,TEAM_GREEN);solo_director::opponentHit(bot,roster[3],10);
    thinkNow();assert(!holding());
    // An imminent Walker hit on the helper can be absorbed, never a lethal one.
    aid(100,900);roster[0].life.started=clockMs-2400;
    zombie(0).o=vec(body.o).add(vec(3,0,0));zombie(0).strike=clockMs+200;
    thinkNow();assert(holding());
    bot.state.health=14;thinkNow();assert(!holding());

    for(bool rogue:{false,true}){
        reset(rogue?I08:T01,style,0);
        add(0,14,7,rogue?TEAM_CLA:TEAM_RVSF).state.health=28;
        if(rogue && !pacts.join(0,subject,clockMs))std::abort();
        walker(28,4,0);
        thinkNow();assert(mind.cover==0 && !bot.events.empty());
    }
    reset(T01,style,0);add(0,14,7).state.health=28;add(2,-10,2);
    walker(28,4,0);walker(23,19,0);
    minds[2].cover=0;minds[2].coverUntil=clockMs+450;
    thinkNow();assert(mind.cover==1 && !bot.events.empty());

    reset(T01,style,0);bot.state.health=28;add(0,-14,0);walker(18,0);
    pressure lane;lane.observe(body,subject);
    assert(retreatSupport(bot,lane,clockMs)==&bodies[0]);
    thinkNow();assert(!std::strcmp(mind.action,"withdraw"));
    walker(-12,0);
    pressure trapped;trapped.observe(body,subject);
    assert(!retreatSupport(bot,trapped,clockMs));
}

void checkRoutes(){
    // 4 -> 3 -> {1,2} -> 0, with an isolated node 5. A request for 1
    // must leave both siblings queued for a later, more distant pursuer.
    nodecount=6; offsets.clear(); incoming.clear();
    for(int i:{0,2,3,4,5,5,5}) offsets.add(i);
    for(int i:{1,2,3,3,4}) incoming.add(i);
    route a,b;
    assert(a.step(1,0)==0 && a.next[2]==0 && a.next[3]==-1);
    assert(b.step(4,0,-1,true)==3 && b.step(3,0,-1,true)==2);
    assert(a.step(3,0)==1 && a.next[4]==-1);
    assert(a.step(4,0)==3 && a.step(5,0)==-1 && a.step(3,0)==1);
    assert(a.step(3,0,1)==2 && a.step(1,0,1)==-1);
    assert(a.step(3,0,-1,true)==2 && a.step(3,0)==1);
    assert(a.step(3,3)==3 && a.step(0,3)==-1 && a.step(4,3)==3);
}
void checkCrossing(){
    reset(S01,AGGRESSIVE,3);
    walker(-96,0,-1);
    infected& w=zombie(0);
    assert(gait(w).speed==5.2f);
    const int end=nearest(at(90,0));
    investigate(w,at(-96,0),clockMs);
    w.marchGoal=end;
    w.waveUntil=w.forget=clockMs+90000;
    assert(gait(w).speed==9.36f);
    ob_browser_map::rogues=true;
    assert(gait(w).speed==8.32f);
    ob_browser_map::rogues=false;
    w.hp=10;
    assert(gait(w).speed==10.4f);
    w.hp=WALKER_HP;
    track(w,clockMs);
    assert(w.focus<0 && w.marchGoal==end && vec(w.target).sub(nodes[end]).sqrxy()<.01f);
    w.o=at(-30,0);
    track(w,clockMs+240);
    assert(w.focus==subject && w.marchGoal<0 && w.waveUntil==clockMs+30240);
    w.marchGoal=end;
    investigate(w,at(18,0),clockMs+300);
    assert(w.marchGoal<0);
    w.marchGoal=end;
    w.o=nodes[end];
    w.target=w.o;
    track(w,clockMs+600);
    assert(w.marchGoal<0 && w.forget<=clockMs+600);
}

void checkHandling(){
    using namespace sololoot;
    reset(T01,CAUTIOUS,0);
    client &human=add(0,0,0);
    auto &loadout=kits[0];
    loadout.slots[0]={GUN_PISTOL,8,32};
    human.state.mag[GUN_ASSAULT]=7;
    choose(0);
    assert(loadout.active==0 && loadout.doing==READY && human.state.gunselect==GUN_PISTOL);
    assert(player1->mag[GUN_PISTOL]==8 && loadout.slots[1].mag==7);
    assert(reload(0));
    cycle(1);
    assert(loadout.active==1 && loadout.doing==READY && player1->mag[GUN_ASSAULT]==7);
    assert(loadout.slots[0].mag==8 && loadout.slots[0].reserve==32);
    human.state.mag[GUN_ASSAULT]=0;
    cycle(1);
    assert(loadout.active==KNIFE_SLOT);
    cycle(-1);
    assert(loadout.active==1 && loadout.doing==RELOAD && loadout.started==clockMs);
    setClock(clockMs+2499);tick(human);
    assert(loadout.doing==RELOAD && !human.state.mag[GUN_ASSAULT]);
    setClock(clockMs+1);tick(human);
    assert(loadout.doing==READY && player1->mag[GUN_ASSAULT]==30 && player1->ammo[GUN_ASSAULT]==90);
    human.state.mag[GUN_ASSAULT]=human.state.ammo[GUN_ASSAULT]=0;
    choose(KNIFE_SLOT);choose(1);
    assert(loadout.doing==READY && !reload(0));
    loadout.grenades=1;choose(GRENADE_SLOT);loadout.fuseEnd=1000;
    choose(1);assert(loadout.active==GRENADE_SLOT);

    reset(T01,CAUTIOUS,0);add(0,0,0);
    loose.add({at(4.51f,0),sololoot::firearm(GUN_PISTOL,20,40),-2});
    sololoot::firearm item;
    assert(nearby(human,item)==-1);
    loose[0].foot=at(4.5f,0);
    assert(nearby(human,item)==-2);
    corner=true;loose[0].foot=at(-4,0);
    assert(nearby(human,item)==-1);

    for(int gun:{GUN_ASSAULT,GUN_PISTOL}){
        bloom spread;
        assert(spread.radius(0,gun,false,false,false)==0);
        spread.shot(0);
        float first=spread.radius(100,gun,false,false,false);
        spread.shot(160);
        assert(first>0 && spread.radius(200,gun,false,false,false)>first);
        assert(spread.radius(200,gun,true,false,false)>spread.radius(200,gun,true,false,true));
        assert(spread.radius(200,gun,false,true,false)>spread.radius(200,gun,true,false,false));
        assert(spread.radius(600,gun,false,false,false)==0);
        assert(spread.radius(200,GUN_SHOTGUN,true,true,false)==0);
    }
}

void checkContacts(){
    reset(T01,OBJECTIVE,0);
    add(0,1,0);
    add(2,1,1);
    auto& enemy=add(3,1,-1,TEAM_GREEN);
    for(int i=1;i<=3;i++) players.add(&bodies[i]);
    auto contact=[](physent& mover,playerent& other){
        float headspace=10,hi=100,lo=0;
        hitplayer=nullptr;
        bool blocked=plcollide(&mover,&other,headspace,hi,lo);
        assert(hitplayer==(blocked ? &other : nullptr));
        return blocked;
    };
    auto pair=[&](int a,int b,bool pass){
        for(int i:{a,b}){
            bodies[i].clientnum=i;
            bodies[i].vel=vec(0,0,0);
        }
        assert(contact(bodies[a],bodies[b])==!pass);
        assert(contact(bodies[b],bodies[a])==!pass);
    };
    pair(0,subject,true);
    pair(subject,2,true);
    pair(subject,3,false);
    // An unregistered body with the same type and slot must remain solid.
    playerent infected=body;
    assert(contact(infected,bodies[0]));
    assert(!sololoot::passThrough(-1,subject));
    enemy.life.bleedend=clockMs+1000;pair(subject,3,true);
    enemy.life.bleedend=0;pair(subject,3,false);
    enemy.life.redeployAt=clockMs+1000;pair(subject,3,true);
    enemy.life.redeployAt=0;pair(subject,3,false);
    enemy.life.eliminated=true;pair(subject,3,true);
    enemy.life.eliminated=false;enemy.outbreakextracted=true;pair(subject,3,true);
    betrayals[subject]=2;pair(0,subject,false);pair(subject,2,false);
    betrayals[subject]=0;

    reset(I01,OBJECTIVE,0);add(2,1,1);
    pair(subject,2,false);
    assert(pacts.join(subject,2,clockMs));
    pair(subject,2,true);
    body.move=1;body.yaw=90;
    setClock(660000);
    solo_director::defense.openedAt=540000;
    passAlly(bot,body,mind);
    assert(body.strafe==1 && body.move==1 && body.yaw==90);
    // A blocked sidestep leaves the direct route open. Avoid steering
    // helpers out of a revive or overriding a tactical strafe.
    corner=true;
    body.strafe=0;passAlly(bot,body,mind);assert(!body.strafe && body.move);
    corner=false;
    bot.life.intent=2;passAlly(bot,body,mind);assert(!body.strafe);
    bot.life.intent=-1;body.strafe=-1;passAlly(bot,body,mind);assert(body.strafe==-1);
    assert(pacts.hit(subject,2,clockMs,outbreak_round::DURATION_MS));
    pair(subject,2,false);
    body.strafe=0;passAlly(bot,body,mind);assert(!body.strafe);
    players.clear();
    hitplayer=nullptr;
}

void checkWalkerContacts(){
    reset(T01,OBJECTIVE,0);
    add(0,0,0);
    body.clientnum=subject;
    players.add(&body);
    // The survivor and the head of the line straddle a grid boundary.
    // The other two Walkers share its cell and must not hide the first.
    for(float y:{-2.f,-4.f,-6.f}){
        walker(0,y);
        zombie(infectedCount-1).radius=infected::BASE_RADIUS;
    }
    auto blockedBy=[](int cn, float forward, bool spawn=false){
        auto& mover=bodies[cn];
        mover.vel=vec(0,-forward,0);
        float headspace=10,hi=100,lo=0;
        hitplayer=nullptr;
        const bool blocked=collideWalkers(cn,&mover,spawn,headspace,hi,lo);
        assert(blocked==(hitplayer!=nullptr));
        return hitplayer;
    };
    for(int cn:{0,subject}){
        assert(blockedBy(cn,1)==&zombie(0));
        assert(!blockedBy(cn,-1)); // Can retreat during a swipe.
        bodies[cn].o.z+=10;
        assert(!blockedBy(cn,1));
        bodies[cn].o.z-=10;
    }
    bot.life.bleedend=clockMs+1000;
    assert(!blockedBy(subject,1));
    // A stationary body being placed must also clear the line.
    assert(blockedBy(0,0,true)==&zombie(0));
    // Death and leg-shot conversion can precede the next index refresh.
    zombie(0).kind=CRAWLER;
    assert(!blockedBy(0,1));
    zombie(0).kind=WALKER;
    zombie(0).hp=0;
    assert(!blockedBy(0,1));
    bodies[0].o.y-=2;
    assert(blockedBy(0,1)==&zombie(1));
    hitplayer=nullptr;
    players.clear();
}

void checkWalkerSpacing(){
    using namespace walker_grid;
    reset(T01,OBJECTIVE,0);
    // A follower can round a stopped attacker without cutting through it.
    walker(-4,0);walker(0,0);
    auto &follower=zombie(0), &front=zombie(1);
    for(int i=0;i<60;i++){
        const vec before=follower.o;
        vec toward=vec(origin.x+7,origin.y,follower.o.z).sub(before).normalize();
        assert(step(follower,toward,.2f,clockMs+i*25,true)==MOVED);
        assert(follower.o.dist(front.o)>=2.f && follower.o.dist(before)<=.201f);
    }
    assert(follower.o.x>front.o.x+3 && front.o.x==origin.x);

    // Index the new cell immediately. A same-frame idle step must yield
    // even when the approaching Walker's query excludes the old cell.
    reset(T01,OBJECTIVE,0);
    walker(3.9f,0);walker(6.2f,0);
    assert(step(follower,vec(1,0,0),.2f,clockMs,false)==MOVED);
    assert(step(front,vec(-1,0,0),.15f,clockMs,false)==QUEUED);
    follower.hp=0;
    assert(step(front,vec(-1,0,0),.15f,clockMs,false)==MOVED);

    // Neither shoulder is free. Wait until a side opens, then resume.
    reset(T01,OBJECTIVE,0);
    walker(0,0);walker(0,-2);walker(2,0);walker(-2,0);
    assert(step(follower,vec(0,-1,0),.2f,clockMs,true)==QUEUED);
    assert(follower.o.x==origin.x && follower.o.y==origin.y);
    zombie(2).kind=CRAWLER;
    assert(step(follower,vec(0,-1,0),.2f,clockMs+50,true)==MOVED);
    assert(follower.o.x>origin.x);

    // A clear shoulder in the crowd can still be blocked by a wall.
    reset(S06,OBJECTIVE,0);
    walker(8,0);walker(8,2);
    assert(step(follower,vec(0,1,0),.2f,clockMs,true)==MOVED);
    assert(!blocked(follower.o) && follower.o.x<origin.x+8);

    // The rear rank searches the last sighting instead of tracking live
    // movement through the leader. Once a gap opens, it can reacquire.
    reset(T01,OBJECTIVE,0);
    walker(20,0,-1);walker(16,0,-1);
    investigate(follower,at(0,6),clockMs);
    const vec last=follower.target;
    track(follower,clockMs);
    assert(follower.focus<0 && follower.target==last);
    assert(!screened(follower,at(14,0))); // still senses close threats
    assert(!screened(follower,at(0,12))); // clear past the shoulder
    front.hp=0;
    track(follower,clockMs+240);
    assert(follower.focus==subject);
}

void checkMovement(int style){
    for(bool rogue:{false,true}){
        reset(rogue?I01:T01,style,0);
        add(0,3,0);
        if(rogue){
            assert(!sololoot::teammate(subject));
            assert(pacts.join(0,subject,clockMs));
        }
        assert(sololoot::teammate(subject));
        thinkNow();
        assert(!strcmp(mind.action,"give space"));
        float yaw=(body.yaw-90)*RAD;
        assert(cosf(yaw)*body.move+sinf(yaw)*body.strafe<-.5f);
    }
    reset(T01,style,0);add(0,3,0,TEAM_GREEN);
    assert(!sololoot::teammate(subject));
    reset(T01,style,0);patient(0,3,0);
    thinkNow();assert(bot.life.intent==0 && !strcmp(mind.action,"revive"));

    walker(0,0,-1);
    auto &w=zombie(0);
    const vec start=w.o;
    wander(w,clockMs,200);
    assert(w.o.dist(start)>.4f && w.o.dist(start)<.5f && w.focus==-1 && w.forget==0);
    assert(w.clip==ANIM_RUN && w.waypoint==-1 && w.roamAgain>w.roamUntil);
    corner=true;w.o=at(-.95f,0);w.yaw=270;
    wander(w,clockMs+200,200);
    assert(!blocked(w.o) && w.clip==ANIM_IDLE && w.roamAgain>clockMs+200);
}

void checkCommitment(int style){
    using namespace solo_director;
    const int end=outbreak_round::DURATION_MS;
    auto action=[](const char* name){return !std::strcmp(mind.action,name);};
    auto start=[&](int left){
        reset(E08,style,0);
        // Align this defender's offset rally point with the eastbound lane.
        sg->outbreakexit=at(84,-6);
        setClock(end-left);
    };
    // Same pursuers, different readiness. A loaded second weapon counts,
    // a dry primary with only reserve ammunition does not.
    start(outbreak_round::PHASE_MS);crowd(3,9);
    pressure local;local.observe(body,subject);
    assert(readyForPack(bot,local));
    arm(subject,GUN_ASSAULT,0,60);assert(!readyForPack(bot,local));
    kit.slots[0]={GUN_PISTOL,12,0};assert(readyForPack(bot,local));
    bot.state.health=20;assert(!readyForPack(bot,local));
    thinkNow();assert(action("escape horde"));
    const int until=mind.retreatUntil;
    setClock(clockMs+1000);thinkNow();assert(mind.retreatUntil==until);
    setClock(until);thinkNow();
    assert(mind.fallback<0 && mind.retryRetreat>clockMs && !action("escape horde"));

    start(outbreak_round::PHASE_MS);
    assert(paceFor(bot,end-outbreak_round::PHASE_MS-1)==NO_EXIT && paceFor(bot,clockMs)==APPROACH);
    assert(paceFor(bot,end-180000)==ADVANCE && paceFor(bot,end-120000)==PRESS);
    defense.remaining=20000;
    assert(paceFor(bot,end-60000)==COMMIT && paceFor(bot,end-30000)==LAST_CALL);
    defense.remaining=60000;
    assert(paceFor(bot,end-70000)==COMMIT);
    // Advance while firing. Local crowd avoidance may choose either side.
    walker(16,0);thinkNow();
    assert(!bot.events.empty() && body.move>0 && mind.fallback<0);
    start(outbreak_round::PHASE_MS);crowd(5,16);thinkNow();
    assert(action("flank") && mind.fallback<0 && (body.strafe || body.move));
    start(60000);crowd(8,7);thinkNow();
    assert(mind.fallback<0 && (body.move || body.strafe));
    sg->outbreakexit=at(10,0);thinkNow();
    assert(action("defend") && mind.fallback<0);
    defense.remaining=0;defense.openedAt=clockMs-200;
    thinkNow();assert(action("board") && mind.fallback<0);

    // Back-and-forth movement within one cell should change the route.
    // The failed waypoint becomes available again after the detour.
    start(outbreak_round::PHASE_MS);
    int here=nearest(bot.state.o);
    mind.goal=nearest(sg->outbreakexit);
    int first=exitStep(bot,mind,here,clockMs);
    assert(first>=0 && first!=mind.goal);
    bot.state.o=at(0,2);
    assert(exitStep(bot,mind,here,clockMs+3000)==first);
    int other=exitStep(bot,mind,here,clockMs+3600);
    assert(other>=0 && other!=first && mind.avoided==first);
    bot.state.o=at(18,0);
    assert(exitStep(bot,mind,here,clockMs+9700)==first && mind.avoided<0);

    // From outside a building, a direct step east runs into its facade.
    // A recovery destination must lie along a physically clear lane.
    reset(T07,style,0);sg->outbreakexit=at(84,0);
    detourFromWall(body,mind,clockMs);
    assert(mind.detourUntil>clockMs && fabsf(mind.detour.y-origin.y)>=12);
    for(int j=1;j<=24;j++){
        vec point=vec(mind.detour).sub(body.o).mul(j/24.f).add(body.o);
        assert(!blocked(point));
    }
}

// Use the live scan, targeting, fire and movement path. A pose near the
// first candidate stays fixed while its public status changes.
void checkPvP(){
    using namespace solo_director;
    auto sighting=[](int style,int time){
        reset(E05,style,0);
        setClock(time);
        sg->outbreakexit=vec(320,504,0); // B and C remain at 06:00
        add(2,16,0,TEAM_GREEN);
    };
    // Mirroring the observer alone must preserve an ambush. Nearby
    // gunfire or a recent hit should turn the observer back to the rival.
    sighting(AGGRESSIVE,320000);body.yaw=270;thinkNow();
    assert(aimed<0);
    sighting(AGGRESSIVE,320000);body.yaw=270;hearshot(roster[2]);thinkNow();
    assert(aimed==2);
    sighting(AGGRESSIVE,320000);body.yaw=270;opponentHit(bot,roster[2],10);thinkNow();
    assert(aimed==2);
    sighting(OBJECTIVE,239999);thinkNow();
    assert(aimed<0);
    sighting(OBJECTIVE,240000);thinkNow();
    assert(aimed==2 && body.strafe);
    sighting(OBJECTIVE,360000);thinkNow();
    assert(aimed<0);
    sighting(OBJECTIVE,380000);solo_run::state.cache=4;thinkNow();
    assert(aimed==2);
    sighting(OBJECTIVE,380000);solo_run::state.cache=5;thinkNow();
    assert(aimed<0);
    sighting(OBJECTIVE,320000);rebuilding=true;thinkNow();
    assert(aimed<0);

    // Sharing a terminal matters only while the CPU can still use it.
    reset(S01,OBJECTIVE,0);setClock(320000);
    solo_run::state.hub=0;solo_run::state.recon=2;
    const vec terminal=solo_run::position(solo_run::RECON);
    auto& rival=add(2,16,0,TEAM_GREEN);
    bot.state.o=terminal;rival.state.o=vec(terminal).add(vec(16,0,0));
    assert(contestedSite(bot,rival,clockMs));
    solo_run::state.secured[solo_run::intelOwner(bot)]=true;
    assert(!contestedSite(bot,rival,clockMs));
    bot.state.o=solo_run::position(solo_run::SIREN);
    rival.state.o=vec(bot.state.o).add(vec(16,0,0));
    assert(contestedSite(bot,rival,clockMs));
    solo_run::state.ready=clockMs+5000;
    assert(!contestedSite(bot,rival,clockMs));

    // A healthy shooter moves diagonally to close a long gap, then
    // opens space at close range without turning away from the rival.
    for(int gap : {8,25}){
        reset(E05,AGGRESSIVE,0);setClock(320000);add(2,gap,0,TEAM_GREEN);thinkNow();
        assert(aimed==2 && body.strafe && body.move==(gap==8 ? -1 : 1));
        assert(fabsf(body.yaw-90)<.01f);
    }

    // A second armed rival changes the first decision even when scanned
    // last. A trusted, ready teammate can restore parity.
    sighting(AGGRESSIVE,320000);add(3,18,7,TEAM_GREEN);thinkNow();
    assert(aimed<0 && !std::strcmp(mind.action,"avoid squad"));
    sighting(AGGRESSIVE,320000);add(3,18,7,TEAM_GREEN);add(4,0,12);thinkNow();
    assert(aimed==2);
    sighting(AGGRESSIVE,320000);add(3,18,7,TEAM_GREEN);add(4,0,12);
    arm(4,GUN_KNIFE,1,0);thinkNow();
    assert(aimed<0);
    sighting(AGGRESSIVE,320000);add(3,18,7,TEAM_GREEN);add(4,0,12);
    conduct[4].death(clockMs);thinkNow();
    assert(aimed<0);
    sighting(AGGRESSIVE,320000);add(3,18,7,TEAM_GREEN);add(4,0,40);thinkNow();
    assert(aimed<0);
    sighting(AGGRESSIVE,320000);add(3,18,7,TEAM_GREEN);
    opponentHit(bot,roster[3],10);thinkNow();
    assert(aimed==3); // the attacker, even though 2 is closer
    sighting(AGGRESSIVE,320000);roster[2].life.bleedend=clockMs+5000;thinkNow();
    assert(aimed<0);
    sighting(AGGRESSIVE,320000);bot.state.health=30;thinkNow();
    assert(aimed<0);
    sighting(AGGRESSIVE,320000);walker(4,0);thinkNow();
    assert(aimed<0);
    reset(S06,AGGRESSIVE,0);setClock(320000);add(2,16,0,TEAM_GREEN);
    opponentHit(bot,roster[2],10);thinkNow();
    assert(aimed<0); // wall between us, even after being hit

    // Active contact takes priority for four seconds, squad memory for
    // one minute. A neutral encounter after expiry is safe again.
    for(int age : {59999,60000}){
        reset(S01,CAUTIOUS,0);add(2,16,0,TEAM_GREEN);
        opponentHit(bot,roster[2],10);setClock(clockMs+age);thinkNow();
        assert((aimed==2)==(age<60000));
    }
    for(int style=AGGRESSIVE;style<=OBJECTIVE;style++){
        reset(E05,style,0);scene(E05,0);seats=2;thinkNow();
        assert(aimed<0);
        reset(E05,style,0);scene(E05,0);seats=2;sg->outbreakwinners=1;thinkNow();
        assert(aimed==2 && (body.move || body.strafe));
        reset(E04,style,0);scene(E04,1);thinkNow();
        assert(aimed<0 && !std::strcmp(mind.action,"board"));
        reset(E04,style,0);scene(E04,0);thinkNow();
        assert(aimed==2 && !std::strcmp(mind.action,"board"));
    }

    // In Rogues only a pact joins survivors. Shared colors grant neither
    // support nor hostility. Breaking the pact overrides the normal truce.
    reset(I01,AGGRESSIVE,0);add(2,16,0,TEAM_RVSF);add(3,18,7,TEAM_RVSF);thinkNow();
    assert(aimed==2);
    reset(I01,AGGRESSIVE,0);add(2,16,0,TEAM_RVSF);add(3,18,7,TEAM_RVSF);
    assert(pacts.join(2,3,clockMs));thinkNow();
    assert(aimed<0);
    reset(I01,OBJECTIVE,0);add(0,16,0,TEAM_CLA);
    bot.state.o=vec(500,456,0);roster[0].state.o=vec(516,456,0);
    body.o=vec(500,456,4.5f);bodies[0].o=vec(516,456,4.5f);
    thinkNow();assert(offerSeen==subject && aimed<0);
    seats=1;setClock(480000);body.yaw=90;thinkNow();assert(offerSeen<0 && aimed==0);
    reset(I01,CAUTIOUS,0);add(0,16,0,TEAM_CLA);assert(pacts.join(subject,0,clockMs));
    thinkNow();assert(aimed<0);
    opponentHit(bot,roster[0],1);thinkNow();
    assert(aimed==0 && solopartner(subject)<0);
}

// These invariants run even when intentionally recording a new snapshot.
void checkJudgement(int style){
    using namespace solo_director;
    auto action=[](const char* expected){return std::strcmp(mind.action,expected)==0;};
    for(int swap=0;swap<2;swap++){
        reset(T04,style,0);scene(T04,swap);thinkNow();
        assert(action("revive") && bot.life.intent==(swap?2:3));
    }
    reset(T01,style,0);
    patient(2,20,0,25000);thinkNow();
    assert(mind.patient==2 && bot.life.intent<0);
    patient(3,4,0,4500);thinkNow();
    assert(mind.patient==3 && bot.life.intent==3);

    reset(T01,style,0);
    patient(2,3,0,900);patient(3,4,0,6000);
    bot.life.intent=2;roster[2].life.helper=1;roster[2].life.started=clockMs-2500;
    walker(14,0);thinkNow();
    assert(action("revive") && bot.life.intent==2);

    // A strong firing line can hold against five ordinary pursuers. The
    // same line must still break for an approaching crowd.
    reset(S01,style,0);add(2,-3,-6);add(3,-3,6);crowd(5,15);thinkNow();
    assert(mind.fallback<0 && !bot.events.empty());
    crowd(12,17);setClock(clockMs+250);thinkNow();
    assert(mind.fallback>=0);

    // Crawl with one forward input. A second threat behind the patient
    // rules out the previously clear lane. No movement through a surround.
    reset(T01,style,0);patient(subject,0,0);walker(8,0);
    crawl(bot,body,mind,clockMs);
    assert(body.move==1 && !body.strafe && mind.heading.x<-.9f);
    walker(-7,0);crawl(bot,body,mind,clockMs+200);
    assert(!body.move || fabsf(mind.heading.x)<.1f);
    walker(0,6);walker(0,-6);crawl(bot,body,mind,clockMs+400);
    assert(!body.move && !body.strafe && bot.events.empty());

    // An assigned outside helper must not pull a defender off the clock.
    reset(E01,style,0);sg->outbreakexit=origin;defense.remaining=15000;
    add(2,37,0);patient(3,40,0);
    roster[2].life.intent=3;roster[3].life.helper=2;
    thinkNow();assert(action("defend") && mind.guard<0 && mind.patient<0);
    const auto plan=planFor(bot);
    assert(rallypoint(bot,plan,clockMs,-1,false).dist(origin)>outbreak_round::BOARD_RADIUS);
    setClock(outbreak_round::DURATION_MS-3000);defense.remaining=2000;
    assert(rallypoint(bot,plan,clockMs,-1,false).dist(origin)<outbreak_round::BOARD_RADIUS);
    assert(!canboard());

    // The same two pursuers leave four seconds to finish a three-second
    // rescue. The time left to reach the seats changes the decision.
    auto boarding=[&](int left,int capacity){
        reset(E03,style,0);
        setClock(outbreak_round::DURATION_MS-left);
        defense.remaining=0;defense.openedAt=clockMs-200;seats=capacity;
        sg->outbreakexit=at(24,0);patient(0,0,4,8000);
        walker(-24,1);walker(-24,-1);
    };
    boarding(15000,2);thinkNow();
    assert(action("revive") && bot.life.intent==0 && !body.move && !body.strafe);
    boarding(5000,2);thinkNow();
    assert(action("board") && bot.life.intent<0);
    boarding(15000,1);thinkNow();
    assert(action("board") && bot.life.intent<0);
    boarding(15000,2);zombie(0).waveUntil=clockMs+6000;thinkNow();
    assert(action("board") && bot.life.intent<0);
    boarding(15000,2);roster[0].state.o=at(40,0);sg->outbreakexit=at(12,0);
    assert(!canLeaveTogether(bot,roster[0],clockMs,6400,400));

    reset(E09,style,0);scene(E09,0);thinkNow();
    assert(action("defend") && mind.fallback<0 && !mind.retreatUntil);
    reset(E06,style,0);scene(E06,0);bot.state.health=28;thinkNow();
    assert(action("escape horde") && mind.fallback>=0);
    reset(S07,style,0);scene(S07,0);thinkNow();
    assert(action("escape horde") && mind.fallback>=0 && bot.events.empty());
    vec escape=vec(nodes[mind.fallback]).sub(origin);
    assert(escape.x<0 && fabsf(escape.y)>=18);
    for(int i=0;i<infectedCount;i++)zombie(i).hp=0;
    setClock(clockMs+200);thinkNow();
    assert(mind.fallback<0 && !mind.retreatUntil);
    reset(S08,style,0);scene(S08,0);thinkNow();
    assert(action("engage") && mind.fallback<0 && !bot.events.empty());

    reset(T06,style,0);scene(T06,1);thinkNow();
    assert((mind.loot==0)==(style==OPPORTUNIST));
    reset(T08,style,0);scene(T08,0);thinkNow();
    assert(action("clear firing lane") && bot.events.empty());
    reset(T10,style,0);scene(T10,0);walker(10,8,-1);thinkNow();
    assert(mind.cover==0 && action("cover teammate"));

    reset(S05,style,0);arm(subject,GUN_KNIFE,1,0);
    sololoot::loose.add({at(5,0),sololoot::firearm(GUN_PISTOL,0,0),-2});
    sololoot::loose.add({at(8,0),sololoot::firearm(GUN_ASSAULT,30,60),-3});
    thinkNow();
    assert(action("find firearm") && mind.loot==-3);
    sololoot::loose.remove(1);setClock(clockMs+200);thinkNow();
    assert(mind.loot==-1);
}
}
#include "simulation.h"
#include "coordination.h"
#include "pressure.h"
#ifndef BLACKWOOD_SCENARIO
int main(int argc, char **argv){
    if(argc==2 && !std::strcmp(argv[1],"--pressure")){
        lab::study::run();
        return 0;
    }
    if(argc==2 && !std::strcmp(argv[1],"--coordination")){
        lab::pairs::run();
        return 0;
    }
    if(argc==2 && !std::strcmp(argv[1],"--encounters")){
        lab::runEncounters();
        return 0;
    }
    checkRoutes();
    checkCrossing();
    checkHandling();
    checkContacts();
    checkWalkerContacts();
    checkWalkerSpacing();
    checkPvP();
    for(int style=AGGRESSIVE;style<=OBJECTIVE;style++){
        checkCommitment(style);
        checkMovement(style);
        checkJudgement(style);
        checkCoordination(style);
    }
    std::cout<<"id,style,seed,variant,mode,time_ms,action,fire,aimed_at,gun_id,weapon,destination_gun,grenades,patient,revive_intent,loot,pact_offer,partner,near,chasing,retreat_ms,regroup_end_ms,goal_x,goal_y,step_x,step_y,leader,has_rifle,role,defense_ms,departure_ms,scene\n";
    for(int n=S01;n<=E10;n++){
        const std::string id(labels[n],3);
        const bool paired=std::find(argv+1,argv+argc,id)!=argv+argc;
        for(int style=AGGRESSIVE;style<=OBJECTIVE;style++){
            for(int seed=0;seed<100;seed++){
                for(int variant=0;variant<=int(paired);variant++){
                    reset(n,style,seed);
                    scene(n,variant);
                    assert((ob_browser_map::rogues ? independentPlans[subject] :
                            plans[team_base(bot.team)]).style==style);
                    thinkNow();
                    report(n,style,seed,variant);
                }
            }
        }
    }
}
#endif
