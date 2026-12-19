// Called only for an opponent the CPU can see. The final exit is public
// before its position or seat count can influence hostility.
static bool hostile(client &c, client &other, float distance, int now, client *&avoid)
{
    if(ob_browser_map::rogues)
    {
        int a=c.clientnum, b=other.clientnum;
        // An attack makes this pair hostile, not everyone wearing that rig.
        if(now<pacts.hostileUntil[a][b] || minds[a].incoming.recent(b,now)) return true;
        int mate=solopartner(a);
        if(mate>=0 && now<pacts.hostileUntil[mate][b]) return true;
        if(outbreak_round::exit_open(now) && solo_director::seats>0 &&
           c.state.o.dist(sg->outbreakexit)<=80 && other.state.o.dist(sg->outbreakexit)<=80)
        {
            int left=0;
            loopv(clients) if(attackable(clients[i])) ++left;
            if(left>solo_director::seats-sg->outbreakwinners) return true;
        }
        if(other.life.bleedend || c.state.health<40 || now<minds[a].retreatUntil) return false;
        int style=independentPlans[a].style;
        // Leave a real opportunity to accept the offer before a firefight.
        if(!b && style!=AGGRESSIVE && pacts.willing(a,0,now)) return false;
        return (style==AGGRESSIVE && distance<28) ||
               (style==OPPORTUNIST && distance<18 && now>=outbreak_round::PHASE_MS);
    }
    if(solorogue(c.clientnum) || solorogue(other.clientnum)) return true;
    const int team = team_base(c.team), foe = team_base(other.team);
    solo_relations::pair &relation = solo_director::relations[team][foe];
    const int style = plans[team].style;
    bool contested = false;
    for(const auto &hub : outbreak_layout::checkpoint_hubs)
    {
        const vec center(hub.x,hub.y,0);
        if(c.state.o.dist(center) < 90 && other.state.o.dist(center) < 90) { contested = true; break; }
    }
    const bool nearExit = outbreak_round::exit_open(now) && solo_director::seats > 0 &&
                          c.state.o.dist(sg->outbreakexit) <= 80 && other.state.o.dist(sg->outbreakexit) <= 80;
    int alive = 0;
    if(nearExit) loopv(clients) if(attackable(clients[i])) ++alive;
    const bool scarce = nearExit && solo_director::seats-sg->outbreakwinners < alive;
    const bool vulnerable = c.state.health < 40 || now < minds[c.clientnum].retreatUntil;
    int reason = solo_relations::assess(relation,now,distance,style == AGGRESSIVE,
        style == OPPORTUNIST,contested,scarce,nearExit,other.life.bleedend != 0,vulnerable,solo_director::standings[foe].level);
    // Avoid initiating another supply fight after early wipes. Direct
    // retaliation, known threats and the final seat contest keep priority.
    if(solo_director::rebuilding && !outbreak_round::exit_open(now) && distance > 10 &&
       (reason == solo_relations::SUPPLIES || reason == solo_relations::ENCOUNTER))
        reason = solo_relations::AVOID;
    // Report stance changes and occasional sightings, not each target scan.
    if(now >= relation.nextReport || (reason != relation.last && now+4000 >= relation.nextReport))
    {
        solo_event("stance",team,foe,reason,int(distance));
        relation.last = reason;
        relation.nextReport = now+5000;
    }
    if(reason == solo_relations::AVOID)
    {
        if(!avoid || distance < c.state.o.dist(avoid->state.o)) avoid = &other;
        return false;
    }
    return reason != solo_relations::PASS;
}
