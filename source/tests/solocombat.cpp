#include "../src/solocombat.h"
#include <cassert>
#include <cstdio>

int main()
{
    using namespace solo_combat;
    attacker memory;
    assert(!memory.recent(0,1));
    memory.hit(0,100);
    assert(memory.recent(0,4099) && !memory.recent(0,4100));
    memory.hit(3,200);
    assert(!memory.recent(0,201) && memory.recent(3,201));
    assert(!engage(42,18,false,false,false));
    assert(engage(42,18,true,false,false));
    assert(engage(42,18,false,true,false));
    assert(!engage(42,18,true,false,true));
    assert(engage(7,18,true,false,true));
    assert(solo_combat::select(true,false,false)==SURVIVOR);
    assert(solo_combat::select(true,true,false)==SURVIVOR);
    assert(solo_combat::select(true,true,true)==INFECTED);
    assert(solo_combat::select(false,true,false)==INFECTED);
    assert(solo_combat::select(false,false,false)==NONE);
    puts("PASS direct retaliation window, boarding restraint and competing targets");
}
