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
        assert(visibleSites(299999,actual,alternate) == 0);
        assert(visibleSites(300000,actual,alternate) == 7);
        assert(visibleSites(479999,actual,alternate) == 7);
        int pair = visibleSites(480000,actual,alternate);
        assert(pair & (1 << actual));
        assert(pair == 3 || pair == 5 || pair == 6);
        assert(visibleSites(599999,actual,alternate) == pair);
        ++pairs[pair];
        assert(visibleSites(600000,actual,alternate) == (1 << actual));
        assert(visibleSites(899999,actual,alternate) == (1 << actual));
        assert(visibleSites(900000,actual,alternate) == 0);
    }
    assert(pairs[3] == 2 && pairs[5] == 2 && pairs[6] == 2);
    assert(visibleSites(700000,-1,0) == 0);

    defenseClock clock;
    clock.update(600000,false);
    assert(!clock.deadline() && !clock.paused());
    clock.update(610000,true);
    assert(clock.deadline() == 670000);
    clock.update(669999,true);
    assert(clock.remaining == 1 && !clock.openedAt);
    clock.update(670000,false);
    assert(clock.remaining == 1 && clock.paused() && !clock.openedAt && !clock.deadline());
    clock.update(680000,false);
    assert(clock.remaining == 1);
    clock.update(680001,false);
    assert(clock.remaining == 2);
    clock.update(685000,true);
    assert(clock.remaining == 5001 && !clock.paused());
    assert(clock.deadline() == 690001);
    clock.update(690001,true);
    assert(!clock.remaining && clock.openedAt == 690001);
    clock.update(750000,false);
    assert(!clock.remaining && !clock.paused() && clock.deadline() == 690001);

    clock = defenseClock();
    clock.update(620000,true);
    clock.update(630000,true);
    clock.update(630000,false);
    clock.update(639999,true);
    assert(clock.remaining == 50000);
    clock.update(640000,false);
    clock.update(710000,false);
    assert(clock.remaining == 60000);
    clock.update(710000,true);
    clock.update(770000,true);
    assert(clock.openedAt == 770000);
    std::puts("PASS Blackwood reveal masks, defense, pause, decay, resumption and boarding");
}
