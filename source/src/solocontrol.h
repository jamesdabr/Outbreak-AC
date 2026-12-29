// Blackwood Solo only. A physical restraint owns one survivor and one
// infected slot. Acid is a floor hazard, never a second movement multiplier.
struct restraint
{
    int slot = -1, until = 0, immune = 0, taps = 0, started = 0, acid = -1, acidTick = 0;
    float speed = 1;
};
static restraint control[SLOTS];
struct acidpool
{
    int until = 0;
    vec foot = vec(0,0,0);
};
static acidpool pools[PREDATOR_CAP];

static void releasehold(int cn, int now)
{
    restraint &r = control[cn];
    if(r.slot < 0) return;
    infected &w = zombie(r.slot);
    solo_event("released",-r.slot-1,cn,now-r.started,w.kind);
    w.held = -1;
    w.think = 0;
    w.cooldown = now+1700;
    if(w.hp) w.animate(ANIM_IDLE);
    r.slot = -1;
    r.immune = now+3500;
    r.speed = r.acid >= 0 ? .65f : 1.f;
}

static bool restrain(int slot, int cn, int now)
{
    if(cn < 0 || cn >= SLOTS || !clients.inrange(cn) || !available(clients[cn])) return false;
    restraint &r = control[cn];
    infected &w = zombie(slot);
    if(r.slot >= 0 || r.immune > now || w.held >= 0 || !w.hp) return false;
    const bool pin = w.kind == STALKER;
    r.slot = slot;
    r.started = now;
    r.until = now+(pin ? 4000 : 2000);
    r.taps = 0;
    r.speed = pin ? 0 : .5f;
    w.held = w.focus = cn;
    w.animate(ANIM_ATTACK);
    if(!cn) EM_ASM({ Module.shakes=0; });
    solo_event("restrained",-slot-1,cn,r.until-now,w.kind);
    return true;
}

static void infectedhit(int slot, int cn, int damage)
{
    solo_attacker = -(slot+1);
    solo_attackkind = -(zombie(slot).kind+1);
    serverdamage(clients[cn],NULL,damage,GUN_PISTOL,false);
    solo_attacker = solo_attackkind = 0;
}

static void updatecontrol(int now)
{
    loopi(SLOTS)
    {
        restraint &r = control[i];
        const bool active = clients.inrange(i) && available(clients[i]);
        int acid = -1;
        if(active) loopj(PREDATOR_CAP)
        {
            if(now >= pools[j].until) continue;
            const vec delta = vec(clients[i]->state.o).sub(pools[j].foot);
            if(delta.sqrxy() <= 16 && fabsf(delta.z) < 1.25f) { acid = WALKER_CAP+j; break; }
        }
        if(acid != r.acid)
        {
            if(acid >= 0) solo_event("acid",-acid-1,i,1,SCREAMER);
            r.acid = acid;
        }
        if(acid >= 0 && now >= r.acidTick)
        {
            r.acidTick = now+1000;
            infectedhit(acid,i,6);
        }
        if(r.slot >= 0)
        {
            infected &w = zombie(r.slot);
            if(active && w.kind == CRAWLER && w.hp && now < r.until)
            {
                // Drag the attached Crawler with the ankle, stopping at cover.
                vec delta = vec(clients[i]->state.o).sub(w.o);
                delta.z = 0;
                const float gap = delta.magnitude();
                if(gap>2 && gap<6)
                {
                    delta.div(gap);
                    w.yaw = atan2f(delta.y,delta.x)/RAD+90;
                    for(float left=gap-2; left>.01f; left-=.25f)
                        if(!advance(w,delta,min(.25f,left))) break;
                }
            }
            if(w.kind == STALKER && (humanPlayers == 1 || i >= humanPlayers))
                r.taps = i ? (now-r.started)/650 : EM_ASM_INT({ return Module.shakes|0; });
            if(!active || !available(clients[i]) || !w.hp || now >= r.until || r.taps >= 4 ||
               !inreach(w,*clients[i],5)) releasehold(i,now);
        }
        r.speed = r.slot >= 0 ? (zombie(r.slot).kind == STALKER ? 0.f : .5f) : acid >= 0 ? .65f : 1.f;
    }
}

// Call nearby common infected to a fixed position. Their own perception
// takes over on the next scan. No additional population is created here.
static void rally(infected &caller, int now)
{
    int moved = 0;
    loopi(WALKER_CAP)
    {
        infected &w = zombie(i);
        if(!w.hp || w.held >= 0 || w.strike || w.o.dist(caller.o)>65 || w.focus >= 0) continue;
        investigate(w,vec(caller.target).sub(vec(0,0,3)),now);
        if(++moved >= (caller.kind == APEX ? 12 : 6)) break;
    }
    if(caller.kind == SCREAMER) EM_ASM({
        if(Module.director) Module.director.scream($0,$1,$2);
    },now,caller.target.x,caller.target.y);
    solo_event("rally",-int(&caller-&zombie(0))-1,caller.focus,moved,caller.kind);
}

static void warning(infected &w, int cn, int slot, int now)
{
    solo_event("attempt",-slot-1,cn,1,w.kind);
    if(w.kind == WALKER || !player1 || player1->state != CS_ALIVE) return;
    const float volume = 1-w.o.dist(player1->o)/52.f;
    if(volume > 0) EM_ASM({
        if(Module.onInfectedCue) Module.onInfectedCue($0,$1,$2,$3,$4);
    },w.kind,cn,volume,int(w.spit),w.strike-now);
}

// A visible, committed pounce. Do not retarget in flight.
static bool pounce(infected &w, int slot, int now, int elapsed)
{
    if(!w.leaping) return false;
    if(now < w.strike) return true;
    w.animate(ANIM_JUMP);
    float left = min(w.travel,elapsed*.021f);
    while(left > .001f)
    {
        float step = min(.25f,left);
        if(!advance(w,w.heading,step)) { w.travel = 0; break; }
        left -= step;
        w.travel -= step;
    }
    if(w.travel > .001f && now < w.strike+650) return true;
    w.strike = w.think = 0;
    w.leaping = false;
    w.nextLeap = now+6500;
    w.cooldown = now+1400;
    if(clients.inrange(w.focus) && available(clients[w.focus]) && inreach(w,*clients[w.focus],4) &&
       restrain(slot,w.focus,now)) return true;
    w.animate(ANIM_PAIN);
    w.recover = now+900;
    return true;
}

static void showcontrol(int now)
{
    const restraint &r = control[0];
    int status = r.slot >= 0 ? zombie(r.slot).kind : r.acid >= 0 ? SCREAMER : -1;
    EM_ASM({ if(Module.onControl) Module.onControl($0,$1,$2); },status,r.taps,max(0,r.until-now));
}
