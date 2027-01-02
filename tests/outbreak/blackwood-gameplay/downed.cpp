#pragma once
// Stage an encounter in an otherwise normal Blackwood match. Only the quiet,
// rifle and simultaneous-down fixtures start with a scripted lethal wound.
#ifndef BLACKWOOD_SCENARIO
#include "server.cpp"
#endif

extern "C" EMSCRIPTEN_KEEPALIVE int downed_setup(int mask)
{
    if(!solo::ready || clients.length()!=16 || humanPlayers!=3) return -1;
    loopv(clients) if(!(mask & (1<<i)))
    {
        if(i<humanPlayers) match_leave(i);
        else
        {
            solo_life::retire(*clients[i]);
            clients[i]->state.state=getclient(i)->state=CS_DEAD;
        }
    }
    return outbreak_round::REVIVE_MS;
}

extern "C" EMSCRIPTEN_KEEPALIVE int downed_player(int id, float x, float y, int hp, int team)
{
    client &c=*clients[id];
    playerent &d=*getclient(id);
    d.team=c.team=team_frombase(team);
    c.state.o=vec(x,y,0);
    d.o=vec(x,y,d.eyeheight);
    d.vel=vec(0,0,0);
    d.move=d.strafe=0;
    if(collide(&d,true) || fabsf(d.o.z-d.eyeheight)>.01f) return 0;
    d.resetinterp();
    c.outbreakpositionmillis=sg->gamemillis;
    d.health=c.state.health=hp;
    d.armour=c.state.armour=0;
    sololoot::kit &k=sololoot::kits[id];
    k=sololoot::kit();
    k.slots[0]=sololoot::fresh(GUN_PISTOL);
    k.slots[1]=sololoot::fresh(GUN_ASSAULT);
    sololoot::equip(c,1);
    solo::brain &b=solo::minds[id];
    b=solo::brain();
    b.sequence=d.lifesequence;
    b.armed=true;
    return solo::available(&c);
}

extern "C" EMSCRIPTEN_KEEPALIVE int downed_walker(int slot, float x, float y)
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

extern "C" EMSCRIPTEN_KEEPALIVE void downed_wound(int id)
{
    serverdamage(clients[id],NULL,clients[id]->state.health,GUN_PISTOL,false);
}

// A live, in-range helper with sight of the body is a necessary condition,
// not a guarantee of safety. Keep each helper's continuous window separate.
extern "C" EMSCRIPTEN_KEEPALIVE int downed_reach(int id)
{
    client &patient=*clients[id];
    const vec body=solo::bodypoint(patient);
    int mask=0;
    loopv(clients)
        if(canassist(*clients[i],patient) && solo::visible(getclient(i)->o,body)) mask|=1<<i;
    return mask;
}

extern "C" EMSCRIPTEN_KEEPALIVE int downed_sight(int shooter, int patient)
{
    return solo::visible(getclient(shooter)->o,solo::bodypoint(*clients[patient]));
}
