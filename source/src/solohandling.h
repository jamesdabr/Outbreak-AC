// Included by the embedded server only. No inventory messages on the network.
namespace sololoot
{
    kit kits[MAXCLIENTS];
    struct loosegun
    {
        vec foot;
        firearm item;
        int id;
    };
    static vector<loosegun> loose;
    static int serial;
    // A respawned map gun needs a new approach before it awards more ammo.
    static vector<int> collected[MAXCLIENTS];
    static int capacity(int g) { return g == GUN_SNIPER || g == GUN_SHOTGUN ? magsize(g) : g == GUN_PISTOL ? 20 : 30; }
    static firearm fresh(int g) { return firearm(g, capacity(g), 2*capacity(g)); }
    static const int MAX_DROPS = 96;
    static const float REACH = 4.5f;
    int now() { return sg->gamemillis; }

    bool teammate(int cn, int mover)
    {
        return enabled() && m_fourteam && clients.inrange(mover) && clients.inrange(cn) &&
               mover!=cn && rescueteam(*clients[mover],*clients[cn]);
    }

    static bool live(int cn)
    {
        if(!m_fourteam || !enabled() || !clients.inrange(cn) || now() >= outbreak_round::DURATION_MS) return false;
        const client &c = *clients[cn];
        return c.type != ST_EMPTY && c.state.state == CS_ALIVE && !c.life.locked() && !c.outbreakextracted;
    }

    // Movement only. A downed survivor still receives hits and can be revived.
    // Check both directions, including CPU pairs and current Rogue pacts.
    bool passThrough(int mover, int other)
    {
        if(!enabled() || !m_fourteam || !clients.inrange(mover) || !clients.inrange(other)) return false;
        return !live(mover) || !live(other) || teammate(other,mover);
    }

    static bool available(int cn)
    {
        return live(cn) && !solorecovery(cn) && clients[cn]->life.intent < 0 && kits[cn].doing != RISE;
    }

    // Only the equipped slot uses the engine's type-indexed live ammo counters.
    static firearm current(client &c)
    {
        const kit &k = kits[c.clientnum];
        int g = k.type(k.active);
        return firearm(g, c.state.mag[g], c.state.ammo[g]);
    }

    static void equip(client &c, int slot)
    {
        kit &k = kits[c.clientnum];
        if(slot == GRENADE_SLOT) k.previous = k.active;
        k.active = slot;
        int g = k.type(slot);
        playerent &d = *getclient(c.clientnum);
        if(d.weaponsel && d.weaponsel->type == GUN_SNIPER) d.weaponsel->ondeselecting();
        c.state.gunselect = g;
        d.selectweapon(g);
        d.nextweaponsel = d.weaponsel;
        d.weaponchanging = 0;
        if(slot < KNIFE_SLOT)
        {
            d.mag[g] = c.state.mag[g] = k.slots[slot].mag;
            d.ammo[g] = c.state.ammo[g] = k.slots[slot].reserve;
        }
    }

    static bool draw(int cn, int slot)
    {
        if(!available(cn) || slot < 0 || slot >= SLOT_COUNT) return false;
        kit &k = kits[cn];
        if(k.fuseEnd || (slot == GRENADE_SLOT && !k.grenades)) return false;
        int g = k.type(slot);
        if(g < 0 || slot == k.active || (k.doing != READY && k.doing != RELOAD)) return false;
        client &c = *clients[cn];
        if(k.active < KNIFE_SLOT) k.slots[k.active] = current(c);
        k.doing = READY;
        equip(c,slot);
        if(cn < humanPlayers && slot < KNIFE_SLOT && !c.state.mag[g]) reload(cn);
        return true;
    }

    // Handle both button edges, including a click shorter than one frame.
    void grenadeinput(bool held)
    {
        kit &k = kits[0];
        if(k.active != GRENADE_SLOT) return;
        ::grenades &weapon = *static_cast<::grenades *>(player1->weapons[GUN_GRENADE]);
        if(held)
        {
            if(!available(0) || k.doing != READY || k.fuseEnd || !k.grenades || player1->combat.downed) return;
            weapon.activatenade(vec(0,0,0));
            if(!weapon.inhandnade) return;
            clients[0]->state.mag[GUN_GRENADE] = --k.grenades;
            k.fuseEnd = lastmillis + FUSE_MS;
            return;
        }
        if(!k.fuseEnd) return;
        if(weapon.inhandnade)
        {
            if(!available(0) || lastmillis >= k.fuseEnd) weapon.dropnade();
            else weapon.thrownade();
        }
        weapon.reset();
        k.fuseEnd = 0;
        if(!draw(0,k.previous)) equip(*clients[0],k.previous);
    }

    void choose(int slot) { draw(0, slot); }
    void cycle(int direction)
    {
        for(int n = 1; n < SLOT_COUNT; ++n)
            if(draw(0, (kits[0].active + (direction > 0 ? n : -n) + SLOT_COUNT)%SLOT_COUNT)) break;
    }

    bool reload(int cn)
    {
        if(!available(cn)) return false;
        kit &k = kits[cn];
        if(k.doing != READY || k.active >= KNIFE_SLOT) return false;
        firearm w = current(*clients[cn]);
        if(w.mag >= capacity(w.type) || w.reserve <= 0) return false;
        k.begin(RELOAD, now(), w.type == GUN_SNIPER || w.type == GUN_SHOTGUN ? reloadtime(w.type) : w.type == GUN_PISTOL ? 1800 : 2500);
        return true;
    }

    static void leave(client &c, firearm item)
    {
        if(loose.length() >= MAX_DROPS) loose.remove(0);
        loosegun &l = loose.add();
        l.foot = c.state.o;
        if(!OUTBORD(l.foot.x, l.foot.y))
        {
            l.foot.z = S(int(l.foot.x), int(l.foot.y))->floor;
            if(ob_browser_map::checkpoint)
            {
                vec from(c.state.o);
                from.z += 1;
                clipShot(from,l.foot);
            }
        }
        l.item = item;
        l.id = -(++serial + 1); // -1 means none, nonnegative IDs are map entities.
    }

    static void dropFor(int cn)
    {
        if(!available(cn)) return;
        kit &k = kits[cn];
        if(k.active >= KNIFE_SLOT || (k.doing != READY && k.doing != RELOAD)) return;
        client &c = *clients[cn];
        leave(c, current(c));
        k.slots[k.active] = firearm();
        k.doing = READY;
        equip(c, KNIFE_SLOT);
    }

    void drop() { dropFor(0); }

    static bool reachable(client &c, const vec &foot, float &best)
    {
        float dist = c.state.o.dist(foot);
        if(dist > best) return false;
        vec point(foot); point.z += 1;
        vec end(point);
        intersectgeometry(getclient(c.clientnum)->o, end);
        if(ob_browser_map::checkpoint) clipShot(getclient(c.clientnum)->o,end);
        if(end.dist(point) > .15f) return false;
        best = dist;
        return true;
    }

    static int carried(const kit &k, int g)
    {
        if(g >= 0) loopi(KNIFE_SLOT) if(k.type(i) == g) return i;
        return -1;
    }

    static int room(const client &c, int slot)
    {
        if(slot < 0) return 0;
        const kit &k = kits[c.clientnum];
        const firearm &w = k.slots[slot];
        const int reserve = slot == k.active ? c.state.ammo[w.type] : w.reserve;
        return max(0, 6*capacity(w.type) - reserve);
    }

    static int nearby(client &c, firearm &item)
    {
        float best = REACH;
        int id = -1;
        loopv(sg->sents)
        {
            const server_entity &e = sg->sents[i];
            if(!e.spawned || !ents.inrange(i)) continue;
            int g = gun(ents[i]);
            if(e.type == I_GRENADE && c.clientnum < humanPlayers && kits[c.clientnum].grenades < MAX_GRENADES) g = GUN_GRENADE;
            if(g < 0 || carried(kits[c.clientnum],g) >= 0 || !reachable(c, vec(e.x,e.y,ents[i].z), best)) continue;
            item = g == GUN_GRENADE ? firearm(g,1) : fresh(g);
            id = i;
        }
        loopv(loose)
        {
            // An empty discard must not obscure a usable CPU replacement.
            // Humans can still pick it up and find ammunition later.
            const firearm &drop = loose[i].item;
            if(c.clientnum >= humanPlayers && !drop.mag && !drop.reserve) continue;
            if(carried(kits[c.clientnum],drop.type) >= 0 || !reachable(c,loose[i].foot,best)) continue;
            id = loose[i].id;
            item = drop;
        }
        return id;
    }

    static int freehand(const kit &k, int g)
    {
        int preferred = g == GUN_PISTOL ? 0 : 1;
        if(k.type(preferred) < 0) return preferred;
        return k.type(1-preferred) < 0 ? 1-preferred : -1;
    }

    static void consume(client &c, int id)
    {
        if(id >= 0)
        {
            server_entity &e = sg->sents[id];
            e.spawned = ents[id].spawned = false;
            if(solo_run::reserved(id)) { solo_run::picked(id,c.clientnum); return; }
            e.spawntime = spawntime(e.type);
            vector<int> &taken = collected[c.clientnum];
            if(taken.find(id) < 0) taken.add(id);
        }
        else loopv(loose) if(loose[i].id == id) { loose.remove(i); break; }
    }

    static void scavenge(client &c)
    {
        const int cn = c.clientnum;
        kit &k = kits[cn];
        vector<int> &taken = collected[cn];
        loopvrev(taken)
        {
            int id = taken[i];
            const server_entity &e = sg->sents[id];
            if(c.state.o.dist(vec(e.x,e.y,ents[id].z)) > REACH) taken.remove(i);
        }
        if(k.doing == SWAP || k.doing == RISE || (k.type(0) < 0 && k.type(1) < 0)) return;
        const auto collect = [&](int id, const vec &foot, int g, int rounds)
        {
            int slot = carried(k,g);
            int add = min(rounds, room(c,slot));
            float reach = REACH;
            if(!add || !reachable(c,foot,reach)) return;
            if(slot == k.active)
            {
                c.state.ammo[g] += add;
                getclient(cn)->ammo[g] = c.state.ammo[g];
                k.slots[slot] = current(c);
                if(cn < humanPlayers && !c.state.mag[g]) reload(cn);
            }
            else k.slots[slot].reserve += add;
            consume(c,id);
        };
        loopv(sg->sents)
        {
            const server_entity &e = sg->sents[i];
            if(!e.spawned || !ents.inrange(i)) continue;
            int g = gun(ents[i]);
            if(g < 0 || taken.find(i) >= 0) continue;
            collect(i,vec(e.x,e.y,ents[i].z),g,fresh(g).reserve);
        }
        loopvrev(loose)
        {
            const firearm &item = loose[i].item;
            // A discarded firearm cannot create ammunition by being dropped.
            collect(loose[i].id,loose[i].foot,item.type,min(item.mag + item.reserve, fresh(item.type).reserve));
        }
    }

    static void acquire(client &c, int id, firearm item, int slot)
    {
        kit &k = kits[c.clientnum];
        consume(c, id);
        if(slot == k.active) leave(c, current(c));
        k.slots[slot] = item;
        k.spread[slot] = bloom();
        if(slot == k.active)
        {
            equip(c, slot);
            if(c.clientnum < humanPlayers && !item.mag) reload(c.clientnum);
        }
    }

    static void interact(client &c)
    {
        kit &k = kits[c.clientnum];
        if(!available(c.clientnum) || k.doing != READY || k.fuseEnd) return;
        firearm item;
        int id = nearby(c, item);
        if(id == -1) return;
        if(item.type == GUN_GRENADE)
        {
            consume(c,id);
            getclient(c.clientnum)->mag[GUN_GRENADE] = c.state.mag[GUN_GRENADE] = ++k.grenades;
            return;
        }
        int slot = freehand(k, item.type);
        if(slot >= 0) acquire(c, id, item, slot);
        else if(k.active < KNIFE_SLOT)
        {
            k.target = id;
            k.begin(SWAP, now(), SWAP_MS);
        }
    }

    void take(bool held)
    {
        if(solo_run::take(held)) return;
        if(!held) { if(kits[0].doing == SWAP) kits[0].doing = READY; }
        else if(available(0)) interact(*clients[0]);
    }

    static void tick(client &c)
    {
        int cn = c.clientnum;
        kit &k = kits[cn];
        if(!cn && player1->scoping && (k.doing != READY || !available(cn)))
            player1->weaponsel->ondeselecting();
        if(humanPlayers == 1 && !cn && k.fuseEnd && (!available(cn) || lastmillis >= k.fuseEnd)) grenadeinput(false);
        if(available(cn) && outbreakfreshposition(&c)) scavenge(c);
        if(k.doing == READY) return;
        if(!live(cn) || (c.life.intent >= 0 && k.doing != RISE)) { k.doing = READY; return; }
        firearm item;
        if(k.doing == SWAP && nearby(c, item) != k.target) { k.doing = READY; return; }
        if(now() - k.started < k.duration) return;
        action done = k.doing;
        k.doing = READY;
        if(done == SWAP) acquire(c, k.target, item, k.active);
        if(done == RELOAD)
        {
            firearm w = current(c);
            int n = min(capacity(w.type)-w.mag, w.reserve);
            k.slots[k.active] = firearm(w.type, w.mag+n, w.reserve-n);
            equip(c, k.active);
        }
    }

    // Small pickups are easy to miss in third person. Show only the nearest
    // visible special pickup, and let direct interaction cues take priority.
    static const char *pickupHint(client &c)
    {
        float range = 22;
        int nearest = -1;
        loopv(sg->sents)
        {
            const server_entity &e = sg->sents[i];
            if(!e.spawned || !ents.inrange(i)) continue;
            const int g = gun(ents[i]);
            if(e.type == I_GRENADE ? kits[c.clientnum].grenades >= MAX_GRENADES : g != GUN_SNIPER && g != GUN_SHOTGUN) continue;
            if(e.type != I_GRENADE)
            {
                const int slot = carried(kits[c.clientnum],g);
                if(slot >= 0 && (!room(c,slot) || collected[c.clientnum].find(i) >= 0)) continue;
            }
            if(reachable(c,vec(e.x,e.y,ents[i].z),range)) nearest = i;
        }
        if(nearest < 0) return NULL;
        const server_entity &e = sg->sents[nearest];
        const char *directions[] = {"ahead","ahead right","right","behind right","behind","behind left","left","ahead left"};
        float bearing = atan2f(e.y-c.state.o.y,e.x-c.state.o.x)/RAD+90-getclient(c.clientnum)->yaw;
        static string cue;
        formatstring(cue)("%s · %s · %d units", e.type == I_GRENADE ? "Grenade" : gun(ents[nearest]) == GUN_SHOTGUN ? "Shotgun" : "Sniper",
                         directions[int(floorf((bearing+22.5f)/45))&7],int(ceilf(range)));
        return cue;
    }

    static const char *promptFor(int cn)
    {
        if(!available(cn)) return NULL;
        kit &k = kits[cn];
        static string text;
        if(k.fuseEnd)
        {
            formatstring(text)("Release to throw | %.1f s", max(0,k.fuseEnd-lastmillis)*.001f);
            return text;
        }
        if(k.doing != READY)
        {
            const char *label = k.doing == RELOAD ? "Reloading" : "Swapping";
            formatstring(text)("%s %d%%", label, clamp((now()-k.started)*100/k.duration, 0, 100));
            return text;
        }
        if(const char *cue = solo_run::prompt(cn)) return cue;
        firearm item;
        if(nearby(*clients[cn], item) == -1)
        {
            if(k.active == GRENADE_SLOT) return "Hold Mouse 1 to prime | Release to throw";
            if(getclient(cn)->scoping) return NULL;
            return pickupHint(*clients[cn]);
        }
        if(item.type == GUN_GRENADE) return "[E] Pick up grenade";
        const char *name = item.type == GUN_SNIPER ? "AD-81 sniper" : guns[item.type].title;
        if(freehand(k, item.type) >= 0) formatstring(text)("[E] Pick up %s | %d / %d", name, item.mag, item.reserve);
        else if(k.active >= KNIFE_SLOT) return "Select a firearm to swap";
        else formatstring(text)("[Hold E] Swap %s for %s | %d / %d", guns[k.type(k.active)].title, name, item.mag, item.reserve);
        return text;
    }

    const char *prompt() { return promptFor(0); }

    void renderdrops()
    {
        loopv(loose)
        {
            const loosegun &l = loose[i];
            rendermodel(groundmodel(l.item.type), ANIM_MAPMODEL, 0, 0, l.foot, 0, 30, 0);
        }
    }
}

bool sololoot::pose(int cn, int &anim, int &base, float &speed)
{
    if(!live(cn)) return false;
    const kit &k = kits[cn];
    int elapsed = now()-k.started, duration = k.duration;
    int target = clients[cn]->life.intent;
    if(clients.inrange(target) && clients[target]->life.helper == cn)
    {
        anim = ANIM_TRIGGER;
        elapsed = now() - clients[target]->life.started;
        duration = outbreak_round::REVIVE_MS;
    }
    else if(k.fuseEnd) { anim = ANIM_GUN_SHOOT; duration = FUSE_MS; elapsed = duration - (k.fuseEnd-lastmillis); }
    else if(k.doing == RELOAD) anim = ANIM_GUN_RELOAD;
    else if(k.doing == SWAP) anim = ANIM_GUN_THROW;
    else if(k.doing == RISE) anim = ANIM_GUN_IDLE;
    else return false;
    base = lastmillis - clamp(elapsed, 0, duration);
    speed = duration/24.0f;
    return true;
}
