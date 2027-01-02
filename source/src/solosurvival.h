// Short, walkable steps in aim space keep the bot's route intact.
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

enum maneuver { FREE_MOVE, DEFEND_RING, BOARD_AROUND_PACK };

// An armed partner is a useful retreat direction only in open space.
// Keep the normal escape route in melee, between packs or on an objective.
static playerent *retreatSupport(const client &c, const pressure &p, int now)
{
    if(c.state.health >= 35 || p.own < 0 || !p.chasing || p.count > 2 ||
       p.distance < 8 || zombie(p.own).kind != WALKER) return NULL;
    const vec eye = getclient(c.clientnum)->o;
    const vec away = vec(eye).sub(zombie(p.own).o);
    if(away.sqrxy() > 19*19) return NULL;
    loopi(p.count) if(vec(eye).sub(zombie(p.ids[i]).o).dot(away) <= 0) return NULL;
    playerent *best = NULL;
    float gap = 32*32;
    loopv(clients)
    {
        if(!readyToCover(c,*clients[i],now)) continue;
        playerent *mate = getclient(i);
        vec toward = vec(mate->o).sub(eye);
        if(toward.dot(away) <= 0 || toward.sqrxy() < 7*7 || toward.sqrxy() >= gap) continue;
        best = mate;
        gap = toward.sqrxy();
    }
    return best;
}

// Check three steps against terrain and props without treating a
// passing survivor as a permanent obstacle.
static bool walkableStep(const playerent &d, const vec &step, physent &probe, int distance=3)
{
    probe.type = ENT_CAMERA;
    probe.radius = d.radius;
    probe.eyeheight = d.eyeheight;
    probe.aboveeye = d.aboveeye;
    for(int j = 1; j <= distance; ++j)
    {
        probe.o = vec(d.o).add(vec(step).mul(j));
        if(collide(&probe,true) || fabsf(probe.o.z-d.o.z) > 1.25f) return false;
    }
    return true;
}

// When both bridge exits are contested, a low rail can be a better way
// out. Prefer walking if any lane stays clear for the next six units.
static bool jumpEscape(client &c, playerent &d, brain &b, const pressure &p, int now)
{
    if(!layered || p.count<2 || p.distance>8 || !d.onfloor || d.crouching || d.onladder || d.inwater ||
       now<b.jumpRetry || c.life.intent>=0 || control[c.clientnum].speed<1 || c.state.o.z<8) return false;
    b.jumpRetry=now+400;
    const vec axes[]={vec(1,0,0),vec(-1,0,0),vec(0,1,0),vec(0,-1,0)};
    physent probe;
    loopi(8)
    {
        const vec step(cosf(i*45*RAD),sinf(i*45*RAD),0);
        bool clear=true;
        loopj(p.count)
        {
            vec gap=vec(zombie(p.ids[j]).o).sub(d.o);
            if(fabsf(gap.z)>5) continue;
            const float along=gap.dotxy(step);
            if(along>0 && gap.sub(vec(step).mul(min(6.f,along))).sqrxy()<3.5f*3.5f)
            { clear=false; break; }
        }
        if(clear && walkableStep(d,step,probe,6)) return false;
    }

    // Probe with the survivor footprint. Require clearance above the rail,
    // a single-storey drop and a level runout connected to the street.
    for(const vec &dir : axes)
    {
        if(d.vel.dotxy(dir)<-.25f) continue;
        probe.type=ENT_CAMERA;
        probe.radius=d.radius;
        probe.eyeheight=d.eyeheight;
        probe.aboveeye=d.aboveeye;
        int rail=0;
        bool clear=true;
        float drop=0;
        for(int j=1; j<=20; ++j)
        {
            probe.o=vec(d.o).add(vec(dir).mul(j));
            probe.o.z+=4;
            if(collide(&probe,true)) { clear=false; break; }
            const float delta=probe.o.z-d.o.z;
            if(delta>1.25f && delta<=2.5f && !drop && (rail || j<=5)) rail=rail ? rail : j;
            else if(rail && delta<=-8 && delta>=-12.25f && (!drop || drop==delta)) drop=delta;
            else if(fabsf(delta)>1.25f || rail || j>5) { clear=false; break; }
            if(j<=9)
            {
                probe.o.z=d.o.z+4;
                if(collide(&probe,false)) { clear=false; break; }
            }
        }
        if(!clear || !drop) continue;
        vec land=vec(d.o).add(vec(dir).mul(15));
        land.z+=drop;
        const int node=horde_routes::node(land);
        if(node<0 || fabsf(nodes[node].z-2-(land.z-d.eyeheight))>1.25f) continue;
        loopi(POOL)
        {
            const infected &w=zombie(i);
            if(!w.hp || fabsf(w.o.z-land.z)>6) continue;
            vec gap=vec(w.o).sub(land);
            gap.sub(vec(dir).mul(clamp(gap.dotxy(dir),-6.f,5.f)));
            if(gap.sqrxy()<6*6) { clear=false; break; }
        }
        if(!clear) continue;
        loopi(PREDATOR_CAP) if(now<pools[i].until && vec(pools[i].foot).sub(land).sqrxy()<10*10) clear=false;
        if(!clear) continue;
        d.yaw=atan2f(dir.y,dir.x)/RAD+90;
        d.pitch=0;
        d.move=1;
        // From rest, a jump at the center of a bridge peaks before
        // reaching the rail. Build horizontal speed for a short run-up.
        b.runup=rail>=3 && d.vel.dotxy(dir)<.65f;
        if(b.runup) b.think=now+120;
        else d.jumpnext=true;
        b.jumpFrom=c.state.o.z;
        b.jumpUntil=now+1700;
        b.jumpRetry=now+3500;
        b.fallback=b.progressAt=b.avoided=-1;
        b.retarget=b.detourUntil=b.hold=b.sidestepUntil=b.flankUntil=0;
        decide(c,b,now,"jump to street",p,-1);
        return true;
    }
    return false;
}

// Downed movement is ordinary forward input at crawl speed. Look a few
// steps ahead, allowing the option of staying still between two threats.
static void crawl(client &c, playerent &d, brain &b, int now)
{
    b.think = now+200;
    d.move = d.strafe = 0;
    pressure p;
    p.observe(d,c.clientnum);
    const playerent *shooter = firingLane(c,now);
    const client *mate = NULL;
    float gap = 55;
    loopv(clients)
    {
        const client &other = *clients[i];
        if(!available(clients[i]) || !rescueteam(c,other) || solorecovery(i) ||
           solo_director::conduct[i].level(now) == solo_safety::DISTRUST) continue;
        const float range = c.state.o.dist(other.state.o);
        if(range >= gap || !visible(d.o,bodypoint(other))) continue;
        gap = range;
        mate = &other;
        if(other.life.intent == c.clientnum || (i >= humanPlayers && minds[i].patient == c.clientnum)) break;
    }
    const bool danger = p.distance < 13 || p.chasing || shooter;
    if(!danger && (!mate || gap <= outbreak_round::REVIVE_RANGE))
    {
        decide(c,b,now,"wait for rescue",p,-1);
        return;
    }
    vec chosen(0,0,0);
    float best = 0;
    bool cover = false;
    loopi(8)
    {
        const vec step(cosf(i*45*RAD),sinf(i*45*RAD),0);
        physent probe;
        if(!walkableStep(d,step,probe)) continue;
        const vec next = vec(c.state.o).add(vec(step).mul(3));
        // Don't reverse back into a firing lane to track a moving rescuer.
        float score = !shooter && mate && gap > outbreak_round::REVIVE_RANGE ? gap-next.dist(mate->state.o) : 0;
        float safety = 3;
        loopj(p.count)
        {
            const vec &point = zombie(p.ids[j]).o;
            const float range = d.o.dist(point);
            const float gain = probe.o.dist(point)-range;
            safety = min(safety,gain);
        }
        if(safety < -.1f) continue;
        if(danger && p.count) score += 2*safety;
        bool hidden = false;
        if(shooter)
        {
            vec body = next;
            body.z += 1.5f;
            hidden = !visible(shooter->o,body);
            vec lane = vec(shooter->o).sub(d.o);
            score += hidden ? 10.f : 2.f*fabsf(lane.x*step.y-lane.y*step.x)/max(1.f,sqrtf(lane.sqrxy()));
        }
        if(score <= 0) continue;
        if(now < b.hold) score += .35f*step.dot(b.heading);
        if(score <= best) continue;
        best = score;
        chosen = step;
        cover = hidden;
    }
    if(best > 0)
    {
        d.move = 1;
        d.yaw = atan2f(chosen.y,chosen.x)/RAD+90;
        d.pitch = 0;
        b.heading = chosen;
        b.hold = now+800;
    }
    decide(c,b,now,!d.move ? "wait for rescue" : cover ? "crawl to cover" :
           shooter ? "leave firing lane" : p.count ? "crawl away" : "crawl to teammate",p,-1);
}

static void evade(playerent &d, brain &b, const pressure &p, const vec &route, bool retreat, int now,
                  const playerent *shooter = NULL, maneuver mode = FREE_MOVE, const playerent *support = NULL,
                  exitPace pace = NO_EXIT)
{
    const bool defend = mode == DEFEND_RING, boarding = mode == BOARD_AROUND_PACK;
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
        if(pace != NO_EXIT) score *= 2.f+.45f*pace;
        if(defend)
        {
            vec ahead = vec(d.o).add(vec(step).mul(6)).sub(sg->outbreakexit);
            float radius = sqrtf(ahead.sqrxy());
            if(p.chasing >= 2 && !shooter)
            {
                // Circle the exit so the pack trails to one side of the
                // boarding lane. Leave space to dodge a close attacker.
                vec tangent(-ahead.y,ahead.x,0);
                score = .3f*score + 2.f*step.dot(tangent)/max(6.f,radius);
                score -= .45f*max(0.f,radius-12);
            }
            score -= 3.f*max(0.f,radius-(solo_director::defenseClock::RADIUS-2));
        }
        if(now < b.hold) score += .35f*step.dot(b.heading);
        // Penalize the most dangerous approach as well as the crowd's average.
        float worst = 0, sum = 0, clearance = 16;
        loopi(p.count)
        {
            vec away = vec(d.o).sub(zombie(p.ids[i]).o);
            float dist = max(1.f,sqrtf(away.sqrxy()));
            float gain = step.dot(away)/dist * min(1.f,10.f/dist);
            if(boarding || pace != NO_EXIT)
            {
                // Penalize paths through a pack more than paths past it.
                float travel = clamp(-away.dot(step),0.f,boarding ? 15.f : 12.f);
                float crossing = vec(away).add(vec(step).mul(travel)).sqrxy();
                clearance = min(clearance,sqrtf(crossing));
            }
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
        const bool flank = !defend && now < b.flankUntil && p.distance >= 8;
        if(flank) score += (pace == NO_EXIT ? 1.65f : 1.2f)*step.dot(b.flank);
        if(boarding) score += worst - .5f*max(0.f,10.f-clearance);
        else if(pace != NO_EXIT)
        {
            const bool danger = p.distance < 6 || p.attacking >= 0;
            score += (danger ? 3.f : 1.f)*worst + .5f*sum/max(1,p.count);
            score -= .65f*max(0.f,(pace == LAST_CALL ? 5.f : 8.f)-clearance);
        }
        else score += 2.f*worst + (defend && p.chasing ? 4.f : retreat && !flank ? 3.f : .65f)*sum/max(1,p.count);
        if(support && worst >= 0 && sum > 0)
        {
            vec toward = vec(support->o).sub(d.o);
            float alignment = step.dot(toward)/max(1.f,sqrtf(toward.sqrxy()));
            // Only reward steps that open the gap without closing on any
            // observed attacker. Keep the wounded survivor's existing bias.
            score += b.fallback >= 0 ? 2.f*(1.f+alignment) : .55f*alignment;
        }
        // Only spend extra visibility checks during an exposed firefight.
        // Lateral movement helps when no nearby step breaks line of sight.
        if(shooter) score += .8f*fabsf(step.dot(left));
        if(score + (shooter ? 2.f : 0.f) <= best) continue;
        physent probe;
        if(!walkableStep(d,step,probe)) continue;
        if(shooter && !visible(shooter->o,probe.o)) score += 2.f;
        if(score <= best) continue;
        best = score;
        chosen = step;
        d.move = move;
        d.strafe = side;
    }
    if(now >= b.hold || chosen.dot(b.heading) < .5f) { b.heading = chosen; b.hold = now+800; }
}

// Route nodes can sit on the leader's feet, especially at doors. Keep
// facing the route, but take a walkable step aside when the player closes.
static bool giveRoom(client &c, playerent &d, brain &b, const pressure &p, int now)
{
    if(b.following < 0 || b.following >= humanPlayers || !available(clients[b.following]) ||
       !rescueteam(c,*clients[b.following])) return false;
    playerent *leader = getclient(b.following);
    if(!leader) return false;
    vec away = vec(d.o).sub(leader->o);
    away.z = 0;
    if(away.sqrxy() >= 7*7 || !visible(d.o,leader->o)) return false;
    if(away.sqrxy() < .01f) away = vec(0,c.clientnum%2 ? 1 : -1,0);
    if(away.sqrxy() >= 5*5)
    {
        if(!d.move) return false;
        vec forward(cosf((d.yaw-90)*RAD),sinf((d.yaw-90)*RAD),0);
        if(away.dot(forward) >= 0) return false;
        // Pass on the nearer side, keeping separation from the leader.
        vec side(-away.y,away.x,0);
        if(side.dot(forward) < 0) side.mul(-1);
        away = side.add(vec(away).mul(.25f));
    }
    evade(d,b,p,away,false,now);
    return true;
}

// A teammate crossing a CPU's path should not have to move out of its way.
// Keep the current aim and forward progress, even on the final approach.
// In a narrow doorway, pass through rather than turn back or wait.
static void passAlly(client &c, playerent &d, const brain &b)
{
    if(!d.move || d.strafe || c.life.intent >= 0 || b.patient >= 0 || control[c.clientnum].slot >= 0) return;
    const float angle = (d.yaw-90)*RAD;
    const vec forward(cosf(angle),sinf(angle),0), lateral(forward.y,-forward.x,0);
    int side = 0;
    float nearest = 5*5;
    loopv(clients)
    {
        if(i == c.clientnum || !available(clients[i]) || !rescueteam(c,*clients[i])) continue;
        const playerent *mate = getclient(i);
        if(!mate) continue;
        vec gap = vec(mate->o).sub(d.o);
        float offset = gap.dot(lateral);
        if(gap.squaredlen() >= nearest || gap.dot(forward)*d.move < 0 ||
           fabsf(offset) >= d.radius+mate->radius || !visible(d.o,mate->o)) continue;
        nearest = gap.squaredlen();
        side = offset > 0 ? -1 : 1;
    }
    if(!side) return;
    physent probe;
    vec step = vec(forward).mul(d.move).add(vec(lateral).mul(side)).mul(.707107f);
    if(walkableStep(d,step,probe)) d.strafe = side;
}

// When boarding opens, don't double back straight through a pursuing pack.
// Use a short lateral step until the direct lane clears. Keep following
// the map route behind walls or when there is no time for a detour.
static bool skirtPack(const client &c, playerent &d, brain &b, const pressure &p, int now)
{
    if(c.state.health >= 35 || p.count < 2) return false;
    vec to = vec(sg->outbreakexit).sub(c.state.o);
    to.z = 0;
    float gap = to.magnitude();
    if(gap <= 5 || gap > solo_director::defenseClock::RADIUS ||
       gap*100+500 >= outbreak_round::DURATION_MS-now ||
       !visible(d.o,vec(sg->outbreakexit).add(vec(0,0,d.eyeheight)))) return false;
    to.div(gap);
    evade(d,b,p,to,false,now,NULL,BOARD_AROUND_PACK);
    return true;
}

// On a bank or a prop the nearest grid cell can lie beyond a wall. Trace
// walkable ground a step at a time, including stairs, to get back on the grid.
// Only run this search after sustained lack of progress.
static void detourFromWall(const playerent &d, brain &b, int now)
{
    physent probe;
    probe.type = ENT_CAMERA;
    probe.radius = d.radius;
    probe.eyeheight = d.eyeheight;
    probe.aboveeye = d.aboveeye;
    const vec goal = sg->outbreakexit;
    float best = -1e6f;
    for(int x = -1; x <= 1; ++x) for(int y = -1; y <= 1; ++y)
    {
        if(!x && !y) continue;
        vec step(x,y,0);
        step.normalize();
        probe.o = d.o;
        for(int j = 1; j <= 24; ++j)
        {
            float height = probe.o.z;
            probe.o.add(step);
            if(collide(&probe,true) || fabsf(probe.o.z-height) > 1.25f) break;
            if(j < 12 || j%6) continue;
            float score = j*.5f-probe.o.dist(goal);
            if(horde_routes::node(probe.o) >= 0) score += 15;
            if(score <= best) continue;
            best = score;
            b.detour = probe.o;
            b.detourUntil = now+2200;
        }
    }
}

// A CPU can oscillate between two grid cells without ever looking stationary
// to the short sidestep check. Temporarily route around the failed waypoint.
static int exitStep(client &c, brain &b, int here, int now)
{
    route &path = patrol[c.clientnum];
    if(now >= b.avoidUntil || b.avoided == here || b.avoided == b.goal) b.avoided = -1;
    int next = path.step(here,b.goal,b.avoided);
    if(b.progressAt < 0 || vec(c.state.o).sub(b.anchor).sqrxy() > 12*12)
    {
        b.anchor = c.state.o;
        b.progressAt = now;
    }
    else if(now-b.progressAt >= 3500)
    {
        if(next >= 0 && next != b.goal)
        {
            b.avoided = next;
            b.avoidUntil = now+6000;
            next = path.step(here,b.goal,b.avoided);
        }
        if(next < 0 || !visible(bodypoint(c),nodes[next]) || horde_routes::node(bodypoint(c)) < 0)
            detourFromWall(*getclient(c.clientnum),b,now);
        b.progressAt = now;
        b.anchor = c.state.o;
    }
    if(next >= 0) return next;
    // A narrow passage may be the only connected way out.
    b.avoided = -1;
    return path.step(here,b.goal);
}

// Search only the local, bidirectional Blackwood grid. Prefer a clear first
// step away from the crowd and somewhere nearby teammates can rally.
static int fallbackNode(client &c, const pressure &p, int here, int now)
{
    // Keep the close pressure count local. Check the visible stretch beyond
    // it only when choosing a route, once per actor rather than per node.
    vec hazards[POOL];
    int total = 0;
    const vec eye = getclient(c.clientnum)->o;
    loopi(POOL)
    {
        const infected &w = zombie(i);
        if(!w.hp || eye.squareddist(w.o) > 55*55 || !visible(eye,w.o)) continue;
        vec offset = vec(w.o).sub(c.state.o);
        offset.z = 0;
        hazards[total++] = offset;
    }
    static uchar steps[MAX_NODES];
    static short first[MAX_NODES];
    memset(steps,255,nodecount);
    steps[here] = 0;
    first[here] = queue[0] = here;
    int best = -1;
    float high = -1e6f;
    const bool exit = outbreak_round::exit_open(now);
    vec objective = exit ? vec(sg->outbreakexit).sub(c.state.o) : vec(0,0,0);
    objective.z = 0;
    objective.div(max(1.f,objective.magnitude()));
    vec away(0,0,0);
    loopi(p.count)
    {
        vec v = vec(c.state.o).sub(zombie(p.ids[i]).o);
        v.z = 0;
        away.add(v.div(max(v.sqrxy(),1.f)));
    }
    away.div(max(.001f,away.magnitude()));
    // Prefer one visible squadmate's escape lane. Check sight once, outside
    // the route search. Keep hazards and reachable first steps in the score.
    // Followers already use the standing leader's squad marker to
    // regroup. Prefer a safe flank back toward it when separated.
    client *leader = !exit && !ob_browser_map::rogues ? squadleader(c) : NULL;
    float spread = leader ? c.state.o.dist(leader->state.o) : 0;
    int rally = -1;
    if(!exit && !ob_browser_map::rogues) for(int i = humanPlayers; i < clients.length() && i < SLOTS; ++i)
    {
        const brain &mate = minds[i];
        if(i == c.clientnum || mate.fallback < 0 || now >= mate.regroupUntil ||
           !rescueteam(c,*clients[i]) || !available(clients[i]) ||
           solo_director::conduct[i].level(now) == solo_safety::DISTRUST ||
           c.state.o.squareddist(clients[i]->state.o) > 42*42 || !visible(eye,bodypoint(*clients[i]))) continue;
        rally = mate.fallback;
        break;
    }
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
        if(exit) score += 1.25f*delta.dot(objective);
        vec direction = vec(delta).div(range);
        loopi(total)
        {
            float along = hazards[i].dot(direction);
            if(along <= 0) continue;
            float gap = vec(hazards[i]).sub(vec(direction).mul(min(along,range))).sqrxy();
            if(gap < 18*18) score -= (18*18-gap)*.08f;
        }
        if(spread > 32 && delta.dot(away) >= 0)
            score += spread - nodes[at].dist(leader->state.o);
        if(rally >= 0 && delta.dot(away) > 0)
        {
            const float gap = nodes[at].dist(nodes[rally]);
            if(gap >= 6) score += max(0.f,32.f-gap);
        }
        if(score>high) { high=score; best=at; }
    }
    return best;
}

// Count the ammunition the bot could fire without stopping to reload.
// A dry rifle with a loaded sidearm is different from a knife-only survivor.
static bool readyForPack(client &c, const pressure &p)
{
    if(c.state.health < 35 || c.state.health+c.state.armour < 60) return false;
    const auto &k = sololoot::kits[c.clientnum];
    if(k.doing != sololoot::READY) return false;
    loopi(2)
    {
        const auto w = i == k.active ? sololoot::current(c) : k.slots[i];
        if(w.type < 0 || w.type == GUN_KNIFE) continue;
        const int rounds = w.type == GUN_SNIPER || w.type == GUN_SHOTGUN ? 1 : 3;
        if(w.mag >= rounds*max(1,p.chasing)) return true;
    }
    return false;
}

static bool withdrawFromHorde(client &c, brain &b, playerent &d, const pressure &p,
                              client *enemy, bool returning, int now, bool board, bool defending,
                              const judgement &style, exitPace pace)
{
    const bool critical = c.state.health < 35 && p.chasing >= 3 && p.contact < 1800;
    // Local dodging is always available. A long retreat is too expensive
    // near the deadline, or once a healthy defender is holding the ring.
    // Before the reveal, finish clearing the pack out to the full sight
    // range. Crossing the inner 25-unit boundary alone is not a safe break.
    if(pace == NO_EXIT && p.closest < 0)
    {
        // Let a separated follower catch up before resuming the route.
        // waitforgroup ends this pause as soon as the formation closes.
        if(b.fallback >= 0) b.waitUntil = now+3000;
        b.retryRetreat = min(b.retryRetreat,now+1200);
    }
    if(board || pace >= COMMIT || (defending && (!critical || pace >= PRESS ||
       solo_director::defense.remaining <= 5000)) || p.closest < 0 || (pace != NO_EXIT && !p.count))
    {
        if(b.fallback >= 0) { b.fallback = -1; b.retarget = b.retryRescue = 0; b.regroup = true; }
        b.regroupUntil = b.retreatUntil = 0;
        if(board || defending || !p.count) b.flankUntil = 0;
        return false;
    }
    const bool armed = readyForPack(c,p);
    int backup = 0;
    if(p.chasing >= 2) loopv(clients) if(readyToCover(c,*clients[i],now))
    {
        ++backup;
        if(pace != NO_EXIT || p.count >= 6) break;
    }
    const bool coveredLane = backup != 0;
    int limit = style.breakAt + int(armed) + int(coveredLane);
    if(pace != NO_EXIT) limit += 1 + int(pace >= ADVANCE);
    const bool imminent = p.distance < 10 || p.contact < 1000;
    // A supported rifle line can backpedal and keep firing on a small
    // group. A charge, crossfire or an imminent bite breaks that line.
    if(pace == NO_EXIT && armed && !enemy && backup >= 2 && p.count < 6 &&
       p.contact > 600 && p.distance >= 8)
    {
        bool commonOnly = true;
        loopi(p.count) if(zombie(p.ids[i]).kind != WALKER) commonOnly = false;
        if(commonOnly) limit += backup;
    }
    const bool overwhelmed = critical || (p.chasing >= limit && (pace == NO_EXIT || imminent)) ||
        (p.count >= 6 && (imminent || (pace == NO_EXIT && p.chasing >= 2))) ||
        (!armed && p.chasing >= 2 && imminent);
    // A retreat has one deadline, even if the same pack is still present.
    // Resume the route before another fallback can start. In extraction,
    // leave immediately when the close threat has cleared.
    if(b.fallback >= 0 && (now >= b.regroupUntil ||
       (pace != NO_EXIT && (!overwhelmed || now >= b.retreatUntil || b.retreatUntil-now > 2500))))
    {
        b.fallback = -1;
        b.regroupUntil = b.retreatUntil = b.retarget = 0;
        b.regroup = true;
    }
    const bool start = b.fallback < 0 && now >= b.retryRetreat;
    // Sample the lane again as new packs come into view. A route change
    // must not keep extending the original retreat deadline.
    if(overwhelmed && (start || (b.fallback >= 0 && now < b.retreatUntil && now >= b.retarget)))
    {
        const int here=horde_routes::node(bodypoint(c));
        int site = here<0 ? -1 : fallbackNode(c,p,here,now);
        if(site>=0)
        {
            b.fallback=site;
            if(start)
            {
                // Fleeing is not a failed approach. Keep known bad pickups
                // blocked, but start a fresh progress clock on the next search.
                b.search.target = -1;
                b.abandoned=c.state.o;
                const int duration = pace == NO_EXIT ? style.retreatMs+(coveredLane ? 0 : 1000) :
                                     pace == APPROACH ? 2500 : pace == ADVANCE ? 1600 : 900;
                b.retreatUntil=now+duration;
                b.regroupUntil=b.retreatUntil+(pace == NO_EXIT ? 4000 : 0);
                b.retryRetreat=b.regroupUntil+(pace == NO_EXIT ? 3000 : 6000);
            }
            b.retarget=now+900;
            b.flankUntil=b.hearduntil=0;
        }
    }
    if(b.fallback<0) return false;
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
    int focus = -1;
    float range = 13;
    loopi(p.count)
    {
        const int id = p.ids[i];
        const infected &w = zombie(id);
        if(w.focus != c.clientnum || covered(c,id,now)) continue;
        float gap = d.o.dist(w.o);
        if(gap < range) { focus = id; range = gap; }
    }
    // Cover an exposed casualty while moving, without overriding a close
    // pursuer or direct return fire.
    if(focus < 0 && !returning && p.assist >= 0 && p.distance >= 8 &&
       clients[zombie(p.assist).focus]->life.bleedend) focus = p.assist;
    infected *close = focus>=0 ? &zombie(focus) : NULL;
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
    if(!arrived || p.distance<10 || control[c.clientnum].acid>=0)
    {
        // During a long retreat, keep a visible armed teammate within reach
        // when the pack still leaves a choice of safe directions.
        playerent *support = NULL;
        if(!ob_browser_map::rogues && pace==NO_EXIT && !enemy && p.count && p.distance>=8 &&
           p.attacking<0 && control[c.clientnum].acid<0)
        {
            float best = 32*32;
            loopv(clients)
            {
                client &mate = *clients[i];
                if(!rescueteam(c,mate) || !available(&mate)) continue;
                float gap = mate.state.o.squareddist(c.state.o);
                if(gap <= 8*8 || gap >= best || !readyToCover(c,mate,now)) continue;
                support = getclient(i);
                best = gap;
            }
        }
        evade(d,b,p,toward,true,now,NULL,FREE_MOVE,support);
    }
    decide(c,b,now,rally ? "regroup" : "escape horde",p,
           gun==GUN_KNIFE ? 0 : c.state.mag[gun]+c.state.ammo[gun]);
    return true;
}
