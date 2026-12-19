#include "../src/solorelations.h"
#include <cassert>
#include <cstdio>

int main()
{
    using namespace solo_relations;
    const int run = outbreak_round::PHASE_MS, exitTime = 2*run;
    pair neutral, attacked;
    assert(assess(neutral,100,8,true,false,false,false,false,false,false)==PASS);
    assert(assess(neutral,100,8,true,false,true,false,false,false,false)==SUPPLIES);
    assert(assess(neutral,100,18,false,true,true,false,false,false,false)==PASS);
    assert(assess(neutral,run,18,false,true,true,false,false,false,false)==ENCOUNTER);
    assert(assess(neutral,run,18,false,true,true,false,false,false,true)==PASS);
    assert(assess(neutral,run,10,false,false,false,true,true,false,false)==PASS);
    assert(assess(neutral,exitTime,10,false,false,false,true,false,false,false)==PASS);
    assert(assess(neutral,exitTime,10,false,false,false,false,true,false,false)==PASS);
    assert(assess(neutral,exitTime,10,false,false,false,true,true,false,false)==SEATS);
    assert(assess(neutral,exitTime,10,true,false,true,true,true,true,false)==PASS);
    attacked.attacked(5000);
    assert(assess(attacked,64999,10,false,false,false,false,false,false,true)==RETALIATE);
    assert(assess(attacked,65000,10,false,false,false,false,false,false,true)==PASS);
    std::puts("PASS neutral encounters, shared supplies, escalation, limited seats and retaliation expiry");
}
