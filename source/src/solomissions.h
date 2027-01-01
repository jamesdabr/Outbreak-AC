// Make the Run, Blackwood Solo. Included after the inventory and infected helpers.
namespace solo_run
{
    static vec position(task t)
    {
        using namespace outbreak_layout;
        const point &p = t == CACHE ? (state.cache < 4 ? checkpoint_hubs[state.cache] : checkpoint_exits[state.cache-4]) :
                         checkpoint_terminals[t == RECON ? state.recon : state.hub];
        return vec(p.x,p.y,p.z);
    }

    static int itemBase(int site)
    {
        return firstItem(sg->sents.length()) + site*outbreak_layout::cache_size;
    }

    static bool wanted(client &c, const server_entity &e)
    {
        if(!e.spawned) return false;
        if(e.type == I_HEALTH) return c.state.health < 80;
        if(e.type == I_ARMOUR) return !c.state.armour;
        int g = sololoot::gun(e.type);
        if(g < 0) return false;
        const auto &kit = sololoot::kits[c.clientnum];
        int slot = sololoot::carried(kit,g);
        return slot >= 0 ? sololoot::room(c,slot) > 0 : sololoot::freehand(kit,g) >= 0;
    }

    static void picked(int id, int cn)
    {
        sg->sents[id].spawntime = 0;
        ents[id].spawned = false;
        if(state.cache < 0) return;
        log("taken",cn,state.cache,sg->sents[id].type);
        if(!--state.stock)
        {
            log("empty",-1,state.cache,0);
            state.cache = -1;
        }
    }

    static void supplies(int now)
    {
        const int current = wave(now);
        if(state.window == current) return;
        state.window = current;
        if(state.cache >= 0)
        {
            loopi(outbreak_layout::cache_size)
            {
                int id = itemBase(state.cache)+i;
                sg->sents[id].spawned = ents[id].spawned = false;
            }
            log("expired",-1,state.cache,state.stock);
            state.cache = -1;
            state.stock = 0;
        }
        if(!current) return;
        int site = state.hub;
        if(current == 2)
        {
            const int lost = abandoned(solo_director::candidateMask(now));
            if(lost < 0) { state.window = 0; return; }
            site = 4+lost;
        }
        const int base = itemBase(site);
        if(base < 0 || !ents.inrange(base+outbreak_layout::cache_size-1)) return;
        state.cache = site;
        state.stock = outbreak_layout::cache_size;
        loopi(outbreak_layout::cache_size)
        {
            server_entity &e = sg->sents[base+i];
            e.spawned = e.legalpickup = ents[base+i].spawned = true;
            e.spawntime = 0;
        }
        log(current == 1 ? "cache" : "salvage",-1,site,state.stock);
    }

    static bool open(task t, const client &c, int now)
    {
        if(state.hub < 0 || !active(now)) return false;
        const interaction &use = state.use[c.clientnum];
        const int start = use.action == t ? use.started : now;
        if(t == RECON) return now < TWO_SITES && start+duration(t) < TWO_SITES && !informed(c);
        return t == SIREN && start >= state.ready && start+duration(t) < 2*PHASE;
    }

    static bool usable(task t, client &c, int now)
    {
        const int cn = c.clientnum;
        if(!sololoot::available(cn) || !outbreakfreshposition(&c) || !open(t,c,now) ||
           solo::control[cn].slot >= 0 || sololoot::kits[cn].doing != sololoot::READY ||
           sololoot::kits[cn].fuseEnd || (!cn && player1->attacking)) return false;
        float reach = 4.f;
        return sololoot::reachable(c,position(t),reach);
    }

    static bool take(bool held, int cn)
    {
        interaction &use = state.use[cn];
        if(!held) { use = interaction(); return false; }
        if(state.hub < 0 || !clients.length()) return false;
        int now = sg->gamemillis;
        for(task t : stations) if(usable(t,*clients[cn],now))
        {
            use.begin(t,now);
            return true;
        }
        return false;
    }

    static const char *prompt(int cn)
    {
        if(state.hub < 0 || !active(sg->gamemillis)) return NULL;
        const interaction &use = state.use[cn];
        static string text;
        const int now = sg->gamemillis;
        if(use.action != NONE)
        {
            formatstring(text)("%s %d%%", use.action == RECON ? "Receiving intel" : "Starting siren",
                               clamp((now-use.started)*100/duration(use.action),0,100));
            return text;
        }
        if(usable(RECON,*clients[cn],now)) return "[Hold E] Recon radio · early exit intel · 5s";
        if(usable(SIREN,*clients[cn],now)) return "[Hold E] Sound siren · draw Walkers here · 3s";
        return NULL;
    }

    static void operate(client &c, task request, int now)
    {
        interaction &use = state.use[c.clientnum];
        if(request == NONE || !usable(request,c,now)) { use = interaction(); return; }
        use.begin(request,now);
        if(!use.complete(now)) return;
        use = interaction();
        if(request == RECON)
        {
            state.secured[intelOwner(c)] = true;
            log("recon",c.clientnum,state.recon,soloFaction(c));
        }
        else
        {
            state.sounding = min(2*PHASE,now+SIREN_MS);
            state.ready = state.sounding+COOLDOWN_MS;
            state.pulse = state.redirected = 0;
            log("siren",c.clientnum,state.hub,state.sounding-now);
        }
        sg->outbreaknextupdate = 0;
    }

    static void divert(int now)
    {
        if(!state.sounding) return;
        if(now >= state.sounding)
        {
            log("quiet",-1,state.hub,state.redirected);
            state.sounding = 0;
            return;
        }
        if(now < state.pulse) return;
        state.pulse = now+2000;
        const vec point = position(SIREN);
        loopi(solo::WALKER_CAP)
        {
            solo::infected &w = solo::zombie(i);
            if(!w.hp || w.kind != solo::WALKER || w.focus >= 0 || w.strike || w.held >= 0 ||
               w.o.squareddist(point) > 120*120 || (w.forget > now && vec(w.target).sub(point).sqrxy() < 1)) continue;
            solo::investigate(w,point,now);
            w.waveUntil = 0;
            w.lureUntil = w.forget = state.sounding;
            ++state.redirected;
        }
    }

    static void update(int now)
    {
        if(!active(now))
        {
            if(state.hub >= 0)
            {
                supplies(now);
                divert(now);
                state = roundstate();
            }
            return;
        }
        if(state.hub < 0)
        {
            const auto *p = outbreak_layout::checkpoint_hubs;
            int choice = EM_ASM_INT({
                return Module.director.runPlan([[$0,$1],[$2,$3],[$4,$5],[$6,$7]]);
            },p[0].x,p[0].y,p[1].x,p[1].y,p[2].x,p[2].y,p[3].x,p[3].y);
            state.hub = choice%4;
            state.recon = choice/4;
            log("ops",-1,state.recon,state.hub);
        }
        supplies(now);
        loopi(humanPlayers) if(state.use[i].action != NONE) operate(*clients[i],state.use[i].action,now);
        divert(now);
    }

    // Reuse the survivor navigation graph. A destination changes at most
    // twice per run, so all viewers can share the same reverse search.
    struct walkingRoute
    {
        solo::route path;
        int site = -1;
        int distance(int from, int destination, const vec &point)
        {
            if(from < 0 || destination < 0) return -1;
            // Extend the shared search through this viewer before following
            // the already resolved chain back to the objective.
            const int goal = site == destination ? path.target : solo::nearest(point);
            site = destination;
            if(path.step(from,goal)<0) return -1;
            int steps = 0;
            while(from >= 0 && from != path.target)
            {
                from = path.next[from];
                ++steps;
            }
            return from < 0 ? -1 : steps*solo::horde_routes::STEP;
        }
    };

    EM_JS(void, publishRun, (int time, int rx, int ry, int sx, int sy, int cx, int cy, int stock,
                            int expiry, int secured, int sounding, int ready, int early, int publicAt,
                            int reconSite, int sirenSite, int cacheSite, int opens, int count, const int *walk), {
        const routes=Array.from({length:count},(_,i)=>{
            const at=(walk>>2)+3*i;
            return {recon:HEAP32[at],siren:HEAP32[at+1],cache:HEAP32[at+2]};
        });
        if(Module.onRun) Module.onRun({time,recon:[rx,ry],siren:[sx,sy],cache:[cx,cy],stock,
            expiry,secured:!!secured,sounding,ready,early,publicAt,reconSite,sirenSite,cacheSite,opens},routes);
    });

    static void publish(int now)
    {
        if(!active(now) || state.hub < 0)
        {
            EM_ASM({ if(Module.onRun) Module.onRun(null); });
            return;
        }
        vec r = position(RECON), s = position(SIREN);
        // Show the first destination while survivors can still choose a route.
        // Keep the actual items unspawned until the supply window opens.
        const bool preview = now < SUPPLIES;
        const int cache = preview ? state.hub : state.cache;
        const auto &hub = outbreak_layout::checkpoint_hubs[state.hub];
        vec p = preview ? vec(hub.x,hub.y,hub.z) : state.cache >= 0 ? position(CACHE) : vec(0,0,0);
        static walkingRoute radio, bell, stash;
        int walk[MAXCLIENTS][3];
        loopi(humanPlayers)
        {
            int from = clients.inrange(i) && solo::available(clients[i]) ?
                solo::horde_routes::node(solo::bodypoint(*clients[i])) : -1;
            walk[i][0] = radio.distance(from,state.recon,r);
            walk[i][1] = bell.distance(from,state.hub,s);
            walk[i][2] = stash.distance(from,cache,p);
        }
        bool secured = clients.length() && team_isactive(clients[0]->team) && informed(*clients[0]);
        publishRun(now,r.x,r.y,s.x,s.y,p.x,p.y,state.stock,deadline(state.window),secured,
                   state.sounding,state.ready,PHASE,TWO_SITES,state.recon,state.hub,
                   cache,preview ? SUPPLIES : 0,humanPlayers,&walk[0][0]);
    }

    static void render()
    {
        if(state.hub < 0 || !active(sg->gamemillis)) return;
        // Keep the central aisle and interaction point clear. Face the
        // console and the alarm housing into the marked circle.
        if(sg->gamemillis < TWO_SITES)
        {
            vec console = position(RECON);
            console.x += 3.3f;
            rendermodel("mapmodels/toca/radarconsole",ANIM_MAPMODEL,0,0,console,0,180,0,0,0,NULL,NULL,.55f);
        }
        vec bell = position(SIREN);
        bell.x += 3.5f;
        rendermodel("mapmodels/cleaner/elecbox/elecbox1",ANIM_MAPMODEL,0,0,bell,0,180,0);
        bell.x -= 1.12f;
        bell.z += 3.4f;
        rendermodel("mapmodels/cleaner/alarm_bell",ANIM_MAPMODEL,0,0,bell,0,180,0);
    }
}
