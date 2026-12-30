#include "../src/solorelations.h"
#include <cassert>
#include <cstdio>

int main()
{
    using namespace solo_relations;
    const int run = outbreak_round::PHASE_MS, exitTime = 2*run;
    encounter e;
    e.style = AGGRESSIVE;
    assert(assess(e,100,8)==PASS);
    e.contested = true;
    assert(assess(e,100,8)==SUPPLIES && assess(e,100,12)==PASS);
    e.style = OPPORTUNIST;
    assert(assess(e,run-1,8)==PASS && assess(e,run,18)==SUPPLIES);
    e.contested = false;
    assert(assess(e,run,13)==PASS);
    e.friendly = 2;
    assert(assess(e,run,13)==ENCOUNTER);
    e.opposing = 3;
    assert(assess(e,run,13)==AVOID);
    e.style = OBJECTIVE;
    e.contested = true;
    e.opposing = 2;
    assert(assess(e,run,18)==SUPPLIES);
    e.rebuilding = true;
    assert(assess(e,run,18)==PASS);
    e.rebuilding = false;
    e.vulnerable = true;
    assert(assess(e,run,18)==PASS);

    e = encounter();
    e.seats = 1;
    e.standing = 2;
    assert(assess(e,exitTime,10)==PASS);
    e.nearExit = e.inRing = true;
    assert(assess(e,run,10)==PASS);
    assert(assess(e,exitTime,10)==SEATS);
    e.downed = true;
    assert(assess(e,exitTime,10)==PASS);
    e.downed = false;
    e.seats = 2;
    assert(assess(e,exitTime,10)==PASS);
    e.standing = 4;
    assert(assess(e,exitTime,10)==PASS);
    e.friendly = 2;
    assert(assess(e,exitTime,10)==SEATS);
    e.inRing = false;
    assert(assess(e,exitTime,10)==PASS);
    e.style = OBJECTIVE;
    assert(assess(e,exitTime,10)==SEATS);

    pair attacked;
    attacked.attacked(5000);
    assert(attacked.until==65000);
    e = encounter();
    e.vulnerable = true;
    e.retaliation = true;
    assert(assess(e,6000,10)==RETALIATE);
    e.retaliation = false;
    assert(assess(e,65000,10)==PASS);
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
    e = encounter();
    e.threat = HOSTILE;
    assert(assess(e,100,22)==THREAT);
    e.threat = RUTHLESS;
    assert(assess(e,100,22)==AVOID);
    e.style = AGGRESSIVE;
    assert(assess(e,100,22)==THREAT);
    e.nearExit = true;
    e.standing = 3;
    e.seats = 2;
    assert(assess(e,exitTime,22)==SEATS);
    e.retaliation = true;
    assert(assess(e,6000,22)==RETALIATE);
    raider=reputation();
    assert(raider.level==UNKNOWN && !raider.incidents && !raider.executions);
    std::puts("PASS neutral encounters, shared supplies, escalation, limited seats and retaliation expiry");
}
