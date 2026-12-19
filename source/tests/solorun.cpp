#include "../src/solorun.h"
#include "../src/soloextraction.h"
#include <cassert>
#include <cstdio>

int main()
{
    using namespace solo_run;
    assert(!active(299999) && active(300000) && active(599999) && !active(600000));
    assert(!wave(329999) && wave(330000)==1 && wave(419999)==1 && !wave(deadline(1)));
    assert(!wave(494999) && wave(495000)==2 && wave(584999)==2 && !wave(deadline(2)));
    assert(!wave(600000));
    for(int exit=0; exit<3; ++exit) for(int alternate=0; alternate<2; ++alternate)
    {
        const auto mask = [&](int now, bool secured) {
            return solo_director::visibleSites(intelTime(now,secured),exit,alternate);
        };
        int publicPair = mask(480000,false);
        assert(mask(449999,true)==7 && mask(450000,false)==7);
        assert(mask(450000,true)==publicPair && mask(479999,false)==7);
        assert(mask(480000,true)==publicPair && mask(599999,true)==publicPair);
        assert(mask(600000,true)==(1<<exit) && mask(600000,false)==(1<<exit));
        int lost=abandoned(publicPair);
        assert(lost>=0 && lost!=exit && !(publicPair & (1<<lost)));
    }
    assert(abandoned(7)==-1 && abandoned(0)==-1 && abandoned(4)==-1);
    interaction use;
    use.begin(RECON,300000);
    use.begin(RECON,304999);
    assert(!use.complete(304999) && use.complete(305000));
    use.begin(SIREN,305000);
    assert(!use.complete(307999) && use.complete(308000));
    use=interaction();
    assert(!use.complete(309000));
    puts("PASS opportunity timing, cancelled holds, private intel, all six exit pairs and salvage");
}
