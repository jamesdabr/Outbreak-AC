// Test-only encounter setup. Keep the original CPU membership, roles, and the
// actual checkpoint and routes. Stage a final with four independent approaches.
#ifndef BLACKWOOD_SCENARIO
#include "server.cpp"
#endif

extern "C" EMSCRIPTEN_KEEPALIVE void pacing_bots()
{
    humanPlayers = 0;
}

extern "C" EMSCRIPTEN_KEEPALIVE int pacing_final(int teams, int size, int rotation)
{
    using namespace solo;
    if(!ready || clients.length()!=16 || teams<1 || teams>4 || size<1 || size>4) return -1;
    const int start = outbreak_round::DURATION_MS-120000;
    sg->gamemillis = laststep = start;
    sg->outbreakexit = vec(512,456,0);
    sg->outbreakexitset = true;
    sg->outbreaknextupdate = 0;
    const int pads[][2] = {{512,558},{404,462},{512,348},{614,462}};
    int count[4] = {};
    loopv(clients)
    {
        client &c = *clients[i];
        playerent &d = *getclient(i);
        const int team = team_base(c.team);
        const int member = count[team]++;
        if(team>=teams || member>=size)
        {
            solo_life::retire(c);
            c.state.state = d.state = CS_DEAD;
            continue;
        }
        const int side = (rotation+(teams==2 ? 2*team : team))%4;
        c.state.o = vec(pads[side][0]+6*(member%2),pads[side][1]+6*(member/2),0);
        c.outbreakpositionmillis = start;
        d.o = c.state.o;
        d.o.z += d.eyeheight;
        d.vel = vec(0,0,0);
        d.move = d.strafe = 0;
        d.yaw = d.pitch = 0;
        if(collide(&d,true) || fabsf(d.o.z-d.eyeheight)>.01f) return -2;
        d.resetinterp();
        d.health = c.state.health = 100;
        d.armour = c.state.armour = 50;
        sololoot::kit &k = sololoot::kits[i];
        k = sololoot::kit();
        k.slots[0] = sololoot::fresh(GUN_PISTOL);
        k.slots[1] = sololoot::fresh(GUN_ASSAULT);
        sololoot::equip(c,1);
        minds[i] = brain();
        minds[i].sequence = d.lifesequence;
        minds[i].armed = true;
    }
    // Draw nested samples from reachable, ground-level nodes in the same
    // annulus for all player counts. No origin overlaps a survivor pad.
    loopi(nodecount)
    {
        const vec &p=nodes[i];
        const float r2=vec(p).sub(sg->outbreakexit).sqrxy();
        if(p.z==2 && r2>=12*12 && r2<=66*66) EM_ASM({ Module.origins.push($0); },i);
    }
    return start;
}

extern "C" EMSCRIPTEN_KEEPALIVE int pacing_walker(int slot, int node)
{
    using namespace solo;
    if(slot<0 || slot>=WALKER_CAP || node<0 || node>=nodecount) return 0;
    infected &w = zombie(slot);
    w.eyeheight = w.maxeyeheight = 4.5f;
    w.aboveeye = infected::HEAD;
    w.radius = infected::BASE_RADIUS;
    w.o = nodes[node];
    w.o.z = w.eyeheight;
    w.vel = vec(0,0,0);
    if(w.hp || collide(&w,true) || fabsf(w.o.z-w.eyeheight)>.01f) return 0;
    w.kind = WALKER;
    w.hp = WALKER_HP;
    ++w.generation;
    walker_grid::dirty = true;
    // A pre-existing crowd hears a single sound. Normal sensing, navigation,
    // combat and collision drive the encounter after this point.
    investigate(w,sg->outbreakexit,sg->gamemillis);
    return 1;
}
