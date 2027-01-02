// Reuse the real roster, public exit, approaches, valid Walker origins and
// simulation clock from the pacing study. No precomputed combat or winners.
#include "../blackwood-gameplay/pacing.cpp"

extern "C" EMSCRIPTEN_KEEPALIVE int finale_start(int teams, int size, int rotation,
                                                int occupied, int late, unsigned seed)
{
    using namespace solo;
    if(pacing_final(teams,size,rotation)<0) return -1;
    // Frozen samples from the end of the logged round. A snapshot reveals
    // only the selected weapon. Do not create a second, unobserved gun.
    struct survivor { int hp, armour, gun, mag, reserve; };
    const survivor load[][4] = {
        {{49,0,GUN_ASSAULT,25,106},{100,0,GUN_PISTOL,16,0},{86,0,GUN_PISTOL,4,20},{100,0,GUN_KNIFE}},
        {{100,0,GUN_ASSAULT,28,60},{100,0,GUN_KNIFE},{72,25,GUN_ASSAULT,30,60},{100,25,GUN_PISTOL,18,80}},
        {{72,0,GUN_KNIFE},{100,0,GUN_PISTOL,8,40},{36,0,GUN_PISTOL,8,20},{100,0,GUN_KNIFE}}
    };
    const int styles[]={AGGRESSIVE,CAUTIOUS,OBJECTIVE};
    int count[4]={};
    loopv(clients)
    {
        client &c=*clients[i];
        if(c.life.eliminated) continue;
        const int team=team_base(c.team), member=count[team]++;
        plans[team].style=styles[team];
        playerent &d=*getclient(i);
        const survivor &s=load[team][member];
        d.health=c.state.health=s.hp;
        d.armour=c.state.armour=s.armour;
        loopj(NUMGUNS) if(j!=GUN_KNIFE) d.mag[j]=c.state.mag[j]=d.ammo[j]=c.state.ammo[j]=0;
        auto &k=sololoot::kits[i];
        k=sololoot::kit();
        minds[i].armed=s.gun!=GUN_KNIFE;
        if(minds[i].armed) k.slots[0]=sololoot::firearm(s.gun,s.mag,s.reserve);
        sololoot::equip(c,minds[i].armed ? 0 : sololoot::KNIFE_SLOT);
        // Independent teams start at different distances, never frozen in
        // place. Use a public route node to ground each staggered arrival.
        if((team==0 && occupied) || (late && team==teams-1))
        {
            const bool near=team==0;
            const vec at=near ? vec(506+8*(member%2),450+8*(member/2),0) :
                vec(sg->outbreakexit).add(vec(c.state.o).sub(sg->outbreakexit).mul(2));
            int best=-1;
            float dist=32*32;
            loopj(nodecount)
            {
                const vec &p=nodes[j];
                if(p.z!=2 || p.squareddist(at)>=dist) continue;
                bool clear=true;
                loopvk(clients) if(k!=i && !clients[k]->life.eliminated &&
                    vec(clients[k]->state.o).sub(p).sqrxy()<16) { clear=false; break; }
                if(!clear) continue;
                d.o=vec(p.x,p.y,d.eyeheight);
                if(collide(&d,true) || fabsf(d.o.z-d.eyeheight)>.01f) continue;
                dist=p.squareddist(at);
                best=j;
            }
            if(best<0) return -2;
            c.state.o=vec(nodes[best].x,nodes[best].y,0);
            d.o=vec(c.state.o).add(vec(0,0,d.eyeheight));
            d.resetinterp();
        }
        d.yaw=atan2f(456-d.o.y,512-d.o.x)/RAD+90;
        EM_ASM({ Module.roster.push([$0,$1,$2,$3,$4,$5,$6,$7,$8]); },
               i,team,c.state.o.x,c.state.o.y,s.hp,s.armour,s.gun,s.mag,s.reserve);
    }
    // A short-handed final starts during the last push, after 40s of
    // successful defense. Lock the offer using the actual surviving roster.
    if(size==2 && occupied) solo_director::defense.remaining=20000;
    seedMT(seed);
    return sg->gamemillis;
}

extern "C" EMSCRIPTEN_KEEPALIVE int finale_special(int kind)
{
    using namespace solo;
    int goals[SLOTS];
    loopi(SLOTS) goals[i]=-1;
    // Admit a single existing threat through the live deployment checks,
    // including the phase, pool, sight from all survivors and a valid route.
    // Apex orders always go through the Director and its headroom check.
    if(kind!=STALKER && kind!=SCREAMER && kind!=BRUTE) return -1;
    for(int limit=60;limit<=300;limit+=30) loopi(nodecount)
    {
        const int id=nodecount-1-i;
        const vec &p=nodes[id];
        const float d=vec(p).sub(sg->outbreakexit).sqrxy();
        if(p.z!=2 || d>limit*limit || (limit>60 && d<=(limit-30)*(limit-30))) continue;
        int owner=-1;
        float nearest=95*95;
        loopvj(clients) if(available(clients[j]) && clients[j]->state.o.squareddist(p)<nearest)
        {
            nearest=clients[j]->state.o.squareddist(p);
            owner=j;
        }
        if(owner<0) continue;
        const int slot=deploy(kind,id,owner,sg->gamemillis,false,false,goals);
        if(slot<0) continue;
        EM_ASM({Module.sites.push([$0,$1,$2,$3,$4]);},kind,slot,id,p.x,p.y);
        return slot;
    }
    return -1;
}
