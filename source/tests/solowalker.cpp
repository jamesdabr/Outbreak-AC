#include "../src/solowalker.h"
#include <cassert>
#include <cstdio>

int main()
{
    using solo_walker::alarm;
    alarm near, far;
    assert(!near.hear(0, 1, 1000));
    assert(!near.hear(0, 4, 2000)); // Two hits on one victim.
    assert(!near.hear(1, 49*49, 2500));
    assert(!near.running(2500));
    assert(!far.hear(0, 49*49, 2000));
    assert(!far.hear(1, 10, 6000)); // Only the second sound reached it.
    assert(near.hear(1, 48*48, 6000));
    assert(near.running(6000) && !far.running(6000));
    assert(!near.hear(2, 1, 9000)); // Extend without restarting pursuit.
    assert(!near.hear(2, 1, 9500));
    assert(near.running(14999) && !near.running(15000));
    assert(!near.hear(3, 1, 15000)); // Previous sound too old.
    assert(near.hear(4, 1, 15001));
    near = alarm();
    assert(!near.running(15002) && !near.hear(5, 1, 15002));
    puts("PASS local Walker hearing, distinct victims, run duration and reset");
}
