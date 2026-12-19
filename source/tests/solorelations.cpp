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
    reputation raider, defender;
    pair a,b;
    assert(raider.record(100,1,a,b,false) && raider.level==SUSPICIOUS);
    b.attacked(100);
    assert(!raider.record(110,1,a,b,false)); // Automatic fire
    assert(!defender.record(200,0,b,a,false) && defender.level==UNKNOWN);
    a.attacked(200);
    assert(!raider.record(60199,1,a,b,false));
    assert(raider.record(60200,1,a,b,false) && raider.level==HOSTILE);
    assert(raider.record(60300,1,a,b,true) && raider.level==RUTHLESS);
    assert(assess(neutral,100,22,false,false,false,false,false,false,false,HOSTILE)==THREAT);
    assert(assess(neutral,100,22,false,false,false,false,false,false,false,RUTHLESS)==AVOID);
    assert(assess(neutral,100,22,true,false,false,false,false,false,false,RUTHLESS)==THREAT);
    assert(assess(neutral,exitTime,22,false,false,false,true,true,false,false,RUTHLESS)==SEATS);
    assert(assess(attacked,6000,22,false,false,false,false,false,false,false,RUTHLESS)==RETALIATE);
    raider=reputation();
    assert(raider.level==UNKNOWN && !raider.incidents && !raider.executions);
    std::puts("PASS neutral encounters, shared supplies, escalation, limited seats and retaliation expiry");
}
