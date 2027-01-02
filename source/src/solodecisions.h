// Blackwood Solo. Profiles change choices, never damage, movement or perception.
using solo_relations::AGGRESSIVE;
using solo_relations::CAUTIOUS;
using solo_relations::OPPORTUNIST;
using solo_relations::OBJECTIVE;
struct squadplan
{
    int style, departure, rank;
};
static squadplan plans[OUTBREAK_TEAM_COUNT], independentPlans[SLOTS];

static squadplan planFor(const client &c)
{
    if(ob_browser_map::rogues) return independentPlans[c.clientnum];
    if(solorogue(c.clientnum)) return {OPPORTUNIST, outbreak_round::PHASE_MS, c.clientnum%3};
    return plans[team_base(c.team)];
}

struct judgement
{
    int fightRange, coverRange, breakAt, retreatMs, rescueMarginMs, reserveHP;
    bool shareMedicine;
};

static const judgement profiles[] = {
    // Self, ally, pursuers, retreat time, safety margin, HP after aid, yield a kit.
    {32, 27, 3, 4500, 250, 14, true},  // Aggressive
    {20, 31, 2, 8000, 650, 50, true},  // Cautious
    {28, 20, 2, 6500, 500, 75, false}, // Opportunistic
    {27, 32, 3, 5500, 400, 28, true}   // Objective
};

static bool readyToCover(const client &c, client &mate, int now)
{
    int id = mate.clientnum;
    if(&mate == &c || id < 0 || id >= SLOTS || !rescueteam(c,mate) || !available(&mate) || mate.life.intent >= 0 ||
       solorecovery(id) || control[id].slot >= 0 || control[id].acid >= 0 ||
       solo_director::conduct[id].level(now) == solo_safety::DISTRUST ||
       c.state.o.squareddist(mate.state.o) > 32*32) return false;
    const auto &k = sololoot::kits[id];
    if(k.doing != sololoot::READY || k.active >= sololoot::KNIFE_SLOT) return false;
    int gun = k.type(k.active);
    return gun >= 0 && mate.state.mag[gun] > 0 && getclient(id) &&
           visible(getclient(c.clientnum)->o,getclient(id)->o);
}

static bool covered(const client &c, int target, int now)
{
    for(int i = 1; i < clients.length() && i < SLOTS; ++i)
        if(i != c.clientnum && rescueteam(*clients[i],c) && available(clients[i]) &&
           minds[i].cover == target && minds[i].coverUntil > now) return true;
    return false;
}

// Use the same speeds as the live actors. A leap, charge or ranged
// wind-up can interrupt a rescue long before ordinary melee range.
static int contactMs(const infected &w, float distance)
{
    if(w.strike || w.leaping || w.bruteState == infected::BRACE || w.bruteState == infected::RUSH) return 0;
    const float reach = w.kind == STALKER ? 13.f : w.kind == SCREAMER ? 24.f :
                        w.kind == APEX ? 9.f : w.kind == BRUTE ? 4.f : 3.2f;
    return int(1000*max(0.f,distance-reach)/gait(w).speed);
}

struct pressure
{
    int ids[POOL], count = 0, chasing = 0, closest = -1, attacking = -1;
    int priority = -1, contact = 60000;
    int assist = -1, own = -1;
    float distance = 33;

    void observe(const playerent &d, int cn)
    {
        const client &c = *clients[cn];
        const judgement &style = profiles[planFor(c).style];
        float best = 1e6f;
        int earliest = 60000, unclaimed = -1, nextContact = 60000;
        loopi(POOL)
        {
            const infected &w = zombie(i);
            if(!w.hp) continue;
            float range = d.o.dist(w.o);
            if(range > 32 || !visible(d.o,w.o)) continue;
            if(range < distance) { distance = range; closest = i; }
            if(range <= 25)
            {
                ids[count++] = i;
                if(w.focus == cn) ++chasing;
            }
            const bool self = w.focus == cn;
            if(self)
            {
                int eta = contactMs(w,range);
                if(eta < contact) { contact = eta; own = i; }
                if((w.strike || w.leaping || w.bruteState == infected::BRACE || w.bruteState == infected::RUSH) &&
                   (attacking < 0 || range < d.o.dist(zombie(attacking).o))) attacking = i;
            }
            else if(!clients.inrange(w.focus) || !rescueteam(c,*clients[w.focus]) ||
                    !attackable(clients[w.focus])) continue;

            // An idle Walker must not hide an attacker closing on a teammate.
            const bool claimed = covered(c,i,sg->gamemillis);
            float score = range;
            if(!self)
            {
                const client &mate = *clients[w.focus];
                float gap = w.o.dist(bodypoint(mate));
                score = gap + .25f*range - .2f*style.coverRange;
                if(mate.life.bleedend || mate.life.intent >= 0 || mate.state.health < 35)
                {
                    score -= 6;
                    // Let a mobile teammate keep their point-blank target.
                    // Downed teammates and those holding a revive cannot shoot.
                    if(gap <= 19 && (mate.life.bleedend ? visible(d.o,bodypoint(mate)) :
                       (!mate.life.locked() && (mate.life.intent >= 0 || (gap >= 8 && !claimed)))) &&
                       solo_director::conduct[w.focus].level(sg->gamemillis) != solo_safety::DISTRUST)
                    {
                        int eta = contactMs(w,gap);
                        if(eta < earliest) { earliest = eta; assist = i; }
                        if(!claimed && eta < nextContact) { nextContact = eta; unclaimed = i; }
                    }
                }
            }
            if(range > (self ? style.fightRange : style.coverRange)) score += 32;
            if(claimed) score += 32;
            if(score < best) { best = score; priority = i; }
        }
        // Split comparable threats. Keep concentrating fire when the next
        // attacker is more than a shot behind or a bite is imminent.
        if(earliest > 600 && nextContact <= earliest+600 && unclaimed >= 0) assist = unclaimed;
    }

    int target() const
    {
        if(distance < 8) return closest;
        if(attacking >= 0) return attacking;
        return priority >= 0 ? priority : closest;
    }

    float exposure(const vec &foot) const
    {
        float risk = 0;
        loopi(count) risk += max(0.f,16.f-foot.dist(zombie(ids[i]).o));
        return risk;
    }
};

static bool yieldMedicine(const client &c, const vec &foot)
{
    if(c.state.health < 40 || !profiles[planFor(c).style].shareMedicine) return false;
    loopv(clients)
    {
        client *mate = clients[i];
        if(mate == &c || !rescueteam(c,*mate) || !available(mate) ||
           mate->state.health+15 >= c.state.health || mate->state.o.dist(foot) > 24) continue;
        if(visible(bodypoint(*mate),vec(foot).add(vec(0,0,1)))) return true;
    }
    return false;
}
