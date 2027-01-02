// Run the decision lab's moving Walker model with the server's revive loop.
// The patient is stationary. Only the time before revival or loss is scored.
#define BLACKWOOD_SCENARIO
#include "../blackwood-decisions/cases.cpp"

namespace {
using namespace lab;

void resolveAid(){
    [[maybe_unused]] bool changed=false;
    loopv(clients){
        client &t=*clients[i];
        if(!t.life.bleedend || !attackable(&t))continue;
        #include "revive.inc"
    }
}

struct RescueCase {
    const char *name;
    int helpers, gap, bleed, walkers=0, arrives=0;
    float range=0;
};
const RescueCase scenes[]={
    {"quiet",1,4,60000},
    {"doorway",1,24,60000},
    {"choice",2,14,60000},
    {"combat",1,4,60000,2,0,16},
    {"guard",2,4,60000,1,1000,12},
    {"retry",1,4,60000,1,1000,12},
    {"surrounded",1,4,60000,8,0,5},
    // A late arrival at a casualty, with time for one hold but no restart.
    {"last_chance",1,4,4200,1,0,22},
    {"too_close",1,4,4200,1,0,12}
};

// Record the observed decision and pressure at a refusal. Each condition is
// a diagnostic of the live choice, never an input to it.
const char *refusal(int id,const Command &cmd,const pressure &p,int remaining){
    const auto &b=minds[id];
    if(cmd.name=="escape horde")return "horde";
    if(b.unsafeBody==0){
        if(p.attacking>=0)return "windup";
        if(p.distance<8)return "close infected";
        return "unsafe body";
    }
    if(roster[0].life.bleedend-clockMs<=remaining)return "deadline";
    if(p.contact<=remaining+profiles[planFor(roster[id]).style].rescueMarginMs)return "contact";
    if(b.retryRescue>clockMs)return "retry delay";
    return "unassigned";
}

void runRescue(const RescueCase &s,int style,int seed){
    const std::string name=s.name;
    reset(name=="doorway"?T07:T01,style,seed);
    const int start=clockMs;
    patient(0,s.gap,0,s.bleed);
    auto &target=roster[0];
    downSince[0]=start-(outbreak_round::bleedtime(outbreak_round::phase(start))-s.bleed);
    if(s.helpers==2){
        add(2,name=="choice"?10:1,9);
        patrol[2]=route();
    }
    for(int id=1;id<=s.helpers;id++){
        arm(id,GUN_ASSAULT,30,0);
        roster[id].state.armour=0;
    }
    std::mt19937 layout(47171+seed);
    const float range=s.range+(int(layout()%21)-10)/10.f;
    study::Moving state;
    state.w.start=start;
    int seen=-1, assigned=-1, reached=-1, began=-1, completed=-1, interrupted=0, interruptAt=-1, contactAtLoss=-1;
    int conflicts=0, starts=0, jobs=0, guards=0, protection=0, blockedSteps=0, helpers=0;
    std::string outcome="bleed", firstReason, firstVeto, history, last[3];
    int abandoned=0;
    for(int ms=0;ms<=s.bleed;ms+=tick){
        setClock(start+ms);
        if(target.state.health<=0){outcome="finished";break;}
        if(ms>=s.bleed)break;
        if(ms==s.arrives && s.walkers){
            for(int k=0;k<s.walkers;k++){
                const float angle=(k-(s.walkers-1)*.5f)*2*3.14159265f/s.walkers;
                if(s.walkers==2)walker(-range, k?3:-3);
                else walker(-range*cosf(angle),range*sinf(angle));
                auto &z=zombie(k);
                z.target=z.aim=bodypoint(bot);
                z.forget=clockMs+30000;
            }
        }
        int prior=target.life.helper, owners=0, damage[8]={};
        Command orders[3];
        for(int id=1;id<=s.helpers;id++)if(standing(id)){
            auto &c=roster[id];
            auto &b=minds[id];
            const bool hadJob=b.patient==0;
            const bool wasGuard=b.guard==0;
            randomStream.seed(73831u+seed*101u+ms/tick+id*1000);
            const auto cmd=orders[id]=decision(b.shot,id);
            // coordinate() refreshes formationAt on its first scan. A horde
            // retreat can short-circuit the scan before the patient is read.
            if(seen<0 && b.formationAt>clockMs && c.state.o.dist(target.state.o)<=65)seen=ms;
            if(b.patient==0){
                if(!hadJob)++jobs;
                if(assigned<0)assigned=ms;
                helpers|=1<<id;
                ++owners;
                if(reached<0 && canassist(c,target) && visible(bodies[id].o,bodypoint(target)))reached=ms;
            }
            if(!wasGuard && b.guard==0)++guards;
            if(cmd.fire>=0){
                const auto &z=zombie(cmd.fire);
                if(z.focus!=id && (target.life.helper>=0 || b.guard==0))++protection;
                if(c.state.gunselect==GUN_ASSAULT)--c.state.mag[GUN_ASSAULT];
                if(!friendlyInLine(c,bodies[id].o,z.o)){
                    const auto &shot=c.events[0].shot;
                    // Native fire() offsets a miss. As in the pressure study,
                    // use fixed damage and omit incidental hits and conversion.
                    if(c.state.gunselect==GUN_KNIFE)damage[cmd.fire]+=50;
                    else if(fabsf(shot.to[2]-(z.o.z-.6f))<.01f)damage[cmd.fire]+=22;
                }
            }
            if(cmd.name!=last[id]){
                history+=std::to_string(ms)+"/"+std::to_string(id)+"/"+cmd.name+"|";
                last[id]=cmd.name;
            }
            if(hadJob && b.patient!=0)++abandoned;
            if((prior==id && cmd.aid!=0) || (assigned<0 && firstVeto.empty() && b.guard<0)){
                pressure p;
                p.observe(bodies[id],id);
                if(prior!=id)firstVeto=refusal(id,cmd,p,rescueMs(c,target,clockMs));
                else if(++interrupted==1){
                    interruptAt=ms;
                    contactAtLoss=p.contact;
                    firstReason=refusal(id,cmd,p,outbreak_round::REVIVE_MS-(clockMs-target.life.started));
                }
            }
        }
        if(owners>1)++conflicts;
        resolveAid();
        if(!target.life.bleedend){
            assert(prior>=0 && clockMs-target.life.started>=outbreak_round::REVIVE_MS);
            completed=ms;
            outcome="revived";
            break;
        }
        if(target.life.helper>=0 && prior!=target.life.helper){
            if(began<0)began=ms;
            ++starts;
        }
        for(int k=0;k<infectedCount;k++)if(damage[k]){
            auto &z=zombie(k);
            z.hp=max(0,z.hp-damage[k]);
            alertwalkers(z,clockMs);
        }
        for(int id=1;id<=s.helpers;id++)if(standing(id) && orders[id].aid<0){
            vec next=vec(roster[id].state.o).add(vec(orders[id].direction).mul(16*step));
            if(blocked(next))++blockedSteps;
            else locate(id,next);
        }
        walker_grid::dirty=true;
        study::advancePack(state);
        if(!standing(1) && !standing(2)){outcome="wipe";break;}
    }
    int alive=0, rescuersStanding=0, helperDamage=0;
    for(int id=1;id<=s.helpers;id++){
        helperDamage+=100-max(0,roster[id].state.health);
        if(!standing(id))continue;
        ++alive;
        if(helpers & (1<<id))++rescuersStanding;
    }
    std::cout<<"{\"case\":\""<<s.name<<"\",\"seed\":"<<seed<<",\"style\":\""<<styleName[style]
        <<"\",\"walker_range\":"<<(s.walkers?range:0)<<",\"recognized_ms\":"<<seen
        <<",\"assigned_ms\":"<<assigned<<",\"reached_ms\":"<<reached<<",\"started_ms\":"<<began
        <<",\"completed_ms\":"<<completed<<",\"assignments\":"<<jobs<<",\"starts\":"<<starts
        <<",\"jobs_dropped\":"<<abandoned<<",\"first_veto\":\""<<firstVeto<<"\""
        <<",\"interrupt_at\":"<<interruptAt<<",\"contact_ms_at_loss\":"<<contactAtLoss
        <<",\"interruptions\":"<<interrupted<<",\"first_interrupt\":\""<<firstReason<<"\",\"guards\":"<<guards
        <<",\"cover_shots\":"<<protection<<",\"conflict_ticks\":"<<conflicts<<",\"blocked_steps\":"<<blockedSteps
        <<",\"candidates\":"<<s.helpers<<",\"standing\":"<<alive<<",\"rescuers\":"<<__builtin_popcount(helpers)
        <<",\"rescuers_standing\":"<<rescuersStanding<<",\"helper_damage\":"<<helperDamage
        <<",\"outcome\":\""<<outcome<<"\",\"trace\":\""<<history<<"\"}\n";
}
}
int main(int argc,char **argv){
    if(argc<2 || argc>3)return 2;
    for(const auto &s:scenes)if(argc<3 || !strcmp(s.name,argv[2]))
        for(int profile=0;profile<4;profile++)runRescue(s,profile,std::stoi(argv[1]));
}
