// Exercise the production team admission and packet handlers with in-memory local
// clients. No sockets or server workers are started; these are simulated clients.
#define main outbreak_server_program_main
#include "../src/server.cpp"
#undef main
#include <cassert>
#include <cstdio>

static client &participant()
{
    client &c = addclient();
    c.type = ST_LOCAL;
    c.isauthed = true;
    c.isonrightmap = false; // loading members must reserve their slot
    return c;
}

int main()
{
    sg->init();
    sg->smode = GMODE_OUTBREAKTEAMS;
    assert(m_teammode && m_teamcount == 4 && m_mp(gamemode));
    assert((GMMASK__MP & GMMASK_OUTBREAKTEAMS) && (GMMASK__FFASPAWN & GMMASK_OUTBREAKTEAMS));
    assert(!(GMMASK__TEAMSPAWN & GMMASK_OUTBREAKTEAMS));
    for(int i = 0; i < 4; ++i) for(int j = 0; j < 4; ++j)
        assert(bool(isteam(team_frombase(i), team_frombase(j))) == (i == j));
    for(int i = 0; i < 16; ++i)
    {
        client &c = participant();
        assert(updateclientteam(c.clientnum, TEAM_ANYACTIVE, FTR_INFO));
        assert(team_isactive(c.team));
    }
    for(int i = 0; i < 4; ++i) assert(numteamclients()[team_frombase(i)] == 4);
    client &extra = participant();
    assert(updateclientteam(extra.clientnum, TEAM_ANYACTIVE, FTR_INFO));
    assert(extra.team == TEAM_SPECT);
    for(int i = 0; i < 4; ++i)
    {
        assert(!updateclientteam(extra.clientnum, team_frombase(i), FTR_PLAYERWISH));
        assert(!updateclientteam(extra.clientnum, team_frombase(i), FTR_SILENTFORCE));
    }
    for(int mode = MM_OPEN; mode <= MM_MATCH; ++mode)
    {
        sg->mastermode = mode;
        assert(!updateclientteam(extra.clientnum, TEAM_GREEN, FTR_PLAYERWISH));
        assert(!updateclientteam(extra.clientnum, TEAM_GOLD, FTR_SILENTFORCE));
    }
    sg->mastermode = MM_OPEN;
    assert((sendservermode(false) >> 4) == OUTBREAK_TEAM_CAPACITY);
    const int original = clients[2]->team;
    assert(!updateclientteam(2, TEAM_CLA, FTR_PLAYERWISH));
    assert(clients[2]->team == original); // failed switch retains original roster
    clients[0]->state.state = CS_DEAD;
    assert(!updateclientteam(extra.clientnum, TEAM_CLA, FTR_PLAYERWISH));
    assert(updateclientteam(0, TEAM_ANYACTIVE, FTR_INFO) && clients[0]->team == TEAM_CLA);
    assert(!refillteams(true));
    shuffleteams();
    assert(clients[2]->team == original);
    assert(!updateclientteam(extra.clientnum, -1, FTR_PLAYERWISH));
    assert(!updateclientteam(extra.clientnum, TEAM_NUM, FTR_PLAYERWISH));
    assert(updateclientteam(0, TEAM_SPECT, FTR_INFO));
    assert(updateclientteam(extra.clientnum, TEAM_CLA, FTR_PLAYERWISH));
    assert(extra.team == TEAM_CLA && numteamclients()[TEAM_CLA] == 4);
    clients[1]->type = ST_EMPTY; // a disconnect releases the RVSF slot
    assert(updateclientteam(extra.clientnum, TEAM_RVSF, FTR_PLAYERWISH));
    assert(numteamclients()[TEAM_RVSF] == 4 && numteamclients()[TEAM_CLA] == 3);
    changematchteamsize(99);
    assert(sg->matchteamsize == 4);
    // The actual packet handler must reject a fifth player, not just a UI button.
    client &wire = participant();
    packetbuf packet(32, ENET_PACKET_FLAG_RELIABLE);
    putint(packet, SV_SWITCHTEAM);
    putint(packet, TEAM_RVSF);
    ENetPacket *request = packet.finalize();
    process(request, wire.clientnum, 1);
    assert(wire.team == TEAM_SPECT && numteamclients()[TEAM_RVSF] == 4);
    // Reject new IDs in legacy modes before any two-side scoring arrays are used.
    startgame("ac_desert", GMODE_TEAMDEATHMATCH, 15, false);
    for(int i = 0; i < clients.length(); ++i)
        if(clients[i]->type != ST_EMPTY) assert(clients[i]->team == TEAM_SPECT);
    assert(!updateclientteam(wire.clientnum, TEAM_GREEN, FTR_PLAYERWISH));
    for(int i = 0; i < clients.length(); ++i) delete clients[i];
    clients.setsize(0);
    std::puts("PASS: real server admission/packet handler, 16 members, loading/dead reservations, full-team denial, admin cap, switch, disconnect, no reshuffle and legacy guard");
}
