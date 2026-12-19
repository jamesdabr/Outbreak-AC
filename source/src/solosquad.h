// Blackwood Solo. Reassign roles when a standing member, health or gear changes.
// The human leads while standing and never receives an automated interaction.
enum duty { LEAD, SCOUT, SUPPORT, REAR };
static int rolefor(client &c, client *leader)
{
    if(!leader) return LEAD;
    client *medic = NULL, *guard = NULL;
    int best = -1;
    loopv(clients)
    {
        client *other = clients[i];
        if(other == leader || other->team != c.team || !available(other)) continue;
        int fit = other->state.health + other->state.armour/2;
        if(fit > best) { best = fit; medic = other; }
    }
    if(medic == &c) return SUPPORT;
    best = -1;
    loopv(clients)
    {
        client *other = clients[i];
        if(other == leader || other == medic || other->team != c.team || !available(other)) continue;
        int armed = firearm(other->state);
        if(armed > best) { best = armed; guard = other; }
    }
    return guard == &c ? REAR : SCOUT;
}

// One owner for each approach. Keep an accepted helper or a previous claim,
// then favor a nearby, healthy CPU. A valid human intent wins new claims.
static int rescuer(client &patient, int now)
{
    int current = patient.life.helper;
    if(clients.inrange(current) && clients[current]->life.intent == patient.clientnum &&
       canassist(*clients[current],patient)) return current;
    if(clients[0]->life.intent == patient.clientnum && canassist(*clients[0],patient)) return 0;
    int owner = -1;
    float best = 1000;
    for(int i = 1; i < SLOTS && i < clients.length(); ++i)
    {
        client &h = *clients[i];
        brain &m = minds[i];
        if(h.team != patient.team || !available(&h) || now < m.retryRescue ||
           (m.patient >= 0 && m.patient != patient.clientnum)) continue;
        float gap = h.state.o.dist(patient.state.o);
        if(gap > 55 || patient.life.bleedend-now <= outbreak_round::REVIVE_MS + gap*40) continue;
        if(m.patient == patient.clientnum) return i;
        float score = gap + (h.state.health < 45 ? 15 : 0) + (now < m.retreatUntil ? 14 : 0)
                      - (m.role == SUPPORT ? 8 : 0);
        if(score < best) { owner = i; best = score; }
    }
    return owner;
}

static void rescuejob(client &c, brain &b, int patient, int cover)
{
    if(b.patient >= 0 && b.patient != patient && clients[b.patient]->life.bleedend)
        solo_event("rescue",c.clientnum,b.patient,1,0);
    if(patient >= 0 && patient != b.patient) solo_event("rescue",c.clientnum,patient,0,0);
    if(cover >= 0 && cover != b.guard) solo_event("rescue",c.clientnum,cover,2,0);
    b.patient = patient;
    b.guard = cover;
}

static client *coordinate(client &c, brain &b, int now, bool unsafe, bool board)
{
    client *leader = squadleader(c);
    b.role = rolefor(c,leader);
    if(now >= b.formationAt)
    {
        solo_event("formation",c.clientnum,leader ? leader->clientnum : c.clientnum,
                   b.role,leader ? int(c.state.o.dist(leader->state.o)) : 0);
        b.formationAt = now+2000;
    }
    int patient = -1, cover = -1;
    float best = 65;
    if(unsafe) b.retryRescue = now+800;
    loopv(clients)
    {
        client &other = *clients[i];
        if(other.team != c.team || !other.life.bleedend || !attackable(&other)) continue;
        float gap = c.state.o.dist(other.state.o);
        if(gap > 65 || (board && other.life.helper != c.clientnum)) continue;
        int helper = rescuer(other,now);
        if(helper == c.clientnum && !unsafe)
        {
            patient = i;
            cover = -1;
            break;
        }
        if(gap < best && !board) { cover = i; best = gap; }
    }
    rescuejob(c,b,patient,cover);
    return patient < 0 ? NULL : clients[patient];
}

// A detached member can briefly hold up a CPU leader. The timeout and
// cooldown let the squad resume even if that member is stuck or just returned.
static bool waitforgroup(client &c, brain &b, int now)
{
    float far = 0;
    loopv(clients)
    {
        client *other = clients[i];
        if(other->team == c.team && available(other) && now-other->state.spawn > 5000)
            far = max(far,c.state.o.dist(other->state.o));
    }
    if(far < 28) b.waitUntil = 0;
    if(far > 48 && now >= b.waitAgain)
    {
        b.waitUntil = now+3500;
        b.waitAgain = now+9000;
    }
    return now < b.waitUntil;
}

static vec hubgoal(const client &c, const squadplan &plan)
{
    const outbreak_layout::point &start = outbreak_layout::start(sg->areas[team_base(c.team)],0);
    // Both adjoining districts can reach each hub. Choose from the squad's
    // public departure district once, without consulting the hidden exit.
    int index = (plan.rank & 1) ? (start.x < 512 ? 2 : 3) : (start.y < 512 ? 0 : 1);
    const outbreak_layout::point &hub = outbreak_layout::checkpoint_hubs[index];
    return vec(hub.x,hub.y,hub.z);
}
