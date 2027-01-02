// Reuse the placement and Walker probes from the rescue experiments.
#include "../blackwood-gameplay/downed.cpp"

extern "C" EMSCRIPTEN_KEEPALIVE int pvp_setup(int teams, int size, int feud, unsigned seed)
{
    using namespace solo;
    if(!ready || clients.length()!=16 || size<1 || size>4 || teams<2 || teams>3) return -1;
    humanPlayers=0;
    const int now=outbreak_round::PHASE_MS+30000;
    sg->gamemillis=laststep=now;
    sg->outbreaknextupdate=0;
    // Use CPU slots 1–3, then 5–7 etc. Slot zero normally represents the
    // local player and does not store incoming damage for CPU retaliation.
    loopv(clients)
    {
        client &c=*clients[i];
        if(i%4 && i%4<=teams && i/4<size) continue;
        solo_life::retire(c);
        c.state.state=getclient(i)->state=CS_DEAD;
    }
    loopi(teams) if(feud) loopj(teams) if(i!=j)
        solo_director::relations[i+1][j+1].attacked(now-10000);
    loopv(sg->sents) if(isitem(sg->sents[i].type))
    {
        sg->sents[i].spawned=ents[i].spawned=false;
        sg->sents[i].spawntime=0;
    }
    seedMT(seed);
    return now;
}

extern "C" EMSCRIPTEN_KEEPALIVE int pvp_actor(int id, float x, float y, float yaw, int style, int gun, int delay)
{
    if(!downed_player(id,x,y,100,id%4)) return 0;
    solo::plans[id%4].style=style;
    solo::minds[id].think=sg->gamemillis+delay;
    playerent &d=*getclient(id);
    d.yaw=yaw;
    d.pitch=0;
    d.resetinterp();
    sololoot::kit &k=sololoot::kits[id];
    k=sololoot::kit();
    k.slots[0]=sololoot::fresh(gun);
    sololoot::equip(*clients[id],0);
    return 1;
}

// Observe actual movement and hard cover independently of action labels.
// No synthetic detection, damage or target requests.
extern "C" EMSCRIPTEN_KEEPALIVE void pvp_sample()
{
    loopv(clients)
    {
        client &c=*clients[i];
        if(!solo::available(&c)) continue;
        playerent &d=*getclient(i);
        int sight=0, inRange=0;
        loopvj(clients)
        {
            client &other=*clients[j];
            if(other.team==c.team || !solo::available(&other) || c.state.o.dist(other.state.o)>=49) continue;
            inRange|=1<<j;
            if(solo::visible(d.o,getclient(j)->o)) sight|=1<<j;
        }
        EM_ASM({ Module.position($0,$1,$2,$3,$4,$5); },i,d.o.x,d.o.y,d.yaw,sight,inRange);
    }
}
