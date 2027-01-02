// Reuse the checkpoint, routes, equipment snapshots, live Predator deployment
// and the production embedded authority from the previous endgame study.
#include "../blackwood-combat/finale.cpp"

extern "C" EMSCRIPTEN_KEEPALIVE int deadline_setup(int teams, int rotation, int start,
                                                  int late, int wound, int dry, unsigned seed)
{
    using namespace solo;
    if(finale_start(teams,4,rotation,0,0,seed)<0) return -1;
    sg->gamemillis=laststep=start;
    int members[4]={}, patient=-1;
    loopv(clients)
    {
        client &c=*clients[i];
        if(c.life.eliminated) continue;
        const int team=team_base(c.team), member=members[team]++;
        const bool down=team==0 && member==2 && wound;
        const bool outside=down && wound==2;
        // The three approaches begin as the first point player reaches the
        // rim. Every other member is still inbound on their own flank.
        const bool point=late==2 && !team && !member;
        const bool arriving=late==2 ? !point : late && team==teams-1;
        const int side=(rotation+(team==1 ? 2 : team==2 ? 1 : 0))%4;
        const float angle=side*90*RAD;
        const vec dir(cosf(angle),sinf(angle),0);
        const int radius=outside ? 41 : point ? 30 : arriving ? (late==2 ? 90+6*(member/2) : 90) : 13+8*(member/2);
        const vec goal=vec(sg->outbreakexit).add(vec(dir).mul(radius))
            .add(vec(-dir.y,dir.x,0).mul(member%2 ? 5 : -5));
        int best=-1;
        float closest=35*35;
        playerent &d=*getclient(i);
        loopj(nodecount)
        {
            const vec &p=nodes[j];
            if(p.z!=2 || goal.squareddist(p)>=closest) continue;
            float gap=vec(p).sub(sg->outbreakexit).sqrxy();
            if(point ? gap<25*25 || gap>32*32 : arriving ? gap<70*70 : outside ? gap<36*36 || gap>47*47 : gap>31*31 || gap<8*8) continue;
            bool clear=true;
            loopk(i) if(!clients[k]->life.eliminated && vec(clients[k]->state.o).sub(p).sqrxy()<5*5)
            { clear=false; break; }
            if(!clear) continue;
            d.o=vec(p.x,p.y,d.eyeheight);
            if(collide(&d,true) || fabsf(d.o.z-d.eyeheight)>.01f) continue;
            closest=goal.squareddist(p);
            best=j;
        }
        if(best<0) return -2;
        c.outbreakpositionmillis=start;
        c.state.o=vec(nodes[best].x,nodes[best].y,0);
        d.o=vec(c.state.o).add(vec(0,0,d.eyeheight));
        d.yaw=atan2f(456-d.o.y,512-d.o.x)/RAD+90;
        d.resetinterp();
        if(down) patient=i;
        const int gun=c.state.gunselect;
        if(dry && team==0 && gun!=GUN_KNIFE)
        {
            auto &k=sololoot::kits[i];
            k.slots[0]=sololoot::firearm(gun,2,0);
            sololoot::equip(c,0);
        }
        EM_ASM({ Module.deployed.push([$0,$1,$2,$3,$4,$5,$6,$7,$8]); },
               i,team,c.state.o.x,c.state.o.y,c.state.health,c.state.armour,gun,c.state.mag[gun],c.state.ammo[gun]);
    }
    if(patient>=0)
    {
        client &c=*clients[patient];
        serverdamage(&c,NULL,c.state.health,GUN_PISTOL,false);
        if(!c.life.bleedend || inperimeter(c)!=(wound==1)) return -3;
    }
    seedMT(seed);
    return patient+1;
}

// Pre-existing crowds cannot share a pad with a survivor. Reject the site
// before touching a slot so that denser treatments use the same first bodies.
extern "C" EMSCRIPTEN_KEEPALIVE int deadline_walker(int slot, int node)
{
    using namespace solo;
    loopv(clients) if(!clients[i]->life.eliminated &&
        vec(nodes[node]).sub(clients[i]->state.o).sqrxy()<6*6) return 0;
    loopi(slot) if(vec(nodes[node]).sub(zombie(i).o).sqrxy()<4*4) return 0;
    return pacing_walker(slot,node);
}

extern "C" EMSCRIPTEN_KEEPALIVE int deadline_open(int seconds)
{
    using namespace solo_director;
    // The 90s sample includes the final 30s of RUN. Never credit a
    // defender before the reveal. All subsequent progress is live.
    if(seconds>60) return outbreak_round::phase(sg->gamemillis)==outbreak_round::RUN;
    if(!outbreak_round::exit_open(sg->gamemillis)) return 0;
    if(!seconds) sg->gamemillis-=50;
    defense.remaining=seconds ? seconds*1000 : 50;
    updateboarding();
    if(!defense.occupied) return 0;
    // A special already present during boarding must have been ordered
    // while there was a defender and the door was still shut.
    publish(outbreak_round::EXIT);
    if(!seconds)
    {
        sg->gamemillis+=50;
        updateboarding();
    }
    return canboard()==(seconds==0);
}

// Sample only the headless room. Position, real sight breaks, selected goal,
// rescue ownership and the public hold clock are never fed back to a CPU.
extern "C" EMSCRIPTEN_KEEPALIVE void deadline_sample()
{
    using namespace solo;
    loopv(clients)
    {
        client &c=*clients[i];
        if(!available(&c)) continue;
        const auto &d=*getclient(i);
        int rivals=0,sight=0;
        loopvj(clients)
        {
            if(clients[j]->team==c.team || !available(clients[j]) ||
               c.state.o.squareddist(clients[j]->state.o)>49*49) continue;
            rivals|=1<<j;
            if(visible(d.o,getclient(j)->o)) sight|=1<<j;
        }
        const brain &b=minds[i];
        const vec &goal=b.goal>=0 ? nodes[b.goal] : c.state.o;
        EM_ASM({ Module.position($0,$1,$2,$3,$4,$5,$6,$7,$8,$9,$10,$11); },
               i,c.state.o.x,c.state.o.y,sight,rivals,int(b.fallback>=0),b.patient,b.guard,
               goal.x,goal.y,solo_director::defense.remaining,int(hasrounds(c)));
    }
}
