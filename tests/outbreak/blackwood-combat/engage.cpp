// This fixture starts after deployment, with a fresh decision and rested gun.
// Leave the three human slots so every participant uses ordinary CPU logic.
#include "../blackwood-gameplay/downed.cpp"

extern "C" EMSCRIPTEN_KEEPALIVE int engage_setup(int n, int rounds, int reserve, int spare,
                                                 float x, float y, unsigned seed)
{
    if(downed_setup(((1<<n)-1)<<3)<0) return -1;
    loopv(sg->sents) if(isitem(sg->sents[i].type))
    {
        sg->sents[i].spawned=ents[i].spawned=false;
        sg->sents[i].spawntime=0;
    }
    loopi(n)
    {
        int id=3+i;
        client &c=*clients[id];
        c.life.slot=i;
        const int dx[]={0,-4,-4,-8}, dy[]={0,5,-5,0};
        if(!downed_player(id,x+dx[i],y+dy[i],100,0)) return -1;
        auto &k=sololoot::kits[id];
        k=sololoot::kit();
        if(spare) k.slots[0]=sololoot::fresh(GUN_PISTOL);
        if(rounds>=0) k.slots[1]=sololoot::firearm(GUN_ASSAULT,rounds,reserve);
        sololoot::equip(c,rounds>=0 ? 1 : sololoot::KNIFE_SLOT);
        solo::minds[id].armed=rounds>0;
    }
    if(rounds<0)
    {
        auto &drop=sololoot::loose.add();
        drop.foot=vec(x-10,y,0);
        drop.id=-(++sololoot::serial+1);
        drop.item=sololoot::fresh(GUN_ASSAULT);
    }
    seedMT(seed);
    return solo::planFor(*clients[3]).style;
}

extern "C" EMSCRIPTEN_KEEPALIVE int engage_infected(int index, int kind, float x, float y)
{
    using namespace solo;
    if(kind==WALKER) return downed_walker(index,x,y) ? index : -1;
    // Use live deployment for the Stalker so it has the real ability clocks.
    int goals[SLOTS];
    loopi(SLOTS) goals[i]=-1;
    loopi(nodecount)
    {
        if(vec(nodes[i]).sub(clients[3]->state.o).sqrxy()>95*95) continue;
        int slot=deploy(kind,i,3,sg->gamemillis,false,false,goals);
        if(slot<0) continue;
        infected &w=zombie(slot);
        w.o=vec(x,y,w.eyeheight);
        if(collide(&w,true) || fabsf(w.o.z-w.eyeheight)>.01f) return -1;
        investigate(w,clients[3]->state.o,sg->gamemillis);
        return slot;
    }
    return -1;
}

// At roundFired the server has accepted the shot but has not resolved the
// ray yet. Read the CPU's cover marker before a dead target disappears.
extern "C" EMSCRIPTEN_KEEPALIVE void engage_aim(int id)
{
    using namespace solo;
    pressure p;
    const auto &d=*getclient(id);
    p.observe(d,id);
    const auto &b=minds[id];
    const int aim=b.coverUntil>sg->gamemillis ? b.cover : -1;
    EM_ASM({ Module.aim($0,$1,$2,$3,$4,$5,$6); },
           id,aim,p.closest,p.count,aim<0 ? -1 : zombie(aim).kind,
           aim<0 ? -1 : d.o.dist(zombie(aim).o),int(b.fallback>=0));
}

// Sample live pressure and estimate encirclement from occupied quadrants
// within 12 units. This is a geometric measure, independent of AI labels.
extern "C" EMSCRIPTEN_KEEPALIVE void engage_sample(int n)
{
    using namespace solo;
    loopi(n)
    {
        const int id=3+i;
        if(!available(clients[id])) continue;
        const auto &d=*getclient(id);
        const auto &k=sololoot::kits[id];
        pressure p;
        p.observe(d,id);
        int sides=0;
        loopj(p.count)
        {
            const vec offset=vec(zombie(p.ids[j]).o).sub(d.o);
            if(offset.sqrxy()<=12*12) sides|=1<<((offset.x>=0)+2*(offset.y>=0));
        }
        EM_ASM({ Module.sample($0,$1,$2,$3,$4,$5,$6,$7,$8,$9); },
               id,d.o.x,d.o.y,p.closest,p.distance,p.chasing,sides,k.type(k.active),
               int(k.doing==sololoot::RELOAD),int(minds[id].fallback>=0));
    }
}
