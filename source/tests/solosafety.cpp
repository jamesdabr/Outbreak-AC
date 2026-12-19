#include "../src/solosafety.h"
#include <cassert>
#include <cstdio>

int main()
{
    using namespace solo_safety;
    history h;
    assert(h.level(0)==NORMAL);
    h.down(100);
    assert(h.level(20099)==CAUTIOUS && h.level(20100)==NORMAL);
    h.down(60099);
    assert(h.level(60100)==DISTRUST && h.level(120099)==NORMAL);
    h.down(120099);
    assert(h.level(120100)==CAUTIOUS);
    h.death(122000);
    assert(h.level(181999)==DISTRUST && h.level(182000)==NORMAL);
    assert(withdraw(30,0,1,2,true));
    assert(withdraw(100,50,3,1,true));
    assert(withdraw(100,50,1,1,false));
    assert(!withdraw(100,50,2,1,true));
    assert(!withdraw(20,0,0,0,false));
    for(int reverse=0; reverse<2; ++reverse)
    {
        int mask=0;
        for(int i=0; i<4; ++i)
        {
            const int hub=separateHub(i&1,i&2,reverse);
            assert(hub==(i&1 ? 3:2) || hub==(i&2 ? 1:0));
            mask |= 1<<hub;
        }
        assert(mask==15);
    }
    puts("PASS caution, distrust, self-preservation and separate supply routes");
}
