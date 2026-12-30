// Blackwood only. Resolve the whole spread before applying damage so a
// pellet that kills the front target cannot let the rest pass through it.
static void fireShotgun(client &shooter, shotevent &shot)
{
    const vec from(shot.from), to(shot.to);
    if(from.squareddist(to) < .0001f) return;
    const int count = 3*SGRAYS;
    vec rays[count];
    sololoot::shotgunRays(shooter.clientnum == 0 ? shot.id : -1,from,to,rays);
    struct pattern
    {
        int target, pellets, weight, head;
        vec impact;
    };
    pattern hits[count];
    int used = 0;
    // The stock V-19 distributes its damage across three concentric rings.
    const int weights[] = {SGCOdmg, SGCMdmg, SGCCdmg};
    loopk(count)
    {
        const vec ray = vec(rays[k]).sub(from);
        int target = -1;
        float best = 1.001f, t;
        loopi(POOL)
        {
            infected &w = zombie(i);
            if(!w.hp || !infectedintersection(from,rays[k],w,t) || t >= best) continue;
            best = t;
            target = i;
        }
        loopv(clients)
        {
            if(i == shooter.clientnum || !attackable(clients[i]) || !getclient(i) ||
               !infectedintersection(from,rays[k],*getclient(i),t) || t >= best) continue;
            best = t;
            target = POOL+i;
        }
        if(target < 0) continue;
        vec impact = vec(ray).mul(best).add(from), clipped(impact);
        intersectgeometry(from,clipped);
        sololoot::clipShot(from,clipped);
        if(clipped.squareddist(impact) > .0001f) continue;
        int index = 0;
        while(index < used && hits[index].target != target) ++index;
        if(index == used) hits[used++] = {target,0,0,0,impact};
        pattern &hit = hits[index];
        hit.pellets++;
        hit.weight += weights[k/SGRAYS];
        if(target < POOL && hitsHead(zombie(target),from,ray,best)) hit.head += weights[k/SGRAYS];
    }
    bool confirm = false, headshot = false;
    loopi(used)
    {
        const pattern &hit = hits[i];
        const bool infectedHit = hit.target < POOL;
        const int cn = hit.target-POOL;
        const vec &center = infectedHit ? zombie(hit.target).o : getclient(cn)->o;
        const int bonus = from.dist(center) <= SGDMGDISTB/10.f ? SGDMGBONUS : 0;
        // Each infected head pellet earns double its ring damage. The stock
        // point-blank bonus applies only once per target.
        int damage = int(ceilf((hit.weight+hit.head)*SGDMGTOTAL/(1000.f*SGRAYS)))+bonus;
        vec dir = vec(center).sub(from);
        if(infectedHit)
        {
            infected &w = zombie(hit.target);
            const bool head = hit.head*2 > hit.weight;
            if(!head && w.kind == BRUTE && dir.x*sinf(w.yaw*RAD)-dir.y*cosf(w.yaw*RAD) < 0)
                damage = damage*3/4;
            hurtinfected(w,damage,shooter.state.o,shooter.clientnum,&hit.impact,head,shot.millis);
            confirm = true;
            headshot |= head;
        }
        else
        {
            client &victim = *clients[cn];
            const int before = victim.state.health;
            const bool rival = !rescueteam(victim,shooter);
            dir.div(max(dir.magnitude(),.001f));
            serverdamage(&victim,&shooter,damage,GUN_SHOTGUN,hit.pellets == count,dir);
            if(rival && victim.state.health < before) confirm = true;
        }
    }
    if(confirm && shooter.clientnum < humanPlayers) solo_event("confirm",shooter.clientnum,-1,int(headshot),GUN_SHOTGUN);
}
