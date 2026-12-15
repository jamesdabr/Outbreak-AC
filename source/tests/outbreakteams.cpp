#include "../src/outbreakteams.h"
#include <cassert>
#include <cstdio>

int main()
{
    int counts[OUTBREAK_TEAM_COUNT] = {0};
    for(int i = 0; i < 16; ++i)
    {
        int t = outbreak_team_pick(counts);
        assert(team_isactive(t));
        ++counts[team_base(t)];
        assert(counts[team_base(t)] <= 4);
    }
    for(int i = 0; i < 4; ++i)
    {
        assert(counts[i] == 4);
        int t = team_frombase(i);
        assert(team_base(t) == i && team_group(team_tospec(t)) == t);
        assert(team_isspect(team_tospec(t)) && !team_isactive(team_tospec(t)));
        assert(team_skinbase(t) >= 0 && team_skinbase(t) < 2);
        assert(team_allowed(t, true));
    }
    assert(outbreak_team_pick(counts) == TEAM_SPECT);
    --counts[2];
    assert(outbreak_team_pick(counts) == TEAM_GREEN);
    assert(!team_allowed(TEAM_GREEN, false) && !team_allowed(TEAM_GOLD, false));
    assert(!team_isvalid(-1) && !team_isvalid(TEAM_NUM));
    assert(!team_allowed(TEAM_ANYACTIVE, true));
    assert(team_tospec(TEAM_SPECT) == TEAM_SPECT);
    std::puts("PASS: four teams, 4-slot allocation, full lobby, released slot, spectator identities and skin bounds");
}
