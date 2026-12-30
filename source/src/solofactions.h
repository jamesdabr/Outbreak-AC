// Both survivors must be close to the same destination. Only use public
// candidate sites and live tasks, never the unrevealed final exit.
static bool contestedSite(const client &c, const client &other, int now)
{
    auto shared = [&](const vec &point, float radius)
    {
        return c.state.o.squareddist(point) <= radius*radius &&
               other.state.o.squareddist(point) <= radius*radius;
    };
    for(const auto &hub : outbreak_layout::checkpoint_hubs)
        if(shared(vec(hub.x,hub.y,hub.z),32)) return true;
    if(!solo_run::active(now)) return false;
    if(solo_run::state.cache >= 0 && shared(solo_run::position(solo_run::CACHE),40)) return true;
    if(solo_run::state.recon >= 0 && solo_run::open(solo_run::RECON,c,now) &&
       shared(solo_run::position(solo_run::RECON),32)) return true;
    if(solo_run::open(solo_run::SIREN,c,now) && shared(solo_run::position(solo_run::SIREN),32)) return true;
    const int mask = solo_director::candidateMask(now);
    loopi(3) if(mask & (1<<i))
    {
        const auto &site = outbreak_layout::checkpoint_exits[i];
        if(shared(vec(site.x,site.y,site.z),40)) return true;
    }
    return false;
}

// Only the announced site can drive a seat contest. Count standing
// survivors once per scan, without looking up other squads' locations.
struct seatContest
{
    int standing = 0, seats = 0;
    void checkSeats(const client &c, int now)
    {
        if(!outbreak_round::exit_open(now) || solo_director::seats <= 0 ||
           c.state.o.squareddist(sg->outbreakexit) > 80*80) return;
        seats = solo_director::seats - sg->outbreakwinners;
        loopv(clients) if(available(clients[i])) ++standing;
    }

    bool near(const client &other) const
    {
        return seats > 0 && other.state.o.squareddist(sg->outbreakexit) <= 80*80;
    }
    bool scarce(const client &other) const { return standing > seats && near(other); }
};

// Collect a complete sight picture before judging anyone. A teammate on
// the other side of a wall cannot provide backup. Count visible weapons,
// never another player's reserve ammo or stowed guns.
struct contacts
{
    struct sighting { client *other; float distance; };
    sighting seen[SLOTS];
    int count = 0, backup = 0, strength[OUTBREAK_TEAM_COUNT+SLOTS] = {};
    seatContest exit;

    void observe(client &other, float distance)
    {
        if(count >= SLOTS) return;
        seen[count++] = {&other,distance};
        if(distance <= 32 && !other.life.bleedend && other.state.gunselect != GUN_KNIFE)
            ++strength[soloFaction(other)];
    }
};

static bool hostile(client &c, client &other, float distance, int now, client *&avoid, const contacts &local)
{
    const int a = c.clientnum, b = other.clientnum;
    const bool rogues = ob_browser_map::rogues;
    if(!rogues && (solorogue(a) || solorogue(b))) return true;
    solo_relations::encounter e;
    e.style = planFor(c).style;
    e.friendly += local.backup;
    e.opposing = max(1,local.strength[soloFaction(other)]);
    e.downed = other.life.bleedend != 0;
    e.vulnerable = c.state.health < 40 || now < minds[a].retreatUntil || !hasrounds(c);
    e.rebuilding = solo_director::rebuilding;
    e.seats = local.exit.seats;
    e.standing = local.exit.standing;
    e.nearExit = local.exit.near(other);
    e.inRing = e.nearExit && inperimeter(c) && inperimeter(other);
    e.retaliation = minds[a].incoming.recent(b,now);
    const int team = team_base(c.team), foe = team_base(other.team);
    if(rogues)
    {
        // Pact grudges belong to individuals, never to a cosmetic team.
        const int mate = solopartner(a);
        e.retaliation |= now < pacts.hostileUntil[a][b] || (mate >= 0 && now < pacts.hostileUntil[mate][b]);
        if(!e.retaliation && b < humanPlayers && distance <= solo_pacts::RANGE &&
           e.style != AGGRESSIVE && pacts.willing(a,b,now) && !local.exit.scarce(other))
            return false;
    }
    else
    {
        e.retaliation |= now < solo_director::relations[team][foe].until;
        e.threat = solo_director::standings[foe].level;
    }
    if(!outbreak_round::exit_open(now) && !e.retaliation && !e.downed)
        e.contested = contestedSite(c,other,now);
    const auto reason = solo_relations::assess(e,now,distance);
    if(!rogues)
    {
        auto &relation = solo_director::relations[team][foe];
        if(now >= relation.nextReport || (reason != relation.last && now+4000 >= relation.nextReport))
        {
            solo_event("stance",team,foe,reason,int(distance));
            relation.last = reason;
            relation.nextReport = now+5000;
        }
    }
    if(reason == solo_relations::AVOID)
    {
        if(!avoid || distance < c.state.o.dist(avoid->state.o)) avoid = &other;
        return false;
    }
    return reason != solo_relations::PASS;
}
