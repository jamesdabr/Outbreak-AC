// Included inside solo, after solopressure.h. The Director samples
// thousands of candidate sites, often the same node for several survivors.
namespace spawn_sites
{
    // The shared grid checks floors and width. A tall actor can fit inside
    // a cabin but never pass through its doors. Sweep the whole body along
    // each axis-aligned edge of the same route used for pursuit.
    static bool headroom(int node, int goal, int hops, float radius, float height)
    {
        while(node!=goal && hops-- > 0)
        {
            const int next = pathstep(node,goal);
            if(next<0) return false;
            const vec &a = nodes[node], &b = nodes[next];
            const int x0 = int(min(a.x,b.x)-radius), x1 = int(max(a.x,b.x)+radius);
            const int y0 = int(min(a.y,b.y)-radius), y1 = int(max(a.y,b.y)+radius);
            if(OUTBORD(x0,y0) || OUTBORD(x1,y1)) return false;
            for(int y=y0; y<=y1; ++y) for(int x=x0; x<=x1; ++x)
            {
                const sqr *q = S(x,y);
                if(SOLID(q) || q->ceil-q->floor < height) return false;
            }
            node = next;
        }
        return node==goal;
    }

    enum { SURVIVORS = SLOTS, CAMERA = SURVIVORS };
    struct views
    {
        vec eye[SURVIVORS+1];
        int ids[SURVIVORS+1], count = 0;
        void collect()
        {
            count = 0;
            loopv(clients)
            {
                const client *c = clients[i];
                if(i >= SURVIVORS || !outbreakfreshposition(c) || c->outbreakextracted) continue;
                eye[i] = c->state.o;
                eye[i].z += 4.2f;
                ids[count++] = i;
            }
            if(camera1) { eye[CAMERA] = camera1->o; ids[count++] = CAMERA; }
        }
    };

    // Store directions to nearby cover, never a visibility decision.
    // Each of four dominant-axis directions has nine possible slopes.
    // The generated map has integral node coordinates.
    enum { SLOPES = 9, BATCH = 192 };
    static uchar hints[MAX_NODES][4][SLOPES];
    static int prepared;
    static void reset() { prepared = 0; }

    static bool wall(int x, int y, float z)
    {
        const sqr *q = S(x,y);
        return SOLID(q) || (q->type==SPACE && (q->floor>z || q->ceil<z));
    }

    // Amortize the static work over the first five seconds. Do not catch
    // up in a single frame or hold a wave while a slow client finishes.
    static void prepare(int now)
    {
        if(prepared==nodecount) return;
        const int end = min(prepared+BATCH, min(now,5000)*nodecount/5000);
        for(; prepared<end; ++prepared)
        {
            const int x = int(nodes[prepared].x), y = int(nodes[prepared].y);
            loop(side,4) loop(i,SLOPES)
            {
                uchar &hint = hints[prepared][side][i];
                hint = 0;
                for(int d=4; d<=64; d+=4)
                {
                    const int along = side&1 ? -d : d, across = (i-4)*d/4;
                    const int cx = x+(side<2 ? along : across), cy = y+(side<2 ? across : along);
                    if(OUTBORD(cx,cy)) break;
                    if(wall(cx,cy,6)) { hint=d; break; }
                }
            }
        }
    }

    // Once cover hints run out, an unobstructed street needs no full hit
    // reconstruction. Check precisely the same two cells per integer plane
    // as intersectgeometry. Delegate corners, slopes and endpoint tolerance.
    static bool street(const vec &from, const vec &to)
    {
        const vec delta=vec(to).sub(from);
        loop(axis,2)
        {
            const float start=axis ? from.y : from.x, span=axis ? delta.y : delta.x;
            if(fabsf(span)<NEARZERO) return visible(from,to);
            const int direction=span<0 ? -1 : 1;
            int plane=int(start);
            loopi(int(fabsf(span))+1)
            {
                const float t=(plane-start)/span;
                if(t>1) break;
                if(t>0)
                {
                    const int x=axis ? int(from.x+delta.x*t) : plane;
                    const int y=axis ? plane : int(from.y+delta.y*t);
                    if(OUTBORD(x,y)) return visible(from,to);
                    const float z=from.z+delta.z*t;
                    loop(k,2)
                    {
                        const sqr *q=S(x-(axis ? 0 : k),y-(axis ? k : 0));
                        if(q->type==SPACE && q->floor<=z && q->ceil>=z) continue;
                        if(!SOLID(q) && q->type!=SPACE) return visible(from,to);
                        if(fabsf(span)*(1-t)<1) return visible(from,to);
                        return false;
                    }
                }
                plane+=direction;
            }
        }
        return true;
    }

    // Probe the actual integer planes used by intersectgeometry. Leave
    // room at both ends for rounding and the 0.15 visibility tolerance.
    // A stale hint can only cause a miss and a normal trace.
    static bool probe(int node, const vec &from, const vec &to)
    {
        const vec delta = vec(to).sub(from);
        const bool y = fabsf(delta.y) > fabsf(delta.x);
        const float span = y ? delta.y : delta.x, start = y ? from.y : from.x;
        const int length = int(fabsf(span)), dir = span < 0 ? -1 : 1;
        if(length>12 && !OUTBORDRAD(from.x,from.y,1) && !OUTBORDRAD(to.x,to.y,1) && fabsf(from.z)<=127)
        {
            auto intersects = [&](int plane)
            {
                const vec pos = vec(delta).mul((plane-start)/span).add(from);
                const int cx = y ? int(pos.x) : plane, cy = y ? plane : int(pos.y);
                return !OUTBORD(cx,cy) && (wall(cx,cy,pos.z) || wall(cx-(y ? 0 : 1),cy-(y ? 1 : 0),pos.z));
            };
            if(node<prepared)
            {
                const int side = (y ? 2 : 0)+(span>0);
                const int slope = int(4.5f-4*(y ? delta.x : delta.y)/fabsf(span));
                const int d = hints[node][side][slope];
                if(d && d<=length-3 && intersects(int(y ? to.y : to.x)-dir*d)) return false;
            }
            for(int step=4; step<length-1; step+=4)
                if(intersects(int(start)+step*dir)) return false;
            return street(from,to);
        }
        return visible(from,to);
    }

    static bool sees(int node, const vec &from, const vec &to)
    {
        if(layered) return visible(from,to);
        const bool result=probe(node,from,to);
#ifdef OUTBREAK_CHECK_SPAWNS
        if(result!=visible(from,to)) fatal("Spawn sight mismatch at node %d",node);
#endif
        return result;
    }

    // Only the synchronous offer pass can share occupancy and visibility.
    // Deployment always runs safesite again with the actual body height and
    // all previously accepted actors, including those from this same wave.
    static views present;
    static signed char safety[MAX_NODES];
    static void begin()
    {
        present.collect();
        memset(safety,0,nodecount);
        // Each six-unit navigation cell can contain multiple floors. A five-unit
        // exclusion radius can only touch this cell or its eight neighbors.
        using namespace horde_routes;
        loopi(POOL) if(zombie(i).hp)
        {
            const vec &o = zombie(i).o;
            const int x = int(o.x)/STEP, y = int(o.y)/STEP;
            for(int a=max(0,x-1); a<=min(int(SIDE)-1,x+1); ++a)
                for(int b=max(0,y-1); b<=min(int(SIDE)-1,y+1); ++b)
                    for(int n=grid[a][b]-1; n>=0; n=below[n]-1)
                    {
                        if(layered && nodes[n].z!=2) continue;
                        vec point(nodes[n]);
                        point.z = 6;
                        if(o.squareddist(point)<5*5) safety[n] = -1;
                    }
        }
    }

    static bool cached(int node, int owner, bool marching)
    {
        if(clients.length()>SURVIVORS) return safesite(node,owner,6,marching);
        if(node<0 || node>=nodecount || !clients.inrange(owner) || !available(clients[owner])) return false;
        if(layered && nodes[node].z!=2) return false;
        vec point(nodes[node]);
        point.z = 6;
        if(point.dist(clients[owner]->state.o) > (marching ? 170 : 95)) return false;
        if(!safety[node])
        {
            int result = 2;
            loopi(present.count)
            {
                const int id = present.ids[i];
                if(id==CAMERA) continue;
                const float gap = present.eye[id].dist(point);
                if(gap<32) { result = -1; break; }
                if(gap<105) result = 1;
            }
            if(marching && result==1) return false;
            if(result>0 && sees(node,present.eye[owner],point)) result = -1;
            for(int i=0; result>0 && i<present.count; ++i)
                if(present.ids[i]!=owner && sees(node,present.eye[present.ids[i]],point)) result = -1;
            safety[node] = result;
        }
        return safety[node] >= (marching ? 2 : 1);
    }

    static bool offer(int node, int owner, bool marching = false)
    {
        const bool result=cached(node,owner,marching);
#ifdef OUTBREAK_CHECK_SPAWNS
        if(result!=safesite(node,owner,6,marching)) fatal("Spawn visibility mismatch at node %d for survivor %d",node,owner);
#endif
        return result;
    }
}
