// Start a fresh room at the point of injury. All decisions, including the
// patient's, run through the embedded server and normal movement code.
#include "../blackwood-combat/engage.cpp"

extern "C" EMSCRIPTEN_KEEPALIVE int aid_setup(int mask, unsigned seed)
{
    const int duration=downed_setup(mask);
    loopv(sg->sents) if(isitem(sg->sents[i].type))
    {
        sg->sents[i].spawned=ents[i].spawned=false;
        sg->sents[i].spawntime=0;
    }
    seedMT(seed);
    return duration;
}

extern "C" EMSCRIPTEN_KEEPALIVE int aid_actor(int id, float x, float y, int hp, int rounds)
{
    if(!downed_player(id,x,y,hp,id==2 ? 1 : 0)) return -1;
    client &c=*clients[id];
    c.life.slot=id>=3 ? id-3 : 0;
    auto &k=sololoot::kits[id];
    k=sololoot::kit();
    k.slots[1]=sololoot::firearm(GUN_ASSAULT,rounds,rounds==30 ? 60 : 0);
    sololoot::equip(c,1);
    return solo::planFor(c).style;
}

// Observe the accepted helper independently of an approach or a cover order.
// Positions are feet. Record the body's visible threats separately from the
// helper's combat decisions so that a refusal can be inspected in context.
extern "C" EMSCRIPTEN_KEEPALIVE void aid_sample(int mask)
{
    using namespace solo;
    loopv(clients) if(mask & (1<<i))
    {
        const client &c=*clients[i];
        const brain &b=minds[i];
        const playerent &d=*getclient(i);
        int count=0, targeting=0, kind=-1;
        float distance=33;
        if(c.life.bleedend)
        {
            const vec body=bodypoint(c);
            loopj(POOL)
            {
                const infected &w=zombie(j);
                if(!w.hp || w.o.squareddist(body)>32*32 || !visible(body,w.o)) continue;
                const float gap=w.o.dist(body);
                if(gap<distance) { kind=w.kind; distance=gap; }
                if(gap<=8) ++count;
                if(w.focus==i) ++targeting;
            }
        }
        const int flags=(c.life.bleedend ? 1 : 0) | (b.fallback>=0 ? 2 : 0) |
                        (sg->gamemillis<b.retryRescue ? 4 : 0) | (available(clients[i]) ? 8 : 0) |
                        (d.move || d.strafe ? 16 : 0) | (d.jumpnext ? 32 : 0);
        EM_ASM({
            Module.aidState($0,$1,$2,$3,$4,$5,$6,$7,$8,$9,$10,$11,$12,$13,$14);
        },i,c.state.o.x,c.state.o.y,flags,c.life.helper,b.patient,b.guard,
          b.unsafeBody,count,targeting,kind,distance,c.state.health,
          int(c.life.bleedend ? downed_reach(i) : 0),d.maxspeed);
    }
}
