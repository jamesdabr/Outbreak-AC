// One synchronous Director update. Ask for sites only when a decision can
// use them. Both the observer snapshot and the current positions stay valid
// until plan() returns. Deployment still validates each order from scratch.
namespace wave_search
{
    constexpr int perArea = 40*solo_population::SCALE, perCrossing = 160;
    constexpr int allSites = perArea>perCrossing ? perArea : perCrossing;
    static_assert(SLOTS<=sizeof(unsigned)*8,"One request bit per survivor");
    struct ring
    {
        int owner, sector, rank, remaining;
        bool marching, started;
        int cursor, tested, found, quota;
    };
    static ring rings[2*SLOTS];
    static int count, offered[10];
    static bool proposed[MAX_NODES];
#ifndef OUTBREAK_AUTHORITY
    static double elapsed;
#endif

    static void begin(int now, bool crossing)
    {
        spawn_sites::begin();
        count = 0;
        memset(offered,0,sizeof(offered));
        memset(proposed,0,nodecount*sizeof(bool));
        int anchors[10] = {};
        bool sampled[9] = {};
        // Keep the original rotating first survivor, district quotas and
        // first eligible crossing anchor, regardless of request order.
        loopv(clients)
        {
            const int owner = (i + now/3000) % clients.length();
            if(owner>=SLOTS || horde_routes::origins[owner]<0) continue;
            const vec &foot = clients[owner]->state.o;
            const bool exit = outbreak_round::exit_open(now) && sg->outbreakexitset &&
                vec(foot).sub(sg->outbreakexit).sqrxy()<=80*80;
            const int sector = exit ? 9 : clamp(int(foot.x*3/1024)+3*int(foot.y*3/1024),0,8);
            if(crossing && !exit && !sampled[sector] && horde_routes::paths[owner].exits)
            {
                sampled[sector] = true;
                rings[count++] = {owner,sector,i,0,true,false,0,0,0,0};
            }
            rings[count++] = {owner,sector,i,0,false,false,0,0,0,0};
            ++anchors[sector];
        }
        loopi(count) if(!rings[i].marching) rings[i].remaining = anchors[rings[i].sector]--;
    }

    static void fill(int index, int wanted, bool crossing)
    {
        ring &r = rings[index];
        if(r.started && r.found>=min(wanted,r.quota)) return;
        const int owner=r.owner, now=sg->gamemillis;
        const vec &foot=clients[owner]->state.o;
        auto &path=horde_routes::paths[owner];
        if(!r.started)
        {
            // Earlier rings may have claimed the same node or spent part
            // of this sector's quota. Resolve those dependencies in order.
            loopi(index)
            {
                const ring &prev=rings[i];
                // All crossing requests precede local decisions. A successful
                // crossing is >=105 from every eye. A street node within 90
                // of this survivor's feet is within 90.2 of their eye at
                // offer height, so unrequested crossings cannot claim it.
                if(!crossing && layered && prev.marching) continue;
                const int reach=(r.marching ? 170 : 90)+(prev.marching ? 170 : 90)+1;
                if((!r.marching && !prev.marching && prev.sector==r.sector) ||
                   foot.squareddist(clients[prev.owner]->state.o)<=reach*reach)
                    fill(i,allSites,crossing);
            }
            r.started=true;
            if(r.marching)
            {
                path.sample(horde_routes::origins[owner],34);
                r.quota=perCrossing;
            }
            else r.quota=(perArea-offered[r.sector]+r.remaining-1)/r.remaining;
        }
        const int start=now/1000*137+(r.marching ? 0 : r.rank*739);
        const int attempts=r.marching ? 384 : 96*solo_population::SCALE;
        const int limit=min(wanted,r.quota);
        constexpr int radius=solo_director::defenseClock::RADIUS;
        const bool defending=r.sector==9 && !apexused && vec(foot).sub(sg->outbreakexit).sqrxy()<=radius*radius;
        while(r.cursor<nodecount && r.tested<attempts && r.found<limit)
        {
            const int node=(start+r.cursor++*97)%nodecount;
            if(proposed[node] || path.hops[node]>(r.marching ? 34 : 14)) continue;
            const vec &p=nodes[node];
            const float gap=p.squareddist(foot);
            if(r.marching ? (gap<105*105 || gap>170*170) : gap>90*90) continue;
            ++r.tested;
            if(!spawn_sites::offer(node,owner,r.marching)) continue;
            proposed[node]=true;
            ++r.found;
            if(r.marching)
            {
                EM_ASM({ Module.director.stage($0,$1,$2,$3,$4,$5); },
                    node,p.x,p.y,owner,int(path.hops[node])*horde_routes::STEP,int(path.lane[node]));
                continue;
            }
            // A hidden Walker site may expose the Apex's head or have a
            // low lintel along the route.
            constexpr float height=infected::APEX_EYE+infected::HEAD;
            const bool apex=defending && safesite(node,owner,height) &&
                spawn_sites::headroom(node,horde_routes::origins[owner],path.hops[node],infected::APEX_RADIUS,height);
            EM_ASM({ Module.director.site($0,$1,$2,$3,$4,$5,!!$6); },
                node,p.x,p.y,owner,int(path.hops[node])*horde_routes::STEP,int(path.lane[node]),int(apex));
            ++offered[r.sector];
        }
        if(r.cursor==nodecount || r.tested==attempts) r.quota=r.found;
    }

    // Negative requests use the distant ring. Zero requests the complete
    // local ranking. Plain patrols only need a prefix in original order.
    static void collect(unsigned owners, int wanted)
    {
#ifndef OUTBREAK_AUTHORITY
        const double start=emscripten_get_now();
#endif
        loopi(count)
        {
            ring &r=rings[i];
            if(r.marching!=(wanted<0) || !(owners & (1u<<r.owner))) continue;
            fill(i,wanted>0 ? wanted : allSites,wanted<0);
            if(wanted>0)
            {
                wanted-=r.found;
                if(wanted<=0) break;
            }
        }
#ifndef OUTBREAK_AUTHORITY
        elapsed+=emscripten_get_now()-start;
#endif
    }
}
