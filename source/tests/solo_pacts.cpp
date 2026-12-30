#include <cassert>
#include "../src/solopacts.h"
#include "../src/soloreturn.h"

int main()
{
    using namespace solo_pacts;
    const int end = outbreak_round::DURATION_MS;
    roster r;
    assert(PLAYERS==32);
    for(int i=0;i<PLAYERS;i++) assert(r.mate(i)==-1 && r.group(i)==i);
    assert(!r.join(-1,0,0) && !r.join(0,PLAYERS,0) && !r.join(0,0,0));
    const int last = PLAYERS-1;
    assert(r.join(last,0,1));
    assert(r.group(last)==0 && r.group(0)==0 && r.mate(0)==last && r.mate(last)==0);
    assert(!r.join(0,1,2) && !r.join(1,last,2));
    assert(!r.hit(last,last,3,end) && !r.hit(1,last,3,end) && r.mate(0)==last);
    assert(r.hit(0,last,4,end));
    assert(r.mate(0)==-1 && r.group(last)==last);
    assert(!r.hit(last,0,5,end) && !r.join(last,0,end-1));
    assert(!r.join(last,1,60002) && r.join(1,last,60003));
    assert(r.leave(last)==1 && r.leave(1)==-1 && r.mate(1)==-1);
    assert(r.join(1,0,70000));
    r.reset();
    assert(r.join(0,last,0));
    assert(solo_return::deadline(2000)==22000);
    assert(solo_return::deadline(239999)==259999);
    assert(solo_return::deadline(240000)==270000);
    assert(solo_return::deadline(479999)==480000);
    assert(solo_return::deadline(480000)==0);
}
