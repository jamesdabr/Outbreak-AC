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
