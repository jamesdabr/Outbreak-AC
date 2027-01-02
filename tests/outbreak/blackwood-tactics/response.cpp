// The existing production-room fixture supplies the Walker, Stalker and
// lethal-wound setup helpers. Observe only after a real authority tick.
#include "../blackwood-combat/engage.cpp"

extern "C" EMSCRIPTEN_KEEPALIVE int response_start(int rivals, unsigned seed)
{
    using namespace solo;
    if(downed_setup((rivals ? 255 : 15)<<3)<0) return -1;
    sg->gamemillis=laststep=90000;
    sg->outbreaknextupdate=0;
    if(rivals) loopi(2) solo_director::relations[i][1-i].attacked(sg->gamemillis-10000);
    loopv(sg->sents) if(isitem(sg->sents[i].type))
    {
        sg->sents[i].spawned=ents[i].spawned=false;
        sg->sents[i].spawntime=0;
    }
    seedMT(seed);
    return sg->gamemillis;
}

extern "C" EMSCRIPTEN_KEEPALIVE int response_actor(int id, float x, float y, int hp, int armour,
                                                  int low, int delay)
{
    using namespace solo;
    const int team=(id-3)/4;
    if(!downed_player(id,x,y,hp,team)) return -1;
    client &c=*clients[id];
    playerent &d=*getclient(id);
    c.life.slot=(id-3)%4;
    d.yaw=team ? 180 : 0;
    d.pitch=0;
    d.resetinterp();
    d.armour=c.state.armour=armour;
    auto &k=sololoot::kits[id];
    k=sololoot::kit();
    k.slots[1]=sololoot::firearm(GUN_ASSAULT,low ? 3 : 30,low ? 0 : 60);
    sololoot::equip(c,1);
    minds[id].think=sg->gamemillis+delay;
    return planFor(c).style;
}

// A controlled break in contact. Remove only the staged pack, awarding no
// damage, kills or resources. The paired sustained trial retains all threats.
extern "C" EMSCRIPTEN_KEEPALIVE int response_break(int count)
{
    using namespace solo;
    int left=0;
    loopi(count) if(zombie(i).hp) { zombie(i).hp=0; ++left; }
    walker_grid::dirty=true;
    return left;
}

// Use the same pressure and ready-ally checks as the CPU. The latest goal
// is meaningful for a fallback or a route, not for a stationary shot.
extern "C" EMSCRIPTEN_KEEPALIVE void response_sample()
{
    using namespace solo;
    for(int id=3;id<7;id++)
    {
        client &c=*clients[id];
        if(!available(&c)) continue;
        const auto &b=minds[id];
        const auto &d=*getclient(id);
        pressure p;
        p.observe(d,id);
        client *leader=squadleader(c);
        int allies=0;
        loopv(clients) if(readyToCover(c,*clients[i],sg->gamemillis)) ++allies;
        int target=b.fallback>=0 ? b.fallback : b.goal;
        const vec goal=target>=0 ? nodes[target] : vec(-1,-1,0);
        const int flags=int(readyForPack(c,p)) + 2*int(b.unsafeBody>=0) +
            4*int(sololoot::kits[id].doing==sololoot::RELOAD) + 8*int(b.fallback>=0);
        EM_ASM({ Module.response($0,$1,$2,$3,$4,$5,$6,$7,$8,$9,$10,$11,$12,$13,$14,$15); },
            id,d.o.x,d.o.y,leader ? leader->clientnum : id,p.count,p.chasing,p.distance,p.contact,
            c.state.health,c.state.armour,allies,flags,goal.x,goal.y,
            p.own<0 ? -1 : zombie(p.own).kind,
            p.own<0 ? 0 : gait(zombie(p.own)).speed);
    }
}
