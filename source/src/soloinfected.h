// Included in namespace solo after the Blackwood navigation helpers.
enum { WALKER, STALKER, SCREAMER, BRUTE, APEX, WALKER_HP = 54, WALKER_CAP = 96, PREDATOR_CAP = 3, POOL = WALKER_CAP+PREDATOR_CAP };
struct infected : farmhand_actor
{
    int hp = 0, kind = WALKER, variant = 0, focus = -1;
    int think = 0, strike = 0, cooldown = 0, forget = 0, distantSince = 0;
    int removeAt = 0, flinchUntil = 0, dodgeUntil = 0, nextDodge = 0;
    enum { HUNT, BRACE, RUSH, RECOVER };
    int bruteState = HUNT, phaseEnd = 0, nextRush = 0, footstep = 0;
    vec heading = vec(0,0,0);
    float flinchSide = 0;
    solo_render::Wounds stains;
    bool falling() const { return !hp && lastmillis < removeAt; }
    vec aim = vec(0,0,0);
    enum { DETOUR_LIMIT = 14 };
    vec detour[DETOUR_LIMIT];
    int turns = 0, retry = 0;
    int movingSince = 0;
    vec movingFrom = vec(0,0,0);
};
static infected &zombie(int index)
{
    // Delay playerent construction until weapon definitions are initialized.
    static infected pool[POOL];
    return pool[index];
}
static bool apexused;
static int laststep, nextscan, firstMover;
static int downSince[SLOTS];

// A reverse route table depends only on the goal. Share it across a wave
// instead of flooding the full grid once per infected pursuing the same goal.
static route paths[SLOTS];
static int nextpath;
static int pathstep(int here, int goal)
{
    loopi(SLOTS) if(paths[i].target == goal) return paths[i].step(here,goal);
    nextpath = (nextpath + 1) % SLOTS;
    return paths[nextpath].step(here,goal);
}

void resetinfected()
{
    loopi(SLOTS) { minds[i].hearduntil = 0; downSince[i] = 0; }
    loopi(SLOTS) paths[i].target = -1;
    nextpath = 0;
    loopi(POOL) zombie(i).hp = zombie(i).removeAt = 0;
    apexused = false;
    nextscan = laststep = firstMover = 0;
}

static bool available(client *c)
{
    return outbreakfreshposition(c) && !c->life.locked() && !c->outbreakextracted;
}

static bool attackable(client *c)
{
    return outbreakfreshposition(c) && !c->outbreakextracted && !c->life.eliminated &&
           c->state.health > 0 && (!c->life.locked() || c->life.bleedend > sg->gamemillis);
}

static vec bodypoint(const client &c)
{
    vec body(c.state.o);
    body.z += c.life.bleedend ? 1.5f : 3.f;
    return body;
}

static bool safesite(int node, int owner, float height)
{
    if(node < 0 || node >= nodecount || !clients.inrange(owner) || !available(clients[owner])) return false;
    vec point(nodes[node]);
    point.z = height;
    if(point.dist(clients[owner]->state.o) > 95) return false;
    loopv(clients)
    {
        client *c = clients[i];
        if(!outbreakfreshposition(c) || c->outbreakextracted) continue;
        vec eye(c->state.o); eye.z += 4.2f;
        if(eye.dist(point) < 32 || visible(eye, point)) return false;
    }
    if(camera1 && visible(camera1->o, point)) return false;
    loopi(POOL) if(zombie(i).hp && zombie(i).o.dist(point) < 5) return false;
    return true;
}

static void investigate(infected &w, const vec &foot, int now)
{
    w.turns = w.retry = w.movingSince = 0;
    w.target = foot;
    w.target.z += 3;
    w.focus = w.waypoint = -1;
    w.forget = now + 30000;
    w.distantSince = 0;
    w.think = 0;
}

// Return the pool slot for attribution. Spawn orders carry a map node ID,
// which cannot be used to join a later hit to the accepted wave.
static int deploy(int kind, int id, int owner, int now)
{
    if(!clients.inrange(owner) || !available(clients[owner])) return -1;
    if(kind == -1)
    {
        if(id < 0 || id >= WALKER_CAP) return -1;
        infected &w = zombie(id);
        if(!w.hp || w.forget > now || w.strike) return -1;
        investigate(w, clients[owner]->state.o, now);
        return id;
    }
    if(kind < WALKER || kind > APEX || (kind == APEX && (apexused || !outbreak_round::exit_open(now)))) return -1;
    int slot = kind == WALKER ? 0 : WALKER_CAP;
    const int end = kind == WALKER ? WALKER_CAP : POOL;
    while(slot < end && (zombie(slot).hp || zombie(slot).falling())) ++slot;
    if(slot == end) return -1;
    infected &w = zombie(slot);
    w.eyeheight = w.maxeyeheight = kind == APEX ? 8 : kind == BRUTE ? 6.1f : 4.5f;
    w.radius = kind == APEX ? 1.65f : kind == BRUTE ? 1.4f : 1.f;
    if(!safesite(id, owner, w.eyeheight + w.aboveeye)) return -1;
    w.o = nodes[id]; w.o.z = w.eyeheight;
    w.vel = vec(0,0,0);
    if(collide(&w, true) || pathstep(id, nearest(clients[owner]->state.o)) < 0) return -1;
    static const int health[] = {WALKER_HP, 120, 160, 350, 1200};
    w.kind = kind;
    w.hp = health[kind];
    w.resetanim();
    w.nocorpse = false;
    w.flinchUntil = w.dodgeUntil = w.nextDodge = 0;
    w.stains.clear();
    w.wounds = NULL;
    w.removeAt = 0;
    w.variant = (id + slot) % (sizeof(outbreak_layout::walker_models)/sizeof(const char *));
    w.strike = w.cooldown = 0;
    w.bruteState = infected::HUNT;
    w.phaseEnd = w.nextRush = w.footstep = 0;
    w.clip = ANIM_IDLE;
    w.since = lastmillis;
    investigate(w, clients[owner]->state.o, now);
    if(kind == APEX) apexused = true;
    return slot;
}

// Allow a Predator that has exhausted its search to release its scarce
// slot outside perception range, subject to the normal visibility checks.
static bool abandoned(const infected &w, int now)
{
    if(w.kind == WALKER || w.forget > now) return false;
    loopv(clients)
    {
        client *c = clients[i];
        if(c->outbreakextracted || c->life.eliminated || c->state.state != CS_ALIVE) continue;
        if(!outbreakfreshposition(c) || vec(c->state.o).sub(w.o).sqrxy() <= 68*68) return false;
    }
    return true;
}

static bool reclaim(infected &w, int id, int now)
{
    if(w.strike || w.focus >= 0 || (!abandoned(w,now) && !EM_ASM_INT({
        return Module.director.distant($0,$1);
    }, w.o.x, w.o.y)))
    {
        w.distantSince = 0;
        return false;
    }
    if(!w.distantSince) w.distantSince = now;
    if(now-w.distantSince < 10000 || (camera1 && visible(camera1->o,w.o))) return false;
    loopv(clients)
    {
        if(!outbreakfreshposition(clients[i]) || clients[i]->outbreakextracted) continue;
        vec eye(clients[i]->state.o); eye.z += 4.2f;
        if(visible(eye,w.o)) return false;
    }
    w.hp = 0;
    EM_ASM({ Module.director.retired($0,$1); }, id, w.kind);
    return true;
}

void directinfected()
{
    const int now = sg->gamemillis;
    int count = 0;
    loopi(POOL)
    {
        infected &w = zombie(i);
        if(!w.hp) continue;
        if(now < outbreak_round::DURATION_MS && reclaim(w,i,now)) continue;
        ++count;
        EM_ASM({ Module.director.actor($0,$1,$2,$3,$4,$5); }, i,w.kind,w.o.x,w.o.y,w.hp,int(w.forget <= now));
    }
    // Nodes are all in the generator's flood from the highway exit. Offer
    // bounded samples around each occupied sector, then validate again on use.
    if(ready && now >= 6000 && now >= nextscan && now < outbreak_round::DURATION_MS && count < POOL)
    {
        nextscan = now + 3000;
        // The Director can accept 16 new spawns at once. Include a few
        // spare candidates and keep exit defenders separate from patrols.
        const int perArea = 20;
        int offered[10] = {};
        static bool proposed[MAX_NODES];
        memset(proposed, 0, nodecount*sizeof(bool));
        // Rotate the first anchor instead of always using the human.
        loopv(clients)
        {
            int owner = (i + now/3000) % clients.length();
            if(!available(clients[owner])) continue;
            const vec &foot = clients[owner]->state.o;
            int sector = int(foot.x*3/1024) + 3*int(foot.y*3/1024);
            if(sector < 0 || sector >= 9) continue;
            if(outbreak_round::exit_open(now) && sg->outbreakexitset && vec(foot).sub(sg->outbreakexit).sqrxy() <= 80*80) sector = 9;
            if(offered[sector] >= perArea) continue;
            int start = (now/1000*137 + i*739) % nodecount;
            int tested = 0;
            for(int j = 0; j < nodecount && tested < 96 && offered[sector] < perArea; ++j)
            {
                int node = (start + j*97) % nodecount;
                const vec &p = nodes[node];
                if(proposed[node] || p.squareddist(foot) > 90*90) continue;
                ++tested;
                if(!safesite(node, owner, 6)) continue;
                proposed[node] = true;
                EM_ASM({ Module.director.site($0,$1,$2,$3); }, node, p.x, p.y, owner);
                ++offered[sector];
            }
        }
    }
    const int orders = EM_ASM_INT({ return Module.director.plan(); });
    if(now < outbreak_round::DURATION_MS) loopi(min(orders, int(POOL)))
    {
        int kind = EM_ASM_INT({ return Module.director.order($0).kind; }, i);
        int id = EM_ASM_INT({ return Module.director.order($0).id; }, i);
        int owner = EM_ASM_INT({ return Module.director.order($0).owner; }, i);
        const int slot = deploy(kind, id, owner, now);
        if(slot >= 0) EM_ASM({ Module.director.accept($0,$1); }, i, slot);
    }
    EM_ASM({ Module.director.finish(); });
}

static void hurtinfected(infected &w, int damage, const vec &noise, int shooter = 0,
                         const vec *impact = NULL, bool headshot = false)
{
    if(!w.hp || damage <= 0) return;
    int target = -int(&w - &zombie(0)) - 1;
    damage = min(w.hp, damage);
    w.hp -= damage;
    solo_event("zombieHit", shooter, target, damage, w.kind);
    // Visual recoil never changes targeting, hitboxes, speed or strike timers.
    const float distance = camera1 ? camera1->o.dist(w.o) : 1e9f;
    const bool showHit = shooter == 0 || distance < 60;
    if(showHit)
    {
        const vec point = impact ? *impact : w.o;
        particle_splash(PART_BLOOD, !w.hp && headshot ? 18 : 5, 380, point);
        if(impact && (distance < 20 || (shooter == 0 && player1->scoping))) w.stains.hit(point);
        w.flinchUntil = lastmillis + 180;
        w.flinchSide = (noise.x-w.o.x)*cosf(w.yaw*RAD) + (noise.y-w.o.y)*sinf(w.yaw*RAD) < 0 ? -1 : 1;
    }
    if(w.hp && impact)
    {
        const int now = sg->gamemillis;
        if(w.kind == STALKER && !w.strike && now >= w.nextDodge)
        {
            w.dodgeUntil = now+300;
            w.nextDodge = now+1600;
        }
        if(w.kind == SCREAMER && w.strike && (headshot || damage >= 30))
        {
            w.strike = w.think = 0;
            w.cooldown = now+1400;
            w.animate(ANIM_IDLE);
        }
    }
    if(!w.hp)
    {
        if(headshot)
        {
            solo_event("headshot", shooter, target, 1, w.kind);
            if(showHit) addgib(&w);
        }
        solo_event("zombieKill", shooter, target, damage, w.kind);
        w.strike = 0;
        w.animate(ANIM_DEATH);
        w.removeAt = lastmillis + 4000;
    }
    else if(!w.strike && w.bruteState == infected::HUNT) investigate(w, noise, sg->gamemillis);
}

// The camera ray already ends at the nearest map surface. Only adjust
// convergence for a body actually under the crosshair, never a nearby one.
void converge(const vec &muzzle, vec &end)
{
    const vec eye = camera1->o, ray = vec(end).sub(eye);
    const float length = ray.magnitude();
    if(length < .01f) return;
    float best = 1.f;
    loopi(POOL)
    {
        infected &w = zombie(i);
        float t;
        if(w.hp && infectedintersection(eye,end,w,t) && t > 0 && t < best) best = t;
    }
    loopv(players)
    {
        playerent *p = players[i];
        vec point;
        if(p && p != player1 && p->state == CS_ALIVE && intersect(p,eye,end,&point))
            best = min(best,eye.dist(point)/length);
    }
    if(best >= 1) return;
    // Go slightly inside the surface to avoid a grazing miss, then continue
    // along that line. The weapon applies spread and clips against cover again.
    vec aim = vec(ray).mul(min(1.f,best+.35f/length)).add(eye).sub(muzzle);
    if(aim.dot(ray) <= 0 || aim.squaredlen() < .001f) return;
    end = aim.normalize().mul(end.dist(muzzle)).add(muzzle);
}

bool hitinfected(client &c, shotevent &shot)
{
    if(shot.gun == GUN_GRENADE || !available(&c)) return false;
    vec from(shot.from), to(shot.to);
    intersectgeometry(from, to);
    float best = 1.001f;
    infected *hit = NULL;
    loopi(POOL)
    {
        infected &w = zombie(i);
        float t;
        if(!w.hp || !infectedintersection(from, to, w, t) || t >= best) continue;
        if(shot.gun == GUN_KNIFE && from.dist(w.o) > 4.5f) continue;
        hit = &w; best = t;
    }
    if(!hit) return false;
    // A nearer survivor consumes the shot through the normal combat path.
    for(int i = 1; i < c.events.length() && c.events[i].type == GE_HIT; ++i)
    {
        int cn = c.events[i].hit.target;
        float t;
        if(clients.inrange(cn) && getclient(cn) && infectedintersection(from,to,*getclient(cn),t) && t < best) return false;
    }
    vec ray = vec(to).sub(from);
    const vec impact = vec(ray).mul(best).add(from);
    // The existing body cylinder still decides the hit. Only a firearm ray
    // passing through the central upper part of it can trigger a headshot.
    vec head(hit->o);
    head.z += hit->aboveeye*.55f;
    const float t = clamp(vec(head).sub(from).dot(ray)/max(ray.squaredlen(),.0001f), best, 1.f);
    const bool headshot = shot.gun != GUN_KNIFE &&
        vec(ray).mul(t).add(from).dist(head) <= hit->radius*.65f;
    int amount = guns[shot.gun].damage;
    if(headshot) amount *= 2;
    else if(hit->kind == BRUTE && shot.gun != GUN_KNIFE &&
            ray.x*sinf(hit->yaw*RAD)-ray.y*cosf(hit->yaw*RAD) < 0) amount = amount*3/4;
    if(c.clientnum == 0) solo_event("confirm",0,-1,int(headshot),shot.gun);
    hurtinfected(*hit, amount, c.state.o, c.clientnum,
                 shot.gun == GUN_KNIFE ? NULL : &impact, headshot);
    return true;
}

static void track(infected &w, int now)
{
    w.think = now + 240;
    const float range = w.kind == WALKER ? 48 : 68;
    float best = range+32;
    w.focus = -1;
    loopv(clients)
    {
        if(!attackable(clients[i])) continue;
        vec eye = bodypoint(*clients[i]);
        float distance = eye.dist(w.o);
        if(distance >= range) continue;
        // Draw pressure toward standing defenders, especially immediately
        // after a down. An abandoned casualty remains a valid target.
        float priority = distance;
        if(clients[i]->life.bleedend)
            priority += i < SLOTS && now-downSince[i] < 7000 ? 24.f : 8.f;
        if(priority >= best || !visible(w.o,eye)) continue;
        w.focus = i;
        best = priority;
        w.target = eye;
        w.forget = now + 7000;
    }
    w.aim = w.target;
    // Follow the graph all the way to each corner. Cutting diagonally to
    // the next nearest node can trap a body against a building or crate.
    if(now < w.forget && (w.waypoint >= 0 || !visible(w.o,w.target)))
    {
        if(w.waypoint < 0) w.waypoint = nearest(vec(w.o.x,w.o.y,0));
        if(vec(nodes[w.waypoint]).sub(w.o).sqrxy() < .25f)
        {
            int goal = nearest(vec(w.target.x,w.target.y,0));
            w.waypoint = w.waypoint == goal || w.focus >= 0 ? -1 : pathstep(w.waypoint,goal);
        }
        if(w.waypoint >= 0) w.aim = nodes[w.waypoint];
    }
}

// The Walker rig uses the pain and jump channels for two faster run cycles.
// Derive the gait from remaining health so losing a target cannot reset it.
struct pursuit
{
    float speed;
    int clip;
};

static pursuit gait(const infected &w)
{
    if(w.kind != WALKER) return {w.kind == STALKER ? 12.f : 7.f, ANIM_RUN};
    if(w.hp <= WALKER_HP/3) return {10.4f, ANIM_JUMP};
    if(w.hp < WALKER_HP) return {8.32f, ANIM_PAIN};
    return {5.2f, ANIM_RUN};
}

// Sight rays can clear a post that blocks a body. Search only after a
// collision, using the same radius, headroom and step rules as movement.
// Keep the short route across perception updates so we finish rounding it.
static bool detour(infected &w)
{
    const int limit = infected::DETOUR_LIMIT, size = 2*limit+1, capacity = 160;
    struct cell { vec pos; int x, y, parent, depth, dir; };
    cell queue[capacity];
    bool seen[size][size] = {};
    const vec start(w.o), velocity(w.vel);
    const bool floor = w.onfloor;
    // A graph node itself can overlap a thin prop.
    const bool bypass = w.focus >= 0 || vec(w.aim).sub(start).sqrxy() < 6.25f;
    const vec goal = bypass ? w.target : w.aim;
    const vec dirs[] = {vec(1,0,0), vec(-1,0,0), vec(0,1,0), vec(0,-1,0)};
    queue[0] = {start, limit, limit, -1, 0, -1};
    seen[limit][limit] = true;
    float best = vec(goal).sub(start).sqrxy();
    const float close = max(0.5f, sqrtf(best)-4);
    int end = 1, winner = 0;
    for(int i = 0; i < end && best > close*close; ++i)
    {
        const cell &from = queue[i];
        if(from.depth == limit || end == capacity) break;
        for(int d = 0; d < 4 && end < capacity; ++d)
        {
            const int x = from.x + int(dirs[d].x);
            const int y = from.y + int(dirs[d].y);
            if(seen[x][y]) continue;
            seen[x][y] = true;
            w.o = from.pos;
            if(!advance(w,dirs[d],1)) continue;
            queue[end] = {w.o, x, y, i, from.depth+1, d};
            float distance = vec(goal).sub(w.o).sqrxy();
            if(distance < best) { best = distance; winner = end; }
            ++end;
        }
    }
    w.o = start;
    w.vel = velocity;
    w.onfloor = floor;
    // Store just the corners, in reverse order.
    for(int i = winner, dir = -1; i > 0; i = queue[i].parent)
    {
        if(queue[i].dir != dir) w.detour[w.turns++] = queue[i].pos;
        dir = queue[i].dir;
    }
    if(w.turns && bypass) w.waypoint = -1;
    return w.turns > 0;
}

// Use the current target and floor for both windup and impact. Infected
// positions are at eye height, whereas server survivor positions are feet.
static bool inreach(const infected &w, const client &victim, float reach)
{
    vec origin(w.o);
    origin.z += 3.f - w.eyeheight;
    vec body = bodypoint(victim);
    return origin.squareddist(body) <= reach*reach && visible(origin,body);
}

static void bruteSound(const infected &w, int cue)
{
    if(!player1 || player1->state != CS_ALIVE) return;
    const float volume = 1-w.o.dist(player1->o)/(cue == 0 ? 32.f : 56.f);
    if(volume > 0) EM_ASM({ if(Module.onBrute) Module.onBrute($0,$1); },cue,volume);
}

// Lock the direction at the roar. A sidestep can evade the entire charge.
static bool bruteAction(infected &w, int slot, int now, int elapsed)
{
    if(w.bruteState == infected::RECOVER)
    {
        if(now < w.phaseEnd) return true;
        w.bruteState = infected::HUNT;
        w.think = 0;
    }
    if(w.bruteState == infected::HUNT)
    {
        if(now >= w.think) track(w,now);
        if(w.focus < 0 || now < w.cooldown) return false;
        vec dir = vec(w.target).sub(w.o);
        dir.z = 0;
        float range = dir.magnitude();
        if(range > 20 || (range > 5 && now < w.nextRush)) return false;
        w.heading = range > .01f ? dir.div(range) : vec(0,1,0);
        w.yaw = atan2f(w.heading.y,w.heading.x)/RAD+90;
        w.turns = w.movingSince = 0;
        w.bruteState = infected::BRACE;
        w.phaseEnd = now + (range > 5 ? 1150 : 700);
        w.waypoint = -1;
        w.animate(range > 5 ? ANIM_CROUCH_IDLE : ANIM_JUMP);
        bruteSound(w,1);
        solo_event("attempt",-(slot+1),w.focus,1,BRUTE);
        // Zero heading marks a stationary ground slam.
        if(range <= 5) w.heading = vec(0,0,0);
        return true;
    }
    if(w.bruteState == infected::BRACE)
    {
        if(now < w.phaseEnd) return true;
        w.bruteState = infected::RUSH;
        w.phaseEnd = now+1250;
        if(w.heading.squaredlen() > 0) w.animate(ANIM_ATTACK);
    }
    bool slam = w.heading.squaredlen() == 0;
    if(!slam)
    {
        for(float travel = elapsed*.016f; travel > 0 && now < w.phaseEnd; )
        {
            const float step = min(.3f,travel);
            if(!advance(w,w.heading,step)) { w.phaseEnd = now; break; }
            travel -= step;
            loopv(clients) if(attackable(clients[i]) && inreach(w,*clients[i],3.2f)) { slam = true; break; }
            if(slam) break;
        }
        if(!slam && now < w.phaseEnd) return true;
        w.nextRush = now+5000;
    }
    bruteSound(w,2);
    bool hit = false;
    if(slam) loopv(clients)
    {
        client &c = *clients[i];
        if(!attackable(&c) || !inreach(w,c,6)) continue;
        vec away = vec(c.state.o).sub(w.o);
        away.z = 0;
        if(away.squaredlen() > .001f) away.normalize();
        away.z = .45f;
        if(playerent *d = getclient(i)) d->vel.add(away.mul(2.2f));
        solo_attacker = -(slot+1);
        solo_attackkind = -(BRUTE+1);
        serverdamage(&c,NULL,28,GUN_PISTOL,false);
        solo_attacker = solo_attackkind = 0;
        hit = true;
    }
    w.bruteState = infected::RECOVER;
    w.phaseEnd = now+(hit ? 950 : 2300);
    w.cooldown = now+1700;
    if(!hit) w.animate(ANIM_PAIN);
    else if(w.heading.squaredlen() > 0) w.animate(ANIM_IDLE);
    return true;
}

static void moveinfected(int now)
{
    const int elapsed = clamp(now-laststep,0,250);
    laststep = now;
    for(int i = 0; i < SLOTS && i < clients.length(); ++i)
    {
        if(!clients[i]->life.bleedend) downSince[i] = 0;
        else if(!downSince[i]) downSince[i] = now;
    }
    // Resume after the last search if a crowd exhausted the previous
    // frame's budget. Low-numbered actors cannot starve the rest.
    int searches = 4;
    const int first = firstMover;
    for(int offset = 0; offset < POOL; ++offset)
    {
        const int i = (first + offset) % POOL;
        infected &w = zombie(i);
        if(!w.hp) continue;
        if(w.kind == BRUTE)
        {
            if(bruteAction(w,i,now,elapsed)) continue;
            if(now >= w.footstep && now < w.forget && vec(w.aim).sub(w.o).sqrxy() > 16)
            {
                w.footstep = now+480;
                bruteSound(w,0);
            }
        }
        const bool ranged = w.kind == SCREAMER;
        const float reach = ranged ? 24 : w.kind == APEX ? 7 : w.kind == BRUTE ? 4 : 3.2f;
        if(w.strike)
        {
            if(now < w.strike) continue;
            w.strike = 0;
            w.think = 0;
            static const int damage[] = {14, 20, 12, 28, 40};
            loopvj(clients)
            {
                if((w.kind != APEX && j != w.focus) || !attackable(clients[j])) continue;
                if(!inreach(w,*clients[j],reach) || (ranged && w.target.dist(bodypoint(*clients[j])) >= 3)) continue;
                solo_attacker = -(i+1);
                solo_attackkind = -(w.kind+1);
                serverdamage(clients[j], NULL, damage[w.kind], GUN_PISTOL, false);
                solo_attacker = solo_attackkind = 0;
            }
            w.cooldown = now + (w.kind == WALKER ? 1050 : 1700);
        }
        if(now >= w.think) track(w, now);
        if(now >= w.forget)
        {
            w.turns = w.movingSince = 0;
            w.animate(ANIM_IDLE);
            continue;
        }
        if(clients.inrange(w.focus) && attackable(clients[w.focus]) && inreach(w,*clients[w.focus],reach-.35f))
        {
            w.turns = w.movingSince = 0;
            w.target = bodypoint(*clients[w.focus]);
            vec facing = vec(w.target).sub(w.o);
            w.yaw = atan2f(facing.y,facing.x)/RAD + 90;
            if(w.kind != BRUTE && now >= w.cooldown)
            {
                w.strike = now + (w.kind == APEX ? 900 : ranged ? 650 : 400);
                w.animate(ranged ? ANIM_JUMP : ANIM_ATTACK);
                solo_event("attempt", -(i+1), w.focus, 1, w.kind);
            }
            else w.animate(ANIM_IDLE);
            continue;
        }
        // A normal corner, attack or completed investigation is not a stall.
        // Measure net displacement to catch repeated back-and-forth retries.
        if(!w.movingSince || vec(w.o).sub(w.movingFrom).sqrxy() > 1.f)
        {
            w.movingSince = now;
            w.movingFrom = w.o;
        }
        else if(now - w.movingSince >= 2000)
        {
            solo_event("stall", -(i+1), w.focus, now-w.movingSince, w.kind);
            w.movingSince = now;
            w.waypoint = -1;
            w.turns = w.retry = w.think = 0;
        }
        const pursuit pace = gait(w);
        float left = elapsed*pace.speed*.001f;
        while(left > 0)
        {
            vec delta = vec(w.turns ? w.detour[w.turns-1] : w.aim).sub(w.o);
            delta.z = 0;
            float dist = delta.magnitude();
            if(dist < (w.turns ? .01f : .4f))
            {
                if(w.turns)
                {
                    if(--w.turns) continue;
                    w.think = 0;
                    break;
                }
                if(w.waypoint >= 0) w.think = 0;
                else w.movingSince = 0;
                w.animate(ANIM_IDLE);
                break;
            }
            w.yaw = atan2f(delta.y,delta.x)/RAD + 90;
            const float step = min(left, min(dist, pace.speed*.025f));
            delta.div(dist);
            if(w.kind == STALKER && now < w.dodgeUntil && !w.turns)
            {
                vec sidestep(-delta.y,delta.x,0);
                if(i & 1) sidestep.mul(-1);
                if(advance(w,sidestep,step)) { w.animate(ANIM_RUN); left -= step; continue; }
                w.dodgeUntil = 0;
            }
            if(!advance(w,delta,step))
            {
                w.turns = 0;
                if(now >= w.retry && searches > 0)
                {
                    if(!--searches) firstMover = (i+1) % POOL;
                    w.retry = now + 240;
                    if(detour(w)) continue;
                    if(w.waypoint < 0) w.waypoint = nearest(vec(w.o.x,w.o.y,0));
                    w.think = 0;
                }
                w.animate(ANIM_IDLE);
                break;
            }
            w.animate(pace.clip);
            left -= step;
        }
    }
}
