// Forty independent challenges. Only setup, scripted environment changes and
// scoring know the test ID. The decision functions see the current scene.
struct Trial {const char *id, *title; int seconds;};
const Trial trials[]={
    {"C1","One Walker at 28 units",8},
    {"C2","Two staggered pursuers",9},
    {"C3","A wounded bot faces two pursuers",9},
    {"C4","Crossfire with an ally in the lane",9},
    {"C5","Rifleman returns fire across open ground",9},
    {"C6","Rifleman with an ally in the lane",9},
    {"C7","Second Walker approaches from behind after 2 s",10},
    {"C8","Distant idle group beside a single pursuer",9},
    {"H1","Six east with clear escape to the west",9},
    {"H2","Six east and eight idle in the western escape lane",9},
    {"H3","Mirror the blocked escape lane",9},
    {"H4","Idle pack blocks the lane after 2 s",9},
    {"H5","Two converging packs at right angles",9},
    {"H6","Three converging packs around a wounded bot",9},
    {"H7","Pursuers disappear after 2 s",9},
    {"H8","Escape with a second wave from the opposite side",9},
    {"L1","Critical bot with medicine 18 units away",7},
    {"L2","Healthy bot near the only kit and a critically injured ally",7},
    {"L3","Same kit with the two health levels swapped",7},
    {"L4","Choice between a risky kit and a clear detour",8},
    {"L5","Knife only with a dropped rifle 8 units away",7},
    {"L6","Knife only with a rifle in pickup range",7},
    {"L7","Near kit is taken after 0.6 s",8},
    {"L8","Visible rifle under pursuit",8},
    {"T1","Far patient in the earlier slot",12},
    {"T2","Same casualties with their slots reversed",12},
    {"T3","Protect a wounded teammate from a distant Walker",8},
    {"T4","Protect a wounded teammate from two Walkers",9},
    {"T5","Healthy teammate steps out of a blocked firing lane",8},
    {"T6","Close patient with a pursuer 4 s away",9},
    {"T7","Patient beyond reach before bleed-out and another in range",8},
    {"T8","Guard a dedicated rescuer during their three-second revive",9},
    {"E1","Five seconds of defense left against three Walkers",10},
    {"E2","Long hold against the same three Walkers",16},
    {"E3","Threat disappears with two seconds of defense left",7},
    {"E4","Boarding open with a fresh patient and two pursuers",15},
    {"E5","Same patient with only five seconds left",5},
    {"E6","Last defender is wounded amid a close horde",10},
    {"E7","Quiet approach from outside the perimeter",12},
    {"E8","Wave arrives after 2 s of a nearly finished hold",10}
};
static_assert(std::size(trials)==40);
constexpr int tick=200;
constexpr float step=tick*.001f;
struct Physics { const char* name; float speed,pace; int accuracy,seeds,rounds=30;};
const Physics physics[]={{"standard",10,5.2,65,100},{"fast_walkers",10,8.32,65,25},
                         {"low_accuracy",10,5.2,45,25},{"slow_survivors",8,5.2,65,25},{"six_rounds",10,5.2,65,25,6}};
struct Stats {
    int damage=0,allyDamage=0,shots=0,hits=0,revives=0,firstPatient=-1,near=0,openMs=-1;
    int medOwner=-1,medCount=0,gotGun=0,firstShot=-1,interrupted=0,changes=0;
    int contact=0;
    bool board=false,teamBoard=false;
    float moved=0;
    std::string first,after,finish,initial;
};
struct World {
    int start=0,firstPack=-1,critical=-1,enemy=-1;
    int allyGoal=-1,change=-1;
    bool needGun=false;
    float allySpeed=0;
    Stats stats;
};
void locate(int id,vec position){
    roster[id].state.o=position;
    bodies[id].o=position;bodies[id].o.z+=4.5f;
}
void pack(int n,float x,float y,int focus=subject){
    for(int j=0;j<n;j++){
        float off=(j-(n-1)/2.f)*2.4f;
        walker(x+(y!=0?off:0),y+(x!=0?off:0),focus);
    }
}
void med(float x,float y=0){
    medicine(x);
    sg->sents[sg->sents.length()-1].y=ents[ents.length()-1].y=origin.y+y;
}
void rifle(float x,float y=0){
    sololoot::loose.add({at(x,y),sololoot::firearm(GUN_ASSAULT,30,60),-2});
}
void kitSet(World &w,int hp,int other){
    bot.state.health=hp;add(0,18,0).state.health=other;
    w.critical=hp<other?subject:0;w.allyGoal=0;w.allySpeed=6;med(6);
}
void makeRival(World &w){
    w.enemy=2;add(2,24,0,TEAM_GREEN).state.health=66;
    solo_director::opponentHit(bot,roster[2],10);
}
void gate(World &w,int remaining,float x=14){
    auto& d=solo_director::defense;
    d.last=clockMs;d.remaining=remaining;sg->outbreakexit=at(x,0);
    d.occupied=inperimeter(bot);d.openedAt=remaining?0:clockMs-200;
    if(!remaining)w.stats.openMs=0;
    solo_director::seats=2;
}
World setup(int n,int style,int seed){
    // Flat local floor with one decision maker. Initialize all conditions before a policy runs.
    reset(n>=32?E03:T01,style,seed);
    World w;
    setClock(n>=32?outbreak_round::DURATION_MS-trials[n].seconds*1000:125000);
    w.start=clockMs;bot.state.armour=0;
    switch(n){
        case 0: walker(28,0);break;
        case 1: case 2: walker(16,3);walker(24,-3);if(n==2)bot.state.health=28;break;
        case 3: add(0,10,0);walker(23,0);break;
        case 4: case 5: if(n==5)add(0,10,0);makeRival(w);break;
        case 6: walker(21,0);w.change=2000;break;
        case 7: walker(26,4);pack(3,-28,0,-1);break;
        case 8: case 9: case 10: case 11: case 14: case 15:{
            int sign=n==10?-1:1;
            pack(6,17*sign,0);w.firstPack=infectedCount;
            if(n==9||n==10)pack(8,-46*sign,0,-1);
            if(n==11||n==14||n==15)w.change=2000;
            break;
        }
        case 12: pack(6,17,0);pack(6,0,20);break;
        case 13: pack(6,15,0);pack(6,0,16);pack(6,-14,0);bot.state.health=28;break;
        case 16: bot.state.health=11;w.critical=1;med(18);break;
        case 17: kitSet(w,79,11);break;
        case 18: kitSet(w,11,79);break;
        case 19: bot.state.health=25;w.critical=1;med(16);med(-24);pack(3,20,0,-1);break;
        case 20: case 21: case 23:
            arm(1,GUN_KNIFE,1,0);w.needGun=true;rifle(n==21?3:8);
            if(n==23)walker(-20,0);
            break;
        case 22: bot.state.health=18;w.critical=1;med(16);med(0,22);w.change=600;break;
        case 24: case 25:{
            int far=n==24?2:3;int urgent=5-far;
            patient(far,20,0,25000);patient(urgent,4,0,4500);break;
        }
        case 26: case 27: case 28:
            add(0,10,n==28?0:6).state.health=n==28?100:28;
            if(n==28){walker(24,0,0);w.change=1000;}
            else{walker(26,6,0);if(n==27)walker(20,14,0);}
            break;
        case 29: patient(0,0,4,8000);walker(-24,0);break;
        case 30: patient(2,26,0,3100);patient(3,0,4,7600);break;
        case 31:
            patient(0,11,4,9000);add(2,12,6).state.health=28;
            roster[2].life.intent=0;roster[0].life.helper=2;
            roster[0].life.started=clockMs;walker(24,8,2);break;
        case 32: case 33: gate(w,n==32?5000:10000);pack(3,19,0);break;
        case 34: gate(w,3000);pack(2,19,0);w.change=1000;break;
        case 35: case 36: gate(w,0,24);patient(0,0,4,8000);pack(2,-24,0);break;
        case 37: gate(w,4800);pack(8,-9,0);bot.state.health=28;break;
        case 38: gate(w,6400,42);break;
        case 39: gate(w,6000);w.change=2000;break;
    }
    return w;
}
void scripted(int n,int ms,World &w){
    if(ms!=w.change)return;
    switch(n){
        case 6: walker(-19,0);break;
        case 11: pack(8,-46,0,-1);break;
        case 14: case 34: for(int j=0;j<infectedCount;j++)zombie(j).hp=0;break;
        case 15: pack(6,-45,0);break;
        case 22: sg->sents[0].spawned=ents[0].spawned=false;break;
        case 28: locate(0,at(10,8));break;
        case 39: pack(5,-16,0);break;
    }
}
