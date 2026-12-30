#include "../src/soloextraction.h"
#include <cassert>
#include <cstdio>

using namespace solo_director;

int main()
{
    // Each possible two-site offer can arise from either actual exit.
    int pairs[8] = {};
    for(int actual = 0; actual < 3; ++actual) for(int alternate = 0; alternate < 2; ++alternate)
    {
        assert(visibleSites(239999,actual,alternate) == 0);
        assert(visibleSites(240000,actual,alternate) == 7);
        assert(visibleSites(359999,actual,alternate) == 7);
        int pair = visibleSites(360000,actual,alternate);
        assert(pair & (1 << actual));
        assert(pair == 3 || pair == 5 || pair == 6);
        assert(visibleSites(479999,actual,alternate) == pair);
        ++pairs[pair];
        assert(visibleSites(480000,actual,alternate) == (1 << actual));
        assert(visibleSites(719999,actual,alternate) == (1 << actual));
        assert(visibleSites(720000,actual,alternate) == 0);
    }
    assert(pairs[3] == 2 && pairs[5] == 2 && pairs[6] == 2);
    assert(visibleSites(700000,-1,0) == 0);

    defenseClock clock;
    clock.update(480000,false);
    assert(!clock.deadline() && !clock.paused());
    clock.update(490000,true);
    assert(clock.deadline() == 550000);
    clock.update(549999,true);
    assert(clock.remaining == 1 && !clock.openedAt);
    clock.update(550000,false);
    assert(clock.remaining == 1 && clock.paused() && !clock.openedAt && !clock.deadline());
    clock.update(560000,false);
    assert(clock.remaining == 1);
    clock.update(560001,false);
    assert(clock.remaining == 2);
    clock.update(565000,true);
    assert(clock.remaining == 5001 && !clock.paused());
    assert(clock.deadline() == 570001);
    clock.update(570001,true);
    assert(!clock.remaining && clock.openedAt == 570001);
    clock.update(630000,false);
    assert(!clock.remaining && !clock.paused() && clock.deadline() == 570001);

    clock = defenseClock();
    clock.update(500000,true);
    clock.update(510000,true);
    clock.update(510000,false);
    clock.update(519999,true);
    assert(clock.remaining == 50000);
    clock.update(520000,false);
    clock.update(590000,false);
    assert(clock.remaining == 60000);
    clock.update(590000,true);
    clock.update(650000,true);
    assert(clock.openedAt == 650000);
    std::puts("PASS Blackwood reveal masks, defense, pause, decay, resumption and boarding");
}
