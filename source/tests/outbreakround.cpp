#include "../src/outbreakround.h"
#include <cassert>
#include <cstdio>
using namespace outbreak_round;
int main()
{
#ifndef OUTBREAK_TEST_PHASE_MS
    static_assert(PHASE_MS == 300000 && DURATION_MS == 900000, "standard round must be 15 minutes");
#endif
    assert(phase(-1) == GATHER && phase(0) == GATHER);
    assert(phase(PHASE_MS-1) == GATHER && phase(PHASE_MS) == RUN);
    assert(phase(2*PHASE_MS-1) == RUN && phase(2*PHASE_MS) == EXIT);
    assert(phase(DURATION_MS-1) == EXIT && phase(DURATION_MS) == RESULTS);
    assert(phase(DURATION_MS+1000) == RESULTS);
    assert(!exit_open(0) && !exit_open(2*PHASE_MS-1));
    assert(exit_open(2*PHASE_MS) && exit_open(DURATION_MS-1) && !exit_open(DURATION_MS));
    assert(elapsed(-1) == 0 && elapsed(DURATION_MS+1) == DURATION_MS);
    assert(inside(0,0,0) && inside(4,0,2) && !inside(4.1f,0,0) && !inside(0,0,2.1f));
    assert(result(false,0)[0] == 'E');
    assert(result(true,1)[4] == 'W' && result(false,1)[4] == 'L');
    std::puts("PASS: standard 15-minute clock, all exact phase boundaries, exit window, zone and results");
}
