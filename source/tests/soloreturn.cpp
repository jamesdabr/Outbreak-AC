#include <cassert>
#include "../src/soloreturn.h"

int main()
{
    using solo_return::deadline;
    const int run = outbreak_round::PHASE_MS, exit = 2*run;
    assert(deadline(0) == 20000);
    assert(deadline(run-1) == run+19999);
    assert(deadline(run) == run+30000);
    assert(deadline(exit-30001) == exit-1);
    assert(deadline(exit-30000) == exit);
    assert(deadline(exit-1) == exit);
    assert(!deadline(exit));
    assert(!deadline(outbreak_round::DURATION_MS));
}
