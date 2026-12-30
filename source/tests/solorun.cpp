#include "../src/solorun.h"
#include "../src/soloextraction.h"
#include <cassert>
#include <cstdio>

int main()
{
    using namespace solo_run;
    assert(!active(239999) && active(240000) && active(479999) && !active(480000));
    assert(!wave(269999) && wave(270000)==1 && wave(359999)==1 && !wave(deadline(1)));
    assert(!wave(374999) && wave(375000)==2 && wave(464999)==2 && !wave(deadline(2)));
    assert(deadline(0)==0 && deadline(1)==360000 && deadline(2)==465000);
    assert(!wave(480000));
    for(int exit=0; exit<3; ++exit) for(int alternate=0; alternate<2; ++alternate)
    {
        const auto mask = [&](int now, bool secured) {
            return solo_director::visibleSites(intelTime(now,secured),exit,alternate);
        };
        int publicPair = mask(360000,false);
        assert(mask(239999,true)==0 && mask(240000,false)==7);
        assert(mask(245000,true)==publicPair && mask(359999,false)==7);
        assert(mask(360000,true)==publicPair && mask(479999,true)==publicPair);
        assert(mask(480000,true)==(1<<exit) && mask(480000,false)==(1<<exit));
        int lost=abandoned(publicPair);
        assert(lost>=0 && lost!=exit && !(publicPair & (1<<lost)));
    }
    assert(abandoned(7)==-1 && abandoned(0)==-1 && abandoned(4)==-1);
    interaction use;
    use.begin(RECON,240000);
    use.begin(RECON,244999);
    assert(!use.complete(244999) && use.complete(245000));
    use.begin(SIREN,245000);
    assert(!use.complete(247999) && use.complete(248000));
    use=interaction();
    assert(!use.complete(249000));
    puts("PASS opportunity timing, cancelled holds, private intel, all six exit pairs and salvage");
}
