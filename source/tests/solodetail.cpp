#include "../src/solodetail.h"
#include <cassert>
#include <cstdio>

int main()
{
    using namespace solo_render;
    Crowd crowd;
    crowd.observe(39,0);
    assert(!crowd.dense);
    crowd.observe(40,10);
    crowd.observe(28,500);
    assert(crowd.dense);
    crowd.observe(27,510);
    crowd.observe(27,759);
    assert(crowd.dense);
    crowd.observe(35,760); // Brief dip, restart the quiet period.
    crowd.observe(0,800);
    crowd.observe(0,1050);
    assert(!crowd.dense);

    auto check = [](float range, bool predator, bool priority, bool peripheral, bool slow, int level, int hz)
    {
        const Quality q = quality(range,predator,priority,peripheral,slow);
        assert(q.level==level && q.hz==hz);
        if(!hz) { assert(q.poseBase(7123,6980,13)==6980); return; }
        int previous = -1, changes = 0;
        for(int now=1000; now<2000; ++now)
        {
            const int phase = now-q.poseBase(now,0,13);
            assert(phase>=previous);
            changes += phase!=previous;
            previous = phase;
        }
        assert(changes==hz);
    };
    check(19.99f,false,false,true,false,0,0);
    check(20,false,false,false,false,1,30);
    check(40,false,false,false,true,1,30);
    check(50,false,false,false,false,2,15);
    check(100,false,false,false,true,3,8);
    check(31,false,false,true,true,1,24);
    check(32,false,false,true,false,2,12);
    check(64,false,false,true,false,3,8);
    check(65,false,false,true,true,3,6);
    check(160,false,true,true,true,0,0);
    check(45,true,false,true,false,0,0);
    check(80,true,false,true,false,1,30);
    check(140,true,false,true,true,2,15);
    check(180,true,true,true,false,0,0);
    puts("PASS crowd hysteresis, protected animation clocks and distance tiers");
}
