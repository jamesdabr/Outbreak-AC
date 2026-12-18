// Included in namespace solo after the Blackwood navigation helpers.
enum { WALKER, STALKER, SCREAMER, BRUTE, APEX, WALKER_HP = 54, WALKER_CAP = 32, POOL = WALKER_CAP+1 };
struct infected : farmhand_actor
{
    int hp = 0, kind = WALKER, variant = 0, focus = -1;
    int think = 0, strike = 0, cooldown = 0, forget = 0, distantSince = 0;
    int removeAt = 0;
    bool falling() const { return !hp && lastmillis < removeAt; }
    vec aim = vec(0,0,0);
    enum { DETOUR_LIMIT = 14 };
    vec detour[DETOUR_LIMIT];
    int turns = 0, retry = 0;
    route path;
};
static infected &zombie(int index)
{
    // Delay playerent construction until weapon definitions are initialized.
    static infected pool[POOL];
    return pool[index];
}
static bool apexused;
static int laststep, nextscan;

void resetinfected()
{
    loopi(SLOTS) minds[i].hearduntil = 0;
    loopi(POOL) zombie(i).hp = zombie(i).removeAt = 0;
    apexused = false;
    nextscan = laststep = 0;
}

static bool available(client *c)
{
    return outbreakfreshposition(c) && !c->life.locked() && !c->outbreakextracted;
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
    w.turns = w.retry = 0;
    w.target = foot;
    w.target.z += 3;
    w.focus = w.waypoint = -1;
    w.forget = now + 30000;
    w.distantSince = 0;
    w.think = 0;
}

static bool deploy(int kind, int id, int owner, int now)
{
    if(!clients.inrange(owner) || !available(clients[owner])) return false;
    if(kind == -1)
    {
        if(id < 0 || id >= WALKER_CAP) return false;
        infected &w = zombie(id);
        if(!w.hp || w.forget > now || w.strike) return false;
        investigate(w, clients[owner]->state.o, now);
        return true;
    }
    if(kind < WALKER || kind > APEX || (kind == APEX && (apexused || !outbreak_round::exit_open(now)))) return false;
    int slot = kind == WALKER ? 0 : WALKER_CAP;
    const int end = kind == WALKER ? WALKER_CAP : POOL;
    while(slot < end && (zombie(slot).hp || zombie(slot).falling())) ++slot;
    if(slot == end) return false;
    infected &w = zombie(slot);
    w.eyeheight = w.maxeyeheight = kind == APEX ? 8 : kind == BRUTE ? 6.1f : 4.5f;
    w.radius = kind == APEX ? 1.65f : kind == BRUTE ? 1.4f : 1.f;
    if(!safesite(id, owner, w.eyeheight + w.aboveeye)) return false;
    w.o = nodes[id]; w.o.z = w.eyeheight;
    w.vel = vec(0,0,0);
    if(collide(&w, true) || w.path.step(id, nearest(clients[owner]->state.o)) < 0) return false;
    static const int health[] = {WALKER_HP, 66, 110, 176, 352};
    w.kind = kind;
    w.hp = health[kind];
    w.removeAt = 0;
    w.variant = (id + slot) % (sizeof(outbreak_layout::walker_models)/sizeof(const char *));
    w.strike = w.cooldown = 0;
    w.clip = ANIM_IDLE;
    w.since = lastmillis;
    investigate(w, clients[owner]->state.o, now);
    if(kind == APEX) apexused = true;
    return true;
}

// Never reclaim an actor in sight, mid-strike, or near a survivor. The
// Director uses the same fresh positions for retirement and deployment.
static bool reclaim(infected &w, int id, int now)
{
    if(w.strike || w.focus >= 0 || !EM_ASM_INT({
        return Module.director.distant($0,$1);
    }, w.o.x, w.o.y))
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
        int offered[9] = {};
        // Rotate the first anchor instead of always using the human.
        loopv(clients)
        {
            int owner = (i + now/3000) % clients.length();
            if(!available(clients[owner])) continue;
            const vec &foot = clients[owner]->state.o;
            int sector = int(foot.x*3/1024) + 3*int(foot.y*3/1024);
            if(sector < 0 || sector >= 9 || offered[sector] >= 12) continue;
            int start = (now/1000*137 + i*739) % nodecount;
            int tested = 0;
            for(int j = 0; j < nodecount && tested < 64 && offered[sector] < 12; ++j)
            {
                int node = (start + j*97) % nodecount;
                const vec &p = nodes[node];
                if(p.squareddist(foot) > 90*90) continue;
                ++tested;
                if(!safesite(node, owner, 6)) continue;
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
        if(deploy(kind, id, owner, now)) EM_ASM({ Module.director.accept($0); }, i);
    }
    EM_ASM({ Module.director.finish(); });
}

static void hurtinfected(infected &w, int damage, const vec &noise)
{
    w.hp = max(0, w.hp-damage);
    if(!w.hp)
    {
        w.strike = 0;
        w.animate(ANIM_DEATH);
        w.removeAt = lastmillis + 4000;
    }
    else if(!w.strike) investigate(w, noise, sg->gamemillis);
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
    hurtinfected(*hit, guns[shot.gun].damage, c.state.o);
    return true;
}

static void track(infected &w, int now)
{
    w.think = now + 240;
    float best = w.kind == WALKER ? 48 : 68;
    w.focus = -1;
    loopv(clients)
    {
        if(!available(clients[i])) continue;
        vec eye(clients[i]->state.o); eye.z += 3;
        float distance = eye.dist(w.o);
        if(distance >= best || !visible(w.o,eye)) continue;
        w.focus = i;
        best = distance;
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
            w.waypoint = w.waypoint == goal || w.focus >= 0 ? -1 : w.path.step(w.waypoint,goal);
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

static void moveinfected(int now)
{
    const int elapsed = clamp(now-laststep,0,250);
    laststep = now;
    loopi(POOL)
    {
        infected &w = zombie(i);
        if(!w.hp) continue;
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
                if(!available(clients[j]) || (w.kind != APEX && j != w.focus)) continue;
                vec eye(clients[j]->state.o); eye.z += 3;
                vec origin(w.o); origin.z = 3;
                if(origin.dist(eye) <= reach && visible(origin,eye) && (!ranged || w.target.dist(eye) < 3))
                    serverdamage(clients[j], NULL, damage[w.kind], GUN_PISTOL, false);
            }
            w.cooldown = now + (w.kind == WALKER ? 1050 : 1700);
        }
        if(now >= w.think) track(w, now);
        if(now >= w.forget)
        {
            w.turns = 0;
            w.animate(ANIM_IDLE);
            continue;
        }
        if(w.focus >= 0 && vec(w.target).sub(w.o).sqrxy() <= (reach-.35f)*(reach-.35f))
        {
            w.turns = 0;
            vec facing = vec(w.target).sub(w.o);
            w.yaw = atan2f(facing.y,facing.x)/RAD + 90;
            if(now >= w.cooldown)
            {
                w.strike = now + (w.kind == APEX ? 900 : ranged ? 650 : 400);
                w.animate(ranged ? ANIM_JUMP : ANIM_ATTACK);
            }
            else w.animate(ANIM_IDLE);
            continue;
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
                w.animate(ANIM_IDLE);
                break;
            }
            w.yaw = atan2f(delta.y,delta.x)/RAD + 90;
            const float step = min(left, min(dist, pace.speed*.025f));
            if(!advance(w,delta.div(dist),step))
            {
                w.turns = 0;
                if(now >= w.retry)
                {
                    w.retry = now + 240;
                    if(detour(w)) continue;
                }
                if(w.waypoint < 0) w.waypoint = nearest(vec(w.o.x,w.o.y,0));
                w.think = 0;
                w.animate(ANIM_IDLE);
                break;
            }
            w.animate(pace.clip);
            left -= step;
        }
    }
}
