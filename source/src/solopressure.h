// Blackwood's six-unit navigation grid. Build a short reverse search per
// survivor once per Director sample, never a full flood for each Walker.
namespace horde_routes
{
    struct routes
    {
        uchar hops[MAX_NODES], lane[MAX_NODES];
        int exits;
        void sample(int origin, int limit = LIMIT)
        {
            exits = 0;
            memset(hops,255,nodecount);
            hops[origin] = lane[origin] = 0;
            queue[0] = origin;
            for(int head = 0, tail = 1; head < tail; ++head)
            {
                int at = queue[head];
                if(hops[at] >= limit) continue;
                for(int j = offsets[at]; j < offsets[at+1]; ++j)
                {
                    int n = incoming[j];
                    if(hops[n] != 255) continue;
                    hops[n] = hops[at]+1;
                    queue[tail++] = n;
                    vec d = vec(nodes[n]).sub(nodes[origin]);
                    int side = fabsf(d.x) > fabsf(d.y) ? (d.x>0 ? 0 : 2) : (d.y>0 ? 1 : 3);
                    // Use the way into the fight, even if a building bends
                    // the path back toward an entirely different spawn side.
                    lane[n] = hops[n] <= 3 ? side : lane[at];
                    if(hops[n] <= 10 && d.sqrxy() >= 35*35) exits |= 1<<lane[n];
                }
            }
        }
    };
    static routes paths[SLOTS];
    static int origins[SLOTS];

    static int node(const vec &o)
    {
        // Most actors can see their nearest node. Only search for a
        // visible alternative when cover obscures that first choice.
        auto find = [&](int hidden)
        {
            int best=-1;
            float cost=12*12;
            nearby(o,2,[&](int n)
            {
                const float d=layered ? nodes[n].squareddist(o) : vec(nodes[n]).sub(o).sqrxy();
                if(n!=hidden && d<cost && (hidden<0 || visible(o,nodes[n]))) { best=n; cost=d; }
            });
            return best;
        };
        const int best=find(-1);
        return best<0 || visible(o,nodes[best]) ? best : find(best);
    }

    static void sample()
    {
        loopi(SLOTS)
        {
            origins[i] = clients.inrange(i) && available(clients[i]) ? node(bodypoint(*clients[i])) : -1;
            if(origins[i]<0) continue;
            paths[i].sample(origins[i]);
            EM_ASM({ Module.director.routes($0,$1); },i,paths[i].exits);
        }
    }

    static void report(infected &w, int id, int now)
    {
        const bool idle = w.forget <= now && !w.strike && w.held < 0;
        int owner = -1, length = 999, lane = -1;
        bool pressing = false, inbound = false;
        if(ready && common(w.kind))
        {
            int here = -2;
            loopi(SLOTS)
            {
                if(origins[i]<0) continue;
                const vec &foot = clients[i]->state.o;
                float gap = vec(w.o).sub(foot).sqrxy();
                if(gap > 84*84) continue;
                if(here==-2) here=node(w.o);
                const bool focused = w.focus == i && !idle && (w.strike || w.stalledUntil<=now);
                const bool closing = !idle && w.lurkUntil <= now && w.stalledUntil<=now &&
                    vec(w.target).sub(foot).sqrxy() <= 16*16;
                int route = here<0 ? 999 : paths[i].hops[here]*STEP +
                    int(sqrtf(vec(nodes[here]).sub(w.o).sqrxy()));
                if(gap <= 15*15 && visible(w.o,bodypoint(*clients[i])))
                    route = int(sqrtf(gap));
                const bool danger = (focused && route<=36) || (closing && route<=48);
                const bool approaching = now<w.waveUntil && (focused || closing) && route<=84;
                if(!danger && pressing) continue;
                if(danger==pressing && (approaching<inbound || (approaching==inbound && route>=length))) continue;
                owner = i;
                length = route;
                lane = here>=0 && paths[i].hops[here] <= LIMIT ? paths[i].lane[here] : -1;
                pressing = danger;
                inbound = approaching;
            }
        }
        EM_ASM({ Module.director.actor($0,$1,$2,$3,$4,$5,$6,$7,$8,!!$9,!!$10); },
            id,w.kind,w.o.x,w.o.y,w.hp,int(idle),owner,length,lane,int(pressing),int(inbound));
    }
}
