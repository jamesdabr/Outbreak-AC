// Reuse the real match and vertical encounter staging. Keep one CPU with
// scripted inputs, so tactics and gunfire cannot mask a failed approach.
#include "../blackwood-vertical/fixture.cpp"

extern "C" EMSCRIPTEN_KEEPALIVE int pursuit_cpu(int id, float x, float y, float z, int pair)
{
    using namespace solo;
    if(!ready || !layered || humanPlayers!=2 || clients.length()!=16) return 0;
    if(id==humanPlayers) seedMT(173);
    if(id==humanPlayers) loopv(clients) if(i<humanPlayers || i>humanPlayers+pair)
    {
        if(i<humanPlayers) match_leave(i);
        else
        {
            solo_life::retire(*clients[i]);
            clients[i]->state.state=getclient(i)->state=CS_DEAD;
        }
    }
    client &c=*clients[id];
    playerent &d=*getclient(id);
    d.o=vec(x,y,z+d.eyeheight);
    d.vel=vec(0,0,0);
    d.move=d.strafe=0;
    if(collide(&d,true) || fabsf(d.o.z-d.eyeheight-z)>.01f) return 0;
    d.resetinterp();
    c.state.o=vec(x,y,z);
    c.outbreakpositionmillis=sg->gamemillis;
    brain &b=minds[id];
    b.sequence=d.lifesequence;
    b.think=INT_MAX;
    return available(&c);
}

// Restore ordinary CPU decisions for the bridge escape encounters.
extern "C" EMSCRIPTEN_KEEPALIVE void pursuit_release()
{
    solo::minds[humanPlayers].think=0;
}

extern "C" EMSCRIPTEN_KEEPALIVE void pursuit_drive(int forward, float yaw)
{
    playerent &d=*getclient(humanPlayers);
    d.move=forward;
    d.yaw=yaw;
}

extern "C" EMSCRIPTEN_KEEPALIVE void pursuit_read(int slot, int count)
{
    using namespace solo;
    const client &cpu=*clients[humanPlayers];
    const vec &p=cpu.state.o;
    const playerent &d=*getclient(humanPlayers);
    EM_ASM({Module.frame=({cpu:[$0,$1,$2],hp:$3,actors:[],jump:$4,ground:!!$5});},
           p.x,p.y,p.z,cpu.state.health,d.lastjump,int(d.onfloor));
    solo_collision_batch batch;
    loopi(count)
    {
        const infected &w=zombie(slot+i);
        const vec &a=w.turns ? w.detour[w.turns-1] : w.aim;
        // Check static support after each tick without moving the real
        // Walker or following the aim through a wall. Ignore actors here.
        physent probe;
        probe.type=ENT_CAMERA;
        probe.radius=w.radius;
        probe.eyeheight=w.eyeheight;
        probe.aboveeye=w.aboveeye;
        probe.o=w.o;
        probe.vel=vec(0,0,0);
        const bool invalid=collide(&probe,true) || (!w.climbEnd && fabsf(probe.o.z-w.o.z)>.01f);
        EM_ASM({
            Module.frame.actors.push({p:[$0,$1,$2],focus:$3,target:[$4,$5,$6],aim:[$7,$8,$9],
                node:$10,turns:$11,retry:$12,climb:$13,swing:$14,alert:!!$15});
        },w.o.x,w.o.y,w.o.z-w.eyeheight,w.focus,w.target.x,w.target.y,w.targetFloor,
          a.x,a.y,a.z,w.waypoint,w.turns,w.retry,w.climbEnd,w.strike,int(w.forget>sg->gamemillis));
        EM_ASM({
            Object.assign(Module.frame.actors[$0],{invalid:!!$1,scan:$2,pull:$3,reach:!!$4});
        },i,int(invalid),w.think,w.climbEnd ? w.climbTo.z-w.climbFrom.z : 0,
          int(inreach(w,cpu,w.kind==APEX ? 9.f : 3.2f)));
    }
}

// Populate the rest of the pool on distinct street nodes for timing runs.
// The first group still uses the same specified positions and cue.
extern "C" EMSCRIPTEN_KEEPALIVE int pursuit_fill(int count)
{
    using namespace solo;
    solo_collision_batch batch;
    const vec &p=clients[humanPlayers]->state.o;
    for(int i=nodecount-1;i>=0 && count<WALKER_CAP;--i)
        if(nodes[i].z==2 && vec(nodes[i]).sub(p).sqrxy()>60*60 &&
           block_infected(nodes[i].x,nodes[i].y,0,count)) ++count;
    return count;
}

extern "C" EMSCRIPTEN_KEEPALIVE void pursuit_run()
{
    solo::zombie(0).hp=solo::WALKER_HP-1;
}

// The exposure check uses the human input path with a standard loaded rifle.
extern "C" EMSCRIPTEN_KEEPALIVE void pursuit_rifle()
{
    seedMT(173);
    sololoot::kits[0].slots[0]=sololoot::fresh(GUN_ASSAULT);
    sololoot::equip(*clients[0],0);
}
