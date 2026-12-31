// Only linked into the vertical encounter harness. All movement after
// staging goes through match_tick, including ordinary survivor inputs.
#include "server.cpp"

extern "C" EMSCRIPTEN_KEEPALIVE int block_prepare(int stacked)
{
    using namespace solo;
    if(!ready || layered!=bool(stacked) || clients.length()!=16) return -1;
    for(int i=1;i<clients.length();++i)
    {
        client &c=*clients[i];
        if(i<humanPlayers) match_leave(i);
        else
        {
            solo_life::retire(c);
            c.state.state=getclient(i)->state=CS_DEAD;
        }
    }
    horde_routes::sample();
    return nodecount;
}

extern "C" EMSCRIPTEN_KEEPALIVE int block_validate(int apex)
{
    using namespace solo;
    solo_collision_batch collisions;
    infected &w=zombie(0);
    w.eyeheight=w.maxeyeheight=apex ? infected::APEX_EYE : 4.5f;
    w.aboveeye=infected::HEAD;
    w.radius=apex ? infected::APEX_RADIUS : infected::BASE_RADIUS;
    int tested=0;
    loopi(nodecount)
    {
        vec foot(nodes[i]);
        foot.z-=2;
        if(nearest(foot)!=i || horde_routes::node(nodes[i])!=i) return -1;
        for(int edge=offsets[i];edge<offsets[i+1];++edge)
        {
            int src=incoming[edge];
            w.o=nodes[src];
            w.o.z+=w.eyeheight-2;
            w.vel=vec(0,0,0);
            if(collide(&w,true) || fabsf(w.o.z-w.eyeheight+2-nodes[src].z)>.01f)
            {
                EM_ASM({console.error("Bad surface", $0,$1,$2,$3,$4,$5);},
                       src,w.o.x,w.o.y,w.o.z-w.eyeheight,nodes[src].z-2,apex);
                return -2;
            }
            vec dir=vec(nodes[i]).sub(nodes[src]);
            dir.z=0;
            const int steps=int(dir.magnitude()*4);
            dir.normalize();
            loopj(steps) if(!advance(w,dir,.25f))
            {
                EM_ASM({console.error("Blocked edge", $0,$1,$2,$3,$4,$5);},src,i,w.o.x,w.o.y,w.o.z,w.eyeheight);
                return -3;
            }
            if(fabsf(w.o.z-w.eyeheight-foot.z)>.01f) return -4;
            ++tested;
        }
    }
    return tested;
}

extern "C" EMSCRIPTEN_KEEPALIVE int block_player(float x,float y,float z)
{
    client &c=*clients[0];
    playerent &d=*getclient(0);
    d.o=vec(x,y,z+d.eyeheight);
    d.vel=vec(0,0,0);
    if(collide(&d,true) || fabsf(d.o.z-z-d.eyeheight)>.01f) return 0;
    d.resetinterp();
    c.state.o=vec(x,y,z);
    c.outbreakpositionmillis=sg->gamemillis;
    return solo::available(&c);
}

extern "C" EMSCRIPTEN_KEEPALIVE int block_infected(float x,float y,float z,int id)
{
    using namespace solo;
    if(id < -1 || id>=WALKER_CAP) return 0;
    const bool apex=id==-1;
    const int pursuer=apex ? WALKER_CAP : id;
    infected &w=zombie(pursuer);
    w.eyeheight=w.maxeyeheight=apex ? infected::APEX_EYE : 4.5f;
    w.aboveeye=infected::HEAD;
    w.radius=apex ? infected::APEX_RADIUS : infected::BASE_RADIUS;
    w.o=vec(x,y,z+w.eyeheight);
    w.vel=vec(0,0,0);
    if(collide(&w,true) || fabsf(w.o.z-z-w.eyeheight)>.01f) return 0;
    w.kind=apex ? APEX : WALKER;
    w.hp=apex ? 1200 : WALKER_HP;
    ++w.generation;
    walker_grid::dirty=true;
    return pursuer+1;
}

extern "C" EMSCRIPTEN_KEEPALIVE void block_noise(float x,float y,float z)
{
    using namespace solo;
    loopi(POOL) if(zombie(i).hp) investigate(zombie(i),vec(x,y,z),sg->gamemillis);
}

extern "C" EMSCRIPTEN_KEEPALIVE int block_focus(int slot)
{
    return slot>0 && slot<=solo::POOL ? solo::zombie(slot-1).focus : -1;
}

extern "C" EMSCRIPTEN_KEEPALIVE float block_ray(float x,float y,float z,float endZ)
{
    const vec from(x,y,z),target(x,y,endZ);
    vec end(target);
    intersectgeometry(from,end);
    sololoot::clipShot(from,end);
    if(solo::visible(from,target)!=(end.dist(target)<.15f)) return -999;
    return end.z;
}

// A gunshot and infected sight must agree about cover in both directions.
extern "C" EMSCRIPTEN_KEEPALIVE int block_sightline(float x,float y,float z,float u,float v,float h)
{
    const vec from(x,y,z),target(u,v,h);
    vec end(target);
    intersectgeometry(from,end);
    sololoot::clipShot(from,end);
    const bool open=end.dist(target)<.15f;
    return solo::visible(from,target)==open ? int(open) : -1;
}
