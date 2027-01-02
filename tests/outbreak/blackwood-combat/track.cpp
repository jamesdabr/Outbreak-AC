// Inert local survivors use the same setup as the downed-player lab.
// Keep live perception, movement, attacks, hearing and collision in the server.
#include "../blackwood-gameplay/downed.cpp"

extern "C" EMSCRIPTEN_KEEPALIVE int track_stage(float x, float y, float yaw, unsigned seed, int stalker, int wave)
{
    using namespace solo;
    seedMT(seed);
    int slot=0;
    if(stalker)
    {
        int goals[SLOTS];
        loopi(SLOTS) goals[i]=-1;
        slot=-1;
        loopi(nodecount)
        {
            if(vec(nodes[i]).sub(clients[0]->state.o).sqrxy()>95*95) continue;
            slot=deploy(STALKER,i,0,sg->gamemillis,false,false,goals);
            if(slot>=0) break;
        }
        if(slot<0) return -1;
    }
    else if(!downed_walker(0,x,y)) return -2;
    infected &w=zombie(slot);
    w.o=vec(x,y,w.eyeheight);
    w.yaw=yaw;
    if(collide(&w,true) || fabsf(w.o.z-w.eyeheight)>.01f) return -3;
    // Do not carry a deployment cue into a test of unprompted sight.
    w.think=w.forget=0;
    w.target=w.aim=w.o;
    w.waveUntil=wave ? sg->gamemillis+30000 : 0;
    return slot;
}

extern "C" EMSCRIPTEN_KEEPALIVE void track_read(int slot, int count)
{
    using namespace solo;
    const infected &w=zombie(slot);
    const vec &goal=w.turns ? w.detour[w.turns-1] : w.aim;
    int mask=0;
    loopi(count) if(visible(w.o,bodypoint(*clients[i]))) mask|=1<<i;
    EM_ASM({
        Module.tracker=({x:$0,y:$1,focus:$2,seen:$3,tx:$4,ty:$5,ax:$6,ay:$7,
            node:$8,turns:$9,alert:!!$10,heard:$11,swing:!!$12,retry:$13,z:$14,people:[]});
    }, w.o.x,w.o.y,w.focus,mask,w.target.x,w.target.y,goal.x,goal.y,w.waypoint,w.turns,
       int(w.forget>sg->gamemillis),w.heardAt,int(w.strike!=0),w.retry,w.o.z-w.eyeheight);
    loopi(count)
    {
        const vec &p=clients[i]->state.o;
        EM_ASM({ Module.tracker.people.push({x:$0,y:$1,z:$2}); },p.x,p.y,p.z);
    }
}

// Put the survivor on a real nine-unit railway coach roof for one input.
// The player still leaves it by normal movement and gravity.
extern "C" EMSCRIPTEN_KEEPALIVE int track_roof(float x,float y)
{
    playerent &d=*getclient(0);
    d.o=vec(x,y,d.eyeheight+9);
    if(collide(&d,true) || fabsf(d.o.z-d.eyeheight-9)>.01f) return 0;
    clients[0]->state.o=vec(x,y,9);
    d.resetinterp();
    return 1;
}
