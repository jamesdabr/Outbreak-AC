#include <cassert>
#include "../src/solopacts.h"
#include "../src/soloreturn.h"

int main()
{
    using namespace solo_pacts;
    const int end = outbreak_round::DURATION_MS;
    roster r;
    assert(PLAYERS==33);
    for(int i=0;i<PLAYERS;i++) assert(r.mate(i)==-1 && r.group(i)==i);
    assert(!r.join(-1,0,0) && !r.join(0,33,0) && !r.join(0,0,0));
    assert(r.join(32,0,1));
    assert(r.group(32)==0 && r.group(0)==0 && r.mate(0)==32 && r.mate(32)==0);
    assert(!r.join(0,1,2) && !r.join(1,32,2));
    assert(!r.hit(32,32,3,end) && !r.hit(1,32,3,end) && r.mate(0)==32);
    assert(r.hit(0,32,4,end));
    assert(r.mate(0)==-1 && r.group(32)==32);
    assert(!r.hit(32,0,5,end) && !r.join(32,0,end-1));
    assert(!r.join(32,1,60002) && r.join(1,32,60003));
    assert(r.leave(32)==1 && r.leave(1)==-1 && r.mate(1)==-1);
    assert(r.join(1,0,70000));
    r.reset();
    assert(r.join(0,32,0));
    assert(solo_return::deadline(2000)==22000);
    assert(solo_return::deadline(300000)==330000);
    assert(solo_return::deadline(599999)==600000);
    assert(solo_return::deadline(600000)==0);
}
