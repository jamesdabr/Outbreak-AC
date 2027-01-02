// Stage a post-return search. The authority owns death, return, inventory,
// routing, movement, contact, firing, pickup transactions, swaps and reloads.
#ifndef BLACKWOOD_SCENARIO
#include "server.cpp"
#endif

extern "C" EMSCRIPTEN_KEEPALIVE int loot_setup(int count)
{
    if(!solo::ready || humanPlayers!=2 || clients.length()!=16) return -1;
    // The idle humans remain at their distant squad pad, allowing a return.
    for(int i=humanPlayers; i<clients.length(); ++i)
    {
        client &c=*clients[i];
        if(i>=humanPlayers+count)
        {
            solo_life::retire(c);
            c.state.state=getclient(i)->state=CS_DEAD;
            continue;
        }
        getclient(i)->team=c.team=clients[0]->team;
        serverdamage(&c,NULL,200,GUN_PISTOL,false);
        serverdamage(&c,NULL,200,GUN_PISTOL,false);
    }
    loopv(sg->sents) if(isitem(sg->sents[i].type))
    {
        sg->sents[i].spawned=ents[i].spawned=false;
        sg->sents[i].spawntime=0;
    }
    return solo::planFor(*clients[2]).style;
}

extern "C" EMSCRIPTEN_KEEPALIVE int loot_player(int id, float x, float y, int rounds)
{
    client &c=*clients[id];
    playerent &d=*getclient(id);
    if(!solo::available(&c) || solo::hasrounds(c)) return 0;
    c.state.o=vec(x,y,0);
    d.o=vec(x,y,d.eyeheight);
    d.vel=vec(0,0,0);
    if(collide(&d,true) || fabsf(d.o.z-d.eyeheight)>.01f) return 0;
    d.resetinterp();
    if(rounds>=0)
    {
        // These are mid-life depletion and swap trials. Start with a
        // rested weapon and a fresh decision outside the spawn delay.
        auto &b=solo::minds[id];
        b=solo::brain();
        b.sequence=d.lifesequence;
        b.spawned=sg->gamemillis;
        auto &k=sololoot::kits[id];
        k.slots[0]=sololoot::firearm(GUN_PISTOL,0);
        k.slots[1]=sololoot::firearm(GUN_ASSAULT,rounds);
        sololoot::equip(c,1);
    }
    return 1;
}

extern "C" EMSCRIPTEN_KEEPALIVE int loot_place(int x, int y, int gun, int rounds)
{
    if(rounds>=0)
    {
        auto &drop=sololoot::loose.add();
        drop.foot=vec(x,y,0);
        drop.item=sololoot::firearm(gun,rounds);
        return drop.id=-(++sololoot::serial+1);
    }
    loopv(sg->sents)
    {
        auto &item=sg->sents[i];
        if(item.spawned || solo_run::reserved(i) || sololoot::gun(ents[i])!=gun) continue;
        item.x=ents[i].x=x;
        item.y=ents[i].y=y;
        ents[i].z=1;
        item.spawned=ents[i].spawned=item.legalpickup=true;
        return i;
    }
    return -1;
}

extern "C" EMSCRIPTEN_KEEPALIVE int loot_walker(int slot, float x, float y)
{
    using namespace solo;
    if(slot<0 || slot>=WALKER_CAP) return 0;
    infected &w=zombie(slot);
    w.eyeheight=w.maxeyeheight=4.5f;
    w.aboveeye=infected::HEAD;
    w.radius=infected::BASE_RADIUS;
    w.o=vec(x,y,w.eyeheight);
    w.vel=vec(0,0,0);
    if(w.hp || collide(&w,true) || fabsf(w.o.z-w.eyeheight)>.01f) return 0;
    w.kind=WALKER;
    w.hp=WALKER_HP;
    ++w.generation;
    walker_grid::dirty=true;
    return 1;
}

// Sample the live counters. A reserve, an empty drop, or a pending swap
// alone cannot be counted as a loaded firearm.
extern "C" EMSCRIPTEN_KEEPALIVE void loot_sample(int id)
{
    client &c=*clients[id];
    const auto &b=solo::minds[id];
    const auto &k=sololoot::kits[id];
    const bool active=sololoot::available(id) && k.doing==sololoot::READY;
    const int gun=k.type(k.active);
    const int loaded=active && k.active<sololoot::KNIFE_SLOT && c.state.mag[gun]>0 ? gun : -1;
    sololoot::firearm item;
    int near=active ? sololoot::nearby(c,item) : -1;
    EM_ASM({ Module.loot($0,$1,$2,$3,$4,$5,$6,$7,$8,$9,$10,$11,$12,$13); },
        id,c.state.o.x,c.state.o.y,b.think,b.loot,b.search.skip,b.search.retry,
        loaded,k.doing,int(b.fallback>=0),near,item.mag+item.reserve,
        int(solo::hasrounds(c)),int(k.type(0)>=0)+int(k.type(1)>=0));
}
