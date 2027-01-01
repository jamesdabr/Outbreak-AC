// Small grid for the production spawn filters. Trace fallback is controlled
// separately so a guessed blocker cannot pass merely by tracing the same wall.
#include <algorithm>
#include <cassert>
#include <cmath>
#include <cstdio>
#include <cstring>
using std::min;
using std::max;
using uchar = unsigned char;
using uint = unsigned int;
constexpr float RAD = 3.14159265f/180;
constexpr float NEARZERO = 0.000245f;
#define loop(v,n) for(int v=0; v<(n); ++v)
#define loopi(n) loop(i,n)
#define loopj(n) loop(j,n)
#define loopv(v) loopi((v).length())
#include "../src/geom.h"
#include "../src/outbreakteams.h"

enum { SPACE, SOLID, CORNER, SIZE=256, MAX_NODES=400, POOL=1, SLOTS=32 };
static const int ssize=SIZE;
static bool layered=false, lineOfSight=true;
struct sqr { int type, floor, ceil; } cells[SIZE][SIZE];
#define OUTBORD(x,y) ((x)<1 || (y)<1 || (x)>=SIZE-1 || (y)>=SIZE-1)
#define OUTBORDRAD(x,y,r) (OUTBORD((x)-(r),(y)-(r)) || OUTBORD((x)+(r),(y)+(r)))
#define S(x,y) (&cells[x][y])
#define SOLID(q) ((q)->type==SOLID)
struct body { vec o; int hp; } actor, camera, *camera1;
struct client { body state; bool outbreakextracted; } survivors[SLOTS+1];
struct roster {
    int count=2;
    int length() const { return count; }
    bool inrange(int i) const { return i>=0 && i<count; }
    client *operator[](int i) const { return &survivors[i]; }
} clients;
static body &zombie(int) { return actor; }
static bool outbreakfreshposition(const client *c) { return c->state.hp>0; }
static bool available(client *c) { return outbreakfreshposition(c) && !c->outbreakextracted; }
static bool safesite(int,int,float,bool) { assert(clients.length()>SLOTS); return false; }
static bool visible(const vec &,const vec &) { return lineOfSight; }
namespace sololoot {
    static void clipShot(const vec &from,vec &end) { if(!lineOfSight) end=from; }
}
static vec nodes[MAX_NODES];
static int nodecount=MAX_NODES;
static int pathstep(int node, int goal) { return node<goal ? node+1 : -1; }
#include "../src/soloroutegrid.h"
#include "../src/solospawns.h"

int main()
{
    using namespace spawn_sites;
    loopi(SIZE) loopj(SIZE) cells[i][j] = {SPACE,0,32};
    loopi(MAX_NODES) nodes[i] = vec(150,120,2);
    horde_routes::grid[25][20] = 1;
    survivors[0].state = {vec(90,120,0),100};
    survivors[1].state = {vec(18,120,0),100};
    cells[138][120].type = SOLID;
    reset();
    prepare(5000);
    assert(prepared==BATCH); // A long frame cannot force the whole pass.
    assert(hints[0][1][4]==12);
    while(prepared<nodecount) prepare(5500);
    begin();
    assert(!offer(0,1,true)); // Too close to slot 0 for the outer ring.
    assert(offer(0,0));
    assert(!offer(0,1,true)); // Cached local verdict is insufficient.
    survivors[0].state.o = vec(32,120,0);
    begin();
    assert(offer(0,1,true));
    assert(!offer(0,0)); // Still check the individual owner's maximum.
    actor = {vec(149,120,6),1}; // Adjacent grid cell, inside clearance.
    begin();
    assert(!offer(0,1,true));
    actor.o.x = 145; // Exactly five units is permitted.
    begin();
    assert(offer(0,1,true));
    camera1 = &camera;
    camera.o = vec(150,180,6);
    begin();
    assert(!offer(0,1,true));
    camera1 = nullptr;
    survivors[0].state.o = vec(150,180,0);
    begin();
    assert(!offer(0,1,true));
    assert(!offer(0,0)); // A new, unobstructed sight line.
    survivors[0].outbreakextracted = true;
    begin();
    assert(offer(0,1,true));
    cells[138][120].type = CORNER;
    begin();
    assert(!offer(0,1,true)); // A stale hint must defer to the trace.
    reset();
    clients.count=SLOTS;
    cells[138][120].type=SOLID;
    loopi(SLOTS) survivors[i]={{vec(90,120,0),100},false};
    prepare(9000);
    begin();
    assert(prepared==BATCH && offer(0,31));
    assert(!offer(0,32) && !offer(-1,0));
    survivors[31].state.o=vec(150,180,0);
    begin();
    assert(!offer(0,0)); // The last Rogue sees this site.
    survivors[31].state.o=vec(90,120,0);
    camera1=&camera;
    begin();
    assert(present.count==33 && !offer(0,0));
    camera1=nullptr;
    begin();
    assert(offer(0,0));
    clients.count++;
    assert(!offer(0,0)); // A larger roster must fall back to a full trace.
    // The bridge is indexed above an otherwise legal street spawn. Check
    // both levels even when the occupied node isn't the head of the chain.
    clients.count=2;
    layered=true;
    nodes[1]=vec(150,120,14);
    horde_routes::grid[25][20]=2;
    horde_routes::below[1]=1;
    begin();
    assert(offer(0,0)); // The solid terrain wall still blocks sight under the bridge.
    cells[138][120].type=SPACE;
    begin();
    assert(!offer(0,0)); // An exact ray overrides the old terrain hint.
    reset();
    prepare(5000);
    assert(prepared==0);
    lineOfSight=false;
    begin();
    assert(offer(0,0) && !offer(1,0));
    actor.o=vec(149,120,6);
    begin();
    assert(!offer(0,0));
    actor.o.z=18;
    begin();
    assert(offer(0,0));
    // Building the street index is bounded. A partial table must never
    // answer a ray. Exercise both axes, including the negative-side cell.
    lineOfSight=true;
    cells[137][120].type=SOLID;
    cells[150][155].floor=9;
    cells[150][130].floor=5;
    assert(rows>0 && rows<ssize);
    while(rows<ssize) prepare(5000);
    assert(!sees(-1,vec(20,120,6),vec(150,120,6)));
    assert(!sees(0,vec(150,220,6),vec(150,120,6)));
    assert(sees(0,vec(150,220,12),vec(150,120,12))); // Above the wall.
    assert(!sees(0,vec(151,145,4),vec(150,120,4))); // Mixed-height cell.
    assert(sees(0,vec(151,145,6),vec(150,120,6)));
    lineOfSight=false;
    assert(!sees(0,vec(180,135,6),vec(150,120,6))); // Still check raised hulls.
    reset();
    cells[137][120].type=SPACE;
    lineOfSight=true;
    assert(sees(0,vec(20,120,6),vec(150,120,6)));
    // A ten-unit cabin is tall enough, but its eight-unit lintel is
    // between nodes. Check the shoulder clearance on the second leg too.
    nodes[0]=vec(100,100,2);
    nodes[1]=vec(106,100,2);
    nodes[2]=vec(106,94,2);
    cells[100][100].ceil=10;
    cells[107][97].ceil=8;
    assert(headroom(0,2,2,1.f,6.f));
    assert(!headroom(0,2,2,1.65f,9.45f));
    cells[107][97].ceil=10;
    assert(headroom(0,2,2,1.65f,9.45f));
    assert(!headroom(0,2,1,1.65f,9.45f));
    assert(!headroom(2,0,2,1.65f,9.45f));
    puts("PASS cover, sight lines, occupancy, ring separation and Apex route clearance");
}
