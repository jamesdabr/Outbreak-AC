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
        if(other == leader || !rescueteam(*other,c) || !available(other)) continue;
        int fit = other->state.health + other->state.armour/2;
        if(fit > best) { best = fit; medic = other; }
    }
    if(medic == &c) return SUPPORT;
    best = -1;
    loopv(clients)
    {
        client *other = clients[i];
        if(other == leader || other == medic || !rescueteam(*other,c) || !available(other)) continue;
        int armed = firearm(other->state);
        if(armed > best) { best = armed; guard = other; }
    }
    return guard == &c ? REAR : SCOUT;
}

// Allow time for turns and acceleration at roughly ten map units per second.
// Only server-confirmed progress counts toward the remaining channel.
static int rescueMs(const client &helper, const client &patient, int now)
{
    if(patient.life.helper == helper.clientnum && helper.life.intent == patient.clientnum &&
       patient.life.started > 0 && canassist(helper,patient))
        return max(0,outbreak_round::REVIVE_MS - (now-patient.life.started));
    const float walk = max(0.f,helper.state.o.dist(patient.state.o)-outbreak_round::REVIVE_RANGE);
    return outbreak_round::REVIVE_MS + int(walk*100);
}

static bool canLeaveTogether(const client &helper, const client &patient, int now, int duration, int margin)
{
    if(!outbreak_round::exit_open(now)) return true;
    if(solo_director::seats - sg->outbreakwinners < 2) return false;
    const vec &exit = sg->outbreakexit;
    const int hold = solo_director::defense.remaining;
    const float distance = max(patient.state.o.dist(exit),helper.state.o.dist(exit));
    const int travel = int(max(0.f,distance-4)*100);
    const int ready = duration + sololoot::RISE_MS;
    // A rescuer outside the ring cannot also run down the defense clock.
    int need = distance <= solo_director::defenseClock::RADIUS ? max(hold,ready) : hold+ready;
    if(need+travel+margin >= outbreak_round::DURATION_MS-now) return false;
    if(hold || canassist(helper,patient)) return true;

    // Boarding is automatic. Do not promise a rescue through the open exit.
    vec to = vec(patient.state.o).sub(helper.state.o);
    to.z = 0;
    float length = max(.01f,to.magnitude());
    to.div(length);
    vec delta = vec(exit).sub(helper.state.o);
    float along = clamp(delta.dot(to),0.f,max(0.f,length-outbreak_round::REVIVE_RANGE));
    delta.sub(to.mul(along));
    return !outbreak_round::inside(delta.x,delta.y,delta.z);
}

// One owner per approach. An accepted helper or human intent takes priority.
static int rescuer(client &patient, int now)
{
    int current = patient.life.helper;
    if(clients.inrange(current) && clients[current]->life.intent == patient.clientnum &&
       canassist(*clients[current],patient)) return current;
    loopi(humanPlayers) if(clients[i]->life.intent == patient.clientnum && canassist(*clients[i],patient)) return i;
    int owner = -1;
    float best = 1000;
    for(int i = humanPlayers; i < SLOTS && i < clients.length(); ++i)
    {
        client &h = *clients[i];
        brain &m = minds[i];
        if(!rescueteam(h,patient) || !available(&h) || now < m.retryRescue ||
           solo_director::conduct[i].level(now)==solo_safety::DISTRUST ||
           (h.life.intent >= 0 && h.life.intent != patient.clientnum)) continue;
        float gap = h.state.o.dist(patient.state.o);
        int duration = rescueMs(h,patient,now);
        if(gap > 55 || patient.life.bleedend-now <= duration ||
           !canLeaveTogether(h,patient,now,duration,profiles[planFor(h).style].rescueMarginMs)) continue;
        if(m.patient == patient.clientnum) return i;
        float score = gap + (m.patient >= 0 ? 20 : 0) + (h.state.health < 45 ? 15 : 0) + (now < m.retreatUntil ? 14 : 0)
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

static const playerent *firingLane(const client &patient, int now)
{
    const vec body = bodypoint(patient);
    loopv(clients)
    {
        const client &shooter = *clients[i];
        if(&shooter == &patient || !available(clients[i]) || !getclient(i)) continue;
        const bool friendly = rescueteam(shooter,patient);
        const bool unsafeMate = friendly && solo_director::conduct[i].level(now)==solo_safety::DISTRUST;
        const int fired = max(shooter.state.lastshot,solo_director::conduct[i].last);
        const bool firing = fired > 0 && now-fired<4000;
        const bool hostileFire = !friendly && (solorogue(i) || solorogue(patient.clientnum) ||
            solo_director::relations[team_base(patient.team)][team_base(shooter.team)].until > now);
        if(!unsafeMate && !(firing && (patient.life.downer == i || hostileFire))) continue;
        if(shooter.state.o.dist(patient.state.o)<60 && visible(getclient(i)->o,body)) return getclient(i);
    }
    return NULL;
}

// A rescue is reconsidered at every decision. Check danger at the body,
// even if the prospective helper is still safe behind cover.
static bool exposed(const client &patient, int now, int duration = 0, int protectedHelper = -1)
{
    if(solo_director::conduct[patient.clientnum].level(now)==solo_safety::DISTRUST || firingLane(patient,now)) return true;
    const vec body = bodypoint(patient);
    int close = 0;
    loopi(POOL)
    {
        const infected &w = zombie(i);
        if(!w.hp) continue;
        float gap = w.o.squareddist(body);
        if(duration && w.focus == patient.clientnum && gap <= 32*32 &&
           contactMs(w,sqrtf(gap)) <= duration && visible(w.o,body)) return true;
        if(gap>8*8 || !visible(w.o,body)) continue;
        // A committed helper already accounted for these bites. A Walker
        // targeting the patient, or any special attack, is still a veto.
        if(protectedHelper >= 0 && w.kind == WALKER && w.focus == protectedHelper) continue;
        if(w.strike || w.focus==patient.clientnum || ++close>=2) return true;
    }
    loopi(PREDATOR_CAP)
    {
        const acidpool &pool = pools[i];
        if(now<pool.until && pool.foot.squareddist(patient.state.o)<6*6) return true;
        const infected &w = zombie(WALKER_CAP+i);
        if(!w.hp || !w.strike) continue;
        if(w.kind==APEX && w.o.squareddist(body)<11*11) return true;
        if(w.kind==SCREAMER && w.spit && w.target.squareddist(body)<6*6) return true;
    }
    return false;
}

// Reconsider only server-accepted aid. Never assume a guard's shot lands.
// Ignore armour and use the remaining hold, current gait and attack cooldown.
static bool keepReviving(client &c, int now, const pressure &local, const judgement &style)
{
    const int id = c.life.intent;
    if(!clients.inrange(id) || local.own < 0 || local.count >= 3) return false;
    const client &patient = *clients[id];
    if(patient.life.helper != c.clientnum || patient.life.started <= 0 || !canassist(c,patient)) return false;
    const int remaining = rescueMs(c,patient,now);
    if(patient.life.bleedend-now <= remaining) return false;
    const vec eye = getclient(c.clientnum)->o;
    int attackers = 0, cost = 0;
    loopi(POOL)
    {
        const infected &w = zombie(i);
        if(!w.hp || eye.squareddist(w.o) > 32*32 || !visible(eye,w.o)) continue;
        if(w.focus != c.clientnum)
        {
            if(eye.squareddist(w.o) < 8*8) return false;
            continue;
        }
        if(w.kind != WALKER || ++attackers > 2) return false;
        int hit = w.strike ? max(0,w.strike-now) : max(w.cooldown-now,contactMs(w,eye.dist(w.o)));
        if(hit <= remaining) cost += solo_walker::HIT_DAMAGE * (1+(remaining-hit)/solo_walker::COOLDOWN_MS);
    }
    if(!attackers || c.state.health <= cost) return false;
    // A lone approaching Walker can cross the eight-unit warning radius
    // before it can interrupt an accepted hold. Keep the usual safety margin.
    if(attackers == 1 && local.count == 1 && local.distance < 8 &&
       local.contact > remaining + style.rescueMarginMs + (c.state.health < 35 ? 300 : 0)) return true;
    const bool deadline = patient.life.bleedend-now <= outbreak_round::REVIVE_MS+1500 &&
                          c.state.health-cost >= style.reserveHP;
    const infected &attacker = zombie(local.own);
    loopv(clients)
    {
        client &guard = *clients[i];
        if(!readyToCover(c,guard,now)) continue;
        if(deadline) return true;
        if(attackers != 1 || attacker.strike || eye.dist(attacker.o) <= 3.2f) continue;
        const vec from = getclient(i)->o;
        vec aim = attacker.o;
        aim.z -= .6f;
        if(from.squareddist(attacker.o) > 32*32 || !visible(from,aim) || friendlyInLine(guard,from,aim)) continue;
        bool busy = false;
        loopj(POOL)
        {
            const infected &w = zombie(j);
            if(w.hp && w.focus == i && from.squareddist(w.o) <= 32*32 && visible(from,w.o))
            { busy = true; break; }
        }
        if(!busy) return true;
    }
    return false;
}

static client *coordinate(client &c, brain &b, int now, bool unsafe, bool urgent, bool board,
                          const pressure &local, const judgement &style)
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
    bool threatened = false;
    float best = 65, highest = -1e6f;
    b.unsafeBody = -1;
    unsafe = unsafe || solo_director::conduct[c.clientnum].level(now)==solo_safety::DISTRUST;
    const int committed = !unsafe && keepReviving(c,now,local,style) ? c.life.intent : -1;
    if(urgent && committed < 0) unsafe = true;
    if(unsafe) b.retryRescue = now+800;
    loopv(clients)
    {
        client &other = *clients[i];
        if(!rescueteam(other,c) || !other.life.bleedend || !attackable(&other)) continue;
        float gap = c.state.o.dist(other.state.o);
        if(gap > 65) continue;
        int duration = rescueMs(c,other,now);
        int slack = other.life.bleedend-now-duration;
        const int margin = style.rescueMarginMs + (c.state.health < 35 ? 300 : 0);
        if(slack <= 0 || !canLeaveTogether(c,other,now,duration,margin)) continue;
        if(unsafe || (urgent && i != committed) ||
           exposed(other,now,duration+margin,i == committed ? c.clientnum : -1))
        {
            if(b.unsafeBody < 0 || gap < c.state.o.dist(clients[b.unsafeBody]->state.o)) b.unsafeBody = i;
            continue;
        }
        int helper = rescuer(other,now);
        if(helper == c.clientnum)
        {
            if(i != committed && local.contact <= duration+margin) { threatened = true; continue; }
            if(other.life.helper == c.clientnum && c.life.intent == i && canassist(c,other))
            {
                patient = i;
                break;
            }
            // Compare every viable patient. Scarce bleed time and a short
            // approach take precedence over roster order.
            float value = 30000.f/(500+slack) - gap + (b.patient == i ? 4 : 0);
            if(value > highest) { patient = i; highest = value; }
        }
        // Keep the defense clock running. A defender can still fire on
        // visible attackers from the ring while the assigned helper goes out.
        else if(helper >= 0 && gap < best && !board &&
                !(outbreak_round::exit_open(now) && inperimeter(c) && !inperimeter(other)))
        {
            cover = i;
            best = gap;
        }
    }
    if(threatened && patient < 0) b.retryRescue = now+400;
    rescuejob(c,b,patient,patient < 0 ? cover : -1);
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
        if(rescueteam(*other,c) && available(other) && now-other->state.spawn > 5000 &&
           solo_director::conduct[i].level(now)!=solo_safety::DISTRUST)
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
    const outbreak_layout::point &start = homepad(c);
    // Both adjoining districts can reach each hub. Choose from the squad's
    // public departure district once, without consulting the hidden exit.
    int index = (plan.rank & 1) ? (start.x < 512 ? 2 : 3) : (start.y < 512 ? 0 : 1);
    if(solo_director::rebuilding || sg->gamemillis<90000)
        index = solo_safety::separateHub(start.x>=512,start.y>=512,solo_director::alternate!=0);
    const outbreak_layout::point &hub = outbreak_layout::checkpoint_hubs[index];
    return vec(hub.x,hub.y,hub.z);
}
