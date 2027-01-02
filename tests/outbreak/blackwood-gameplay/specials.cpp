// Share roster, placement, equipment and quiet-room setup with the down lab.
#include "downed.cpp"

// Get the live species definition, including its size, health and initial
// behaviour, from deploy(). Stage a close encounter only after normal
// offscreen placement succeeds. The exit time admits every species. Reset
// its initial investigation to the encounter clock without advancing the room.
extern "C" EMSCRIPTEN_KEEPALIVE int specials_actor(int kind, float x, float y, int squad, unsigned seed)
{
    using namespace solo;
    if(squad)
    {
        loopi(4) clients[i]->life.slot=i;
        humanPlayers=0;
    }
    seedMT(seed);
    if(kind<0) return -1; // Matched encounter without the focal infected.
    int goals[SLOTS];
    loopi(SLOTS) goals[i]=-1;
    loopi(nodecount)
    {
        if(vec(nodes[i]).sub(clients[0]->state.o).sqrxy()>95*95) continue;
        int slot=deploy(kind,i,0,2*outbreak_round::PHASE_MS,false,false,goals);
        if(slot<0) continue;
        infected &w=zombie(slot);
        w.o=vec(x,y,w.eyeheight);
        if(collide(&w,true) || fabsf(w.o.z-w.eyeheight)>.01f) return -2;
        investigate(w,clients[0]->state.o,sg->gamemillis);
        walker_grid::dirty=true;
        return slot;
    }
    return -3;
}

// Observe the authority immediately after a tick, including committed actions
// that resolve without a damage event. Count each supporting Walker once even
// when several squad members are in range.
extern "C" EMSCRIPTEN_KEEPALIVE void specials_observe(int slot, int pack, int survivors)
{
    using namespace solo;
    int close=0, focused=0;
    loopi(pack)
    {
        const infected &w=zombie(i);
        if(!w.hp) continue;
        if(w.focus>=0) ++focused;
        loopj(survivors) if(available(clients[j]) && vec(w.o).sub(clients[j]->state.o).sqrxy()<=12*12)
        {
            ++close;
            break;
        }
    }
    EM_ASM({ Module.pack=([$0,$1]); },close,focused);
    if(slot<0) return;
    const infected &w=zombie(slot);
    const bool busy=w.strike || w.bruteState==infected::BRACE || w.bruteState==infected::RUSH;
    const int pool=slot>=WALKER_CAP ? pools[slot-WALKER_CAP].until : 0;
    EM_ASM({ Module.focal=({x:$0,y:$1,hp:$2,target:$3,busy:!!$4,pool:$5,held:$6,
                          visible:!!$7,kind:$8}); },
           w.o.x,w.o.y,w.hp,w.focus,int(busy),pool,w.held,
           int(visible(w.o,bodypoint(*clients[0]))),w.kind);
}
