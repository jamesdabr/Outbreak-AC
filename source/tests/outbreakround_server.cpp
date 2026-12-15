#define main outbreak_server_program_main
#include "../src/server.cpp"
#undef main
#include <cassert>
#include <cstdio>

static client &roundplayer(int team, const vec &pos)
{
    client &c = addclient();
    c.type = ST_LOCAL;
    c.isauthed = true;
    c.isonrightmap = true;
    c.team = team;
    c.state.state = CS_ALIVE;
    c.state.o = pos;
    c.outbreakpositionmillis = sg->gamemillis;
    return c;
}
static void tick(int at)
{
    sg->gamemillis = at;
    loopv(clients) if(clients[i]->type != ST_EMPTY) clients[i]->outbreakpositionmillis = at;
    updateoutbreakround();
}
int main()
{
    using namespace outbreak_round;
    sg->init();
    sg->smode = GMODE_OUTBREAKTEAMS;
    client &a = roundplayer(TEAM_CLA, vec(100,100,10));
    client &b = roundplayer(TEAM_GREEN, vec(200,200,10));
    resetserver("ac_desert", GMODE_OUTBREAKTEAMS, 1);
    assert(sg->gamelimit == DURATION_MS); // A one-minute map vote cannot shorten the standard.
    a.state.state = b.state.state = CS_ALIVE;
    a.state.o = vec(100,100,10); b.state.o = vec(200,200,10);
    a.outbreakpositionmillis = b.outbreakpositionmillis = 0;
    b.type = ST_TCPIP;
    assert(!setoutbreakexit(&b)); // ordinary clients cannot move the exit
    assert(checktype(SV_OUTBREAKROUND, &b) == -1); // nor forge timing/winner snapshots
    b.type = ST_LOCAL;
    assert(setoutbreakexit(&a));
    assert(sg->outbreakexitset && sg->outbreakexit.x == 100);
    tick(PHASE_MS-1); assert(!a.outbreakextracted && sg->outbreaklastphase == GATHER);
    tick(PHASE_MS); assert(!a.outbreakextracted && sg->outbreaklastphase == RUN);
    assert(!setoutbreakexit(&b)); // fixed once Gather has ended
    tick(2*PHASE_MS-1); assert(sg->outbreakwinners == 0);
    b.state.state = CS_DEAD; b.state.o = vec(100,100,10);
    tick(2*PHASE_MS);
    assert(a.outbreakextracted && !b.outbreakextracted && sg->outbreakwinners == 1);
    assert(a.state.state == CS_DEAD && canspawn(&a) == SP_SPECT);
    assert(!updateclientteam(a.clientnum, TEAM_GOLD, FTR_PLAYERWISH));
    b.state.state = CS_ALIVE; b.state.o = vec(200,200,10);
    tick(2*PHASE_MS+1); assert(sg->outbreakwinners == 1); // no repeat awards
    b.state.o = vec(100,100,10);
    tick(DURATION_MS); // arriving exactly at expiry loses
    assert(!b.outbreakextracted && sg->outbreakwinners == 1 && sg->minremain == 0 && sg->interm);
    const int life = b.state.lifesequence;
    sendspawn(&b); assert(b.state.lifesequence == life);
    b.events.add().type = GE_SUICIDE;
    processevents(); assert(b.events.empty() && b.state.state == CS_ALIVE);
    b.state.state = CS_DEAD;
    b.state.lastspawn = sg->gamemillis - 1;
    packetbuf spawn(32); putint(spawn, SV_SPAWN); putint(spawn, life); putint(spawn, GUN_PISTOL);
    process(spawn.finalize(), b.clientnum, 1);
    assert(b.state.state == CS_DEAD); // an in-flight old spawn acknowledgement cannot resurrect a loser
    packetbuf snapshot(64); putoutbreakround(snapshot, &a);
    ucharbuf state(snapshot.buf, snapshot.length());
    assert(getint(state) == SV_OUTBREAKROUND && getint(state) == PHASE_MS && getint(state) == DURATION_MS);
    assert(getint(state) == 1);
    loopi(3) getint(state);
    assert(getint(state) == 1 && getint(state) == 1 && !state.remaining());
    a.type = ST_EMPTY; tick(DURATION_MS+1); assert(sg->outbreakwinners == 1); // extracted winner may leave
    resetserver("ac_desert", GMODE_OUTBREAKTEAMS, 99);
    assert(sg->gamemillis == 0 && sg->gamelimit == DURATION_MS && sg->outbreakwinners == 0 && !sg->outbreakexitset);
    assert(!a.outbreakextracted && !b.outbreakextracted);
    sg->forceintermission = true; checkintermission();
    assert(sg->minremain > 0 && !sg->interm && !sg->forceintermission);
    setpausemode(1); assert(!sg->sispaused);
    tick(DURATION_MS); assert(sg->outbreakwinners == 0 && sg->minremain == 0); // everybody loses
    resetserver("ac_desert", GMODE_OUTBREAKTEAMS, 15);
    a.type = ST_LOCAL; a.state.state = b.state.state = CS_ALIVE;
    a.state.o = b.state.o = vec(100,100,10);
    a.outbreakpositionmillis = 0;
    assert(setoutbreakexit(&a));
    sg->gamemillis = 2*PHASE_MS;
    updateoutbreakround();
    assert(sg->outbreakwinners == 0); // stale positions from Gather cannot grant extraction
    tick(DURATION_MS-1); assert(a.outbreakextracted && b.outbreakextracted && sg->outbreakwinners == 2);
    tick(DURATION_MS); assert(sg->outbreakwinners == 2);
    loopv(clients) delete clients[i]; clients.setsize(0);
    std::puts("PASS: fixed duration, host-only exit, closed/open boundaries, zero/one/multiple winners, deadline denial, terminal gameplay, snapshot, disconnect and reset");
}
