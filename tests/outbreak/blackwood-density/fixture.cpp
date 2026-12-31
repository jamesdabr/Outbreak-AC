// This translation unit replaces server.cpp in the experiment only. No test
// controls or initial-position overrides are linked into the game or service.
#include "server.cpp"

extern "C" EMSCRIPTEN_KEEPALIVE int density_start(int players, int rotation, int rail)
{
    using namespace solo;
    if(!ready || clients.length()!=16 || players<4 || players>12 || players%4) return -1;
    const int start = outbreak_round::DURATION_MS-120000;
    sg->gamemillis = laststep = start;
    sg->outbreakexit = rail ? vec(704,504,0) : vec(512,456,0);
    sg->outbreakexitset = true;
    sg->outbreaknextupdate = 0;
    // Keep a whole squad per lane. Rotate the first squad's lane across
    // seeds and keep that assignment across matched cases.
    loopv(clients)
    {
        client &c = *clients[i];
        playerent &d = *getclient(i);
        if(i<4 || i>=4+players)
        {
            if(i<humanPlayers) match_leave(i);
            else
            {
                solo_life::retire(c);
                c.state.state = d.state = CS_DEAD;
            }
            continue;
        }
        if(c.state.state!=CS_ALIVE) return -2;
        const int lane = ((i/4-1+rotation)%3)-1;
        d.team = c.team = team_frombase(i/4);
        const int x = rail ? 764+lane*60 : 512+lane*54;
        c.state.o = vec(x + (i%2 ? 6 : 0),(rail ? 852 : 558) + (i%4<2 ? 0 : 6),0);
        c.outbreakpositionmillis = start;
        d.o = c.state.o;
        d.o.z += d.eyeheight;
        d.vel = vec(0,0,0);
        d.move = d.strafe = 0;
        d.yaw = d.pitch = 0;
        if(collide(&d,true)) return -3;
        d.resetinterp(); // Physics starts its next slice from newpos.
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
    return start;
}

// The initial crowd already exists when the encounter starts. Give each
// Walker the same one-time sound at the gate, never a live survivor target.
extern "C" EMSCRIPTEN_KEEPALIVE int density_walker(int id, int x, int y)
{
    using namespace solo;
    if(id<0 || id>=WALKER_CAP) return 0;
    infected &w = zombie(id);
    w.eyeheight = w.maxeyeheight = 4.5f;
    w.radius = infected::BASE_RADIUS;
    w.o = vec(x,y,w.eyeheight);
    w.vel = vec(0,0,0);
    if(w.hp || collide(&w,true)) return 0;
    w.kind = WALKER;
    w.hp = WALKER_HP;
    ++w.generation;
    walker_grid::dirty = true;
    investigate(w,sg->outbreakexit,sg->gamemillis);
    return 1;
}

extern "C" EMSCRIPTEN_KEEPALIVE void density_sample()
{
    // Sample every standing CPU at the same cadence, independent of changes
    // in its chosen action. Use the exact perception test the bot uses.
    loopv(clients) if(solo::available(clients[i]))
    {
        solo::pressure local;
        local.observe(*getclient(i),i);
        EM_ASM({ Module.onPressure($0,$1,$2); },i,local.count,local.chasing);
    }
}
