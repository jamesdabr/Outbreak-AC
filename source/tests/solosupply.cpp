#include "../src/solosupply.h"
#include <cassert>
#include <cstdio>

int main()
{
    using namespace solo_supply;
    assert(radius(true,true,false,false,true,false)==300);
    assert(radius(false,true,false,false,true,false)==12);
    assert(radius(true,true,true,false,false,true)==65);
    assert(radius(true,true,false,true,true,true)==20);
    assert(radius(false,false,false,false,true,true)==36);
    search s;
    s.observe(4,100,0);
    s.observe(4,80,6000);
    s.observe(4,79,12999);
    assert(!s.blocked(4,12999));
    s.observe(4,81,13000);
    assert(s.target<0 && s.blocked(4,13000));
    s.observe(7,20,13500);
    assert(!s.blocked(7,13500) && s.blocked(4,27999) && !s.blocked(4,28000));
    s=search();
    assert(s.target<0 && !s.blocked(4,14000));
    puts("PASS rearm search, squad regroup, exit limits, stalled cache and new life");
}
