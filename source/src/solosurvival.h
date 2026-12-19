// Included inside solo. Only visible infected contribute to local pressure.
// Keep the bot's route intact while choosing a short, walkable step in aim space.
struct pressure
{
    int ids[POOL], count = 0, chasing = 0, closest = -1, attacking = -1;
    float distance = 33;

    void observe(const playerent &d, int cn)
    {
        loopi(POOL)
        {
            infected &w = zombie(i);
            if(!w.hp) continue;
            float range = d.o.dist(w.o);
            if(range > 32 || !visible(d.o,w.o)) continue;
            if(range < distance) { distance = range; closest = i; }
            if(w.focus == cn && (w.strike || w.leaping || w.bruteState == infected::BRACE ||
               w.bruteState == infected::RUSH) && (attacking < 0 || range < d.o.dist(zombie(attacking).o)))
                attacking = i;
            if(range > 25) continue;
            ids[count++] = i;
            if(w.focus == cn) ++chasing;
        }
    }
};

static bool covered(const client &c, int target, int now)
{
    for(int i = 1; i < clients.length() && i < SLOTS; ++i)
        if(i != c.clientnum && rescueteam(*clients[i],c) && available(clients[i]) &&
           minds[i].cover == target && minds[i].coverUntil > now) return true;
    return false;
}

static void decide(client &c, brain &b, int now, const char *action, const pressure &p, int ammo)
{
    if(b.action == action && now < b.sample) return;
    b.action = action;
    b.sample = now + 1000;
    client *leader = squadleader(c);
    int gap = leader ? int(c.state.o.dist(leader->state.o)) : -1;
    EM_ASM({
        if(Module.onCpuDecision) Module.onCpuDecision(Module.extractionTime ?? $0,$1,UTF8ToString($2),$3,$4,$5,$6,$7);
    }, now, c.clientnum, action, p.count, p.chasing, p.closest < 0 ? -1 : int(p.distance), ammo, gap);
}

// Keep a lateral escape direction briefly when a crowd cuts across the
// route. Otherwise stepping just outside the scan radius reverses the bot
// straight back into the same crowd. Close combat always overrides this.
static void chooseflank(const playerent &d, brain &b, const pressure &p, const vec &route, int now)
{
    vec toward(0,0,0);
    loopi(p.count) toward.add(vec(zombie(p.ids[i]).o).sub(d.o));
    toward.z = 0;
    float length = sqrtf(toward.sqrxy());
    if(length < 1 || toward.dot(route) < .35f*length*sqrtf(route.sqrxy())) return;
    b.flank = vec(-toward.y,toward.x,0).div(length);
    if(b.flank.dot(route) < 0) b.flank.mul(-1);
    b.flankUntil = now+1600;
}

static void evade(playerent &d, brain &b, const pressure &p, const vec &route, bool retreat, int now, const playerent *shooter = NULL)
{
    const float yaw = (d.yaw-90)*RAD;
    const vec forward(cosf(yaw),sinf(yaw),0), left(forward.y,-forward.x,0);
    const float length = max(1.f,sqrtf(route.sqrxy()));
    float best = -1e6f;
    vec chosen(0,0,0);
    d.move = d.strafe = 0;
    for(int move = -1; move <= 1; ++move) for(int side = -1; side <= 1; ++side)
    {
        if(!move && !side) continue;
        vec step = vec(forward).mul(move).add(vec(left).mul(side));
        if(move && side) step.mul(.707107f);
        float score = step.dot(route)/length;
        if(now < b.hold) score += .35f*step.dot(b.heading);
        // Penalize the most dangerous approach as well as the crowd's average.
        float worst = 0, sum = 0;
        loopi(p.count)
        {
            vec away = vec(d.o).sub(zombie(p.ids[i]).o);
            float dist = max(1.f,sqrtf(away.sqrxy()));
            float gain = step.dot(away)/dist * min(1.f,10.f/dist);
            worst = min(worst,gain);
            sum += gain;
        }
        // Escape the marked impact point, even while facing a different enemy.
        loopi(PREDATOR_CAP)
        {
            const infected &w = zombie(WALKER_CAP+i);
            const acidpool &pool = pools[i];
            const bool windup = w.hp && w.strike && ((w.kind==SCREAMER && w.spit) || w.kind==APEX);
            if(!windup && now>=pool.until) continue;
            vec away = vec(d.o).sub(windup ? (w.kind==APEX ? w.o : w.target) : pool.foot);
            float dist = sqrtf(away.sqrxy());
            if(dist < (windup && w.kind==APEX ? 10 : 6))
                score += 5.f*step.dot(away)/max(.1f,dist);
        }
        const bool flank = now < b.flankUntil && p.distance >= 8;
        if(flank) score += 1.65f*step.dot(b.flank);
        score += 2.f*worst + (retreat && !flank ? 3.f : .65f)*sum/max(1,p.count);
        // Only spend extra visibility checks during an exposed firefight.
        // Lateral movement helps when no nearby step breaks line of sight.
        if(shooter) score += .8f*fabsf(step.dot(left));
        if(score + (shooter ? 2.f : 0.f) <= best) continue;
        physent probe;
        probe.type = ENT_CAMERA; // skip player collisions, still check props and terrain
        probe.radius = d.radius;
        probe.eyeheight = d.eyeheight;
        probe.aboveeye = d.aboveeye;
        bool blocked = false;
        for(int j = 1; j <= 3; ++j)
        {
            probe.o = vec(d.o).add(vec(step).mul(j));
            if(collide(&probe,true) || fabsf(probe.o.z-d.o.z) > 1.25f) { blocked = true; break; }
        }
        if(blocked) continue;
        if(shooter && !visible(shooter->o,probe.o)) score += 2.f;
        if(score <= best) continue;
        best = score;
        chosen = step;
        d.move = move;
        d.strafe = side;
    }
    if(now >= b.hold || chosen.dot(b.heading) < .5f) { b.heading = chosen; b.hold = now+800; }
}

// Search only the local, bidirectional Blackwood grid. Prefer a clear first
// step away from the crowd and somewhere nearby teammates can rally.
static int fallbackNode(const client &c, const pressure &p, int here, int now)
{
    static uchar steps[MAX_NODES];
    static short first[MAX_NODES];
    memset(steps,255,nodecount);
    steps[here] = 0;
    first[here] = queue[0] = here;
    int best = -1;
    float high = -1e6f;
    vec away(0,0,0);
    loopi(p.count)
    {
        vec v = vec(c.state.o).sub(zombie(p.ids[i]).o);
        v.z = 0;
        away.add(v.div(max(v.sqrxy(),1.f)));
    }
    away.div(max(.001f,away.magnitude()));
    for(int head = 0, tail = 1; head < tail; ++head)
    {
        int at = queue[head];
        if(steps[at] < 13) for(int j = offsets[at]; j < offsets[at+1]; ++j)
        {
            int n = incoming[j];
            if(steps[n]!=255) continue;
            steps[n] = steps[at]+1;
            first[n] = at==here ? n : first[at];
            queue[tail++] = n;
        }
        vec delta = vec(nodes[at]).sub(c.state.o);
        delta.z = 0;
        float range = delta.magnitude();
        if(range<35 || range>60) continue;
        float score = delta.dot(away) + 3*vec(nodes[first[at]]).sub(nodes[here]).dot(away) - 2*steps[at];
        loopi(p.count) if(nodes[at].squareddist(zombie(p.ids[i]).o)<24*24) score-=20;
        for(int i=1;i<SLOTS && i<clients.length();++i)
        {
            const brain &mate = minds[i];
            if(i==c.clientnum || mate.fallback<0 || now>=mate.regroupUntil ||
               !rescueteam(c,*clients[i]) || !available(clients[i]) ||
               c.state.o.dist(mate.abandoned)>35) continue;
            float gap = nodes[at].dist(nodes[mate.fallback]);
            if(gap>=6 && gap<=16) score+=22;
            if(gap<6) score-=18;
        }
        if(score>high) { high=score; best=at; }
    }
    return best;
}

static bool withdrawFromHorde(client &c, brain &b, playerent &d, const pressure &p,
                              int focus, client *enemy, bool returning, int now, bool board)
{
    if(board)
    {
        if(b.fallback>=0) { b.fallback=-1; b.regroupUntil=b.retreatUntil=0; }
        return false;
    }
    bool last = ob_browser_map::rogues || !solorogue(c.clientnum);
    if(last) loopv(clients) if(i!=c.clientnum && rescueteam(c,*clients[i]) && available(clients[i]))
        { last=false; break; }
    const bool overwhelmed = p.count>=6 || p.chasing>=3 ||
        (p.count>=3 && (p.distance<10 || c.state.health<50 || (b.noise[b.cursor] && now-b.noise[b.cursor]<=4000))) ||
        (last && (p.chasing>=2 || (p.count>=2 && p.distance<12)));
    if(overwhelmed && (b.fallback<0 || now>=b.retreatUntil))
    {
        const int here=horde_routes::node(bodypoint(c));
        int site = here<0 ? -1 : fallbackNode(c,p,here,now);
        if(site>=0)
        {
            b.fallback=site;
            b.abandoned=c.state.o;
            b.retreatUntil=now+(last ? 10000 : 8000);
            b.regroupUntil=b.retreatUntil+4000;
            b.flankUntil=b.hearduntil=b.retarget=0;
        }
    }
    if(b.fallback<0 || now>=b.regroupUntil)
    {
        if(b.fallback>=0) { b.fallback=-1; b.hearduntil=0; b.regroup=true; }
        return false;
    }
    // Once clear, allow a safe local revive, never a run back into the fight.
    const bool rally = now>=b.retreatUntil;
    if(rally && !p.count && !enemy) loopv(clients)
    {
        client &other=*clients[i];
        if(other.life.bleedend && canassist(c,other) && !exposed(other,now) &&
           other.state.o.dist(b.abandoned)>25 && other.state.o.dist(c.state.o)<=25) { b.fallback=-1; b.retryRescue=0; return false; }
    }
    stopassisting(c);
    if(b.patient>=0 || b.guard>=0) rescuejob(c,b,-1,-1);
    b.retryRescue=now+500;
    auto &kit=sololoot::kits[c.clientnum];
    if(kit.doing==sololoot::SWAP) kit.doing=sololoot::READY;
    const int gun = choosegun(c);
    int here=horde_routes::node(bodypoint(c));
    if(here<0) here=nearest(c.state.o);
    b.goal=b.fallback;
    b.next=patrol[c.clientnum].step(here,b.goal);
    vec toward=vec(nodes[b.next<0 ? b.goal : b.next]).sub(d.o);
    toward.z=0;
    const bool arrived = vec(nodes[b.goal]).sub(d.o).sqrxy()<5*5;
    // Fire only at a close pursuer or an opponent currently firing on us.
    // Keep the movement decision independent of the aim direction.
    infected *close = focus>=0 && p.distance<13 && !covered(c,focus,now) ? &zombie(focus) : NULL;
    client *rival = !close && returning && enemy ? enemy : NULL;
    if(close || rival)
    {
        vec aim = close ? close->o : getclient(rival->clientnum)->o;
        aim.z -= .5f;
        vec v=vec(aim).sub(d.o);
        d.yaw=atan2f(v.y,v.x)/RAD+90;
        d.pitch=atan2f(v.z,sqrtf(v.sqrxy()))/RAD;
        if((gun!=GUN_KNIFE || v.magnitude()<3.5f) && !friendlyInLine(c,d.o,aim))
        {
            const int prior=b.shot;
            fire(c,d,rival,aim,gun,now);
            if(close && b.shot!=prior) { b.cover=focus; b.coverUntil=now+450; }
        }
    }
    else { d.yaw=atan2f(toward.y,toward.x)/RAD+90; d.pitch=0; }
    if(!arrived || p.distance<10 || control[c.clientnum].acid>=0) evade(d,b,p,toward,true,now);
    decide(c,b,now,rally ? "regroup" : "escape horde",p,
           gun==GUN_KNIFE ? 0 : c.state.mag[gun]+c.state.ammo[gun]);
    return true;
}
