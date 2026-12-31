// Included inside the Blackwood Solo namespace after navigation and tactics.
static int rogueStart(client &c)
{
    const auto &pads=outbreak_layout::active_starts().rogue;
    static_assert(sizeof(pads)/sizeof(pads[0])==solo_pacts::PLAYERS, "Missing independent starts");
    const int home=roguePads[c.clientnum];
    if(c.life.slot<0) return c.life.slot=home;

    // Prefer the home pad for a new life. If it is occupied, use another
    // clear nav pad. During a pact prefer a safe return near the partner.
    const int mate=solopartner(c.clientnum);
    const bool together=clients.inrange(mate) && available(clients[mate]);
    int best=home;
    float high=-1e9f;
    loopi(solo_pacts::PLAYERS)
    {
        const auto &p=pads[i];
        const vec point(p.x,p.y,p.z);
        float clearance=65;
        loopvj(clients)
        {
            const client &other=*clients[j];
            if(&other==&c || other.state.state!=CS_ALIVE || other.outbreakextracted) continue;
            float gap=point.dist(other.state.o);
            if(j!=mate || gap<6) clearance=min(clearance,gap);
        }
        loopj(POOL) if(zombie(j).hp) clearance=min(clearance,point.dist(zombie(j).o));
        float score=clearance*30-(together ? point.dist(clients[mate]->state.o) : i==home ? 0.f : 80.f);
        if(score>high) { high=score; best=i; }
    }
    return c.life.slot=best;
}

static bool canPact(int a, int b, int now, int range)
{
    if(!clients.inrange(a) || !clients.inrange(b) || !pacts.willing(a,b,now) ||
       !available(clients[a]) || !available(clients[b]) ||
       control[a].slot>=0 || control[b].slot>=0) return false;
    const vec from=bodypoint(*clients[a]), to=bodypoint(*clients[b]);
    return from.squareddist(to)<=range*range && visible(from,to);
}

static void joinPact(int a,int b,int now)
{
    if(!pacts.join(a,b,now)) return;
    const int ids[] = {a,b};
    for(int id : ids)
    {
        brain &m=minds[id];
        m.hearduntil=m.retarget=m.formationAt=m.think=0;
    }
    solo_director::pactEvent("pact",a,b);
}

static void updatePacts(int now)
{
    if(!ob_browser_map::rogues || now>=outbreak_round::DURATION_MS) return;
    // Each human sees only the offer under their own crosshair. A pact
    // between two human survivors needs an explicit request from both.
    bool reserved[SLOTS] = {};
    static int acceptedUntil[SLOTS] = {}, target[SLOTS] = {}, senderLife[SLOTS] = {}, targetLife[SLOTS] = {};
    loopj(humanPlayers)
    {
        int requested=EM_ASM_INT({
            if(Module.requests) return Module.requests[$0];
            const id=Module.pactRequest ?? -1;
            Module.pactRequest=-1;
            return id;
        },j);
        int offer=-1;
        if(solopartner(j)<0 && available(clients[j]))
        {
            const float yaw=(getclient(j)->yaw-90)*RAD;
            const vec forward(cosf(yaw),sinf(yaw),0);
            seatContest local;
            local.checkSeats(*clients[j],now);
            float best=.82f;
            loopv(clients) if(i!=j && (i<humanPlayers || independentPlans[i].style!=AGGRESSIVE) &&
                              canPact(j,i,now,solo_pacts::RANGE))
            {
                vec delta=vec(clients[i]->state.o).sub(clients[j]->state.o);
                // Keep CPU offers consistent with the truce in hostile().
                if(i>=humanPlayers && local.scarce(*clients[i])) continue;
                float score=forward.dot(delta)/max(.01f,sqrtf(delta.sqrxy()));
                if(score>best) { best=score; offer=i; }
            }
            if(requested>=0 && requested==offer)
            {
                acceptedUntil[j]=now+5000;
                target[j]=offer;
                senderLife[j]=clients[j]->state.lifesequence;
                targetLife[j]=clients[offer]->state.lifesequence;
                if(offer>=humanPlayers || (acceptedUntil[offer]>now && target[offer]==j &&
                   senderLife[offer]==targetLife[j] && targetLife[offer]==senderLife[j]))
                {
                    joinPact(j,offer,now);
                    acceptedUntil[j]=0;
                    if(offer<humanPlayers) acceptedUntil[offer]=0;
                    offer=-1;
                }
            }
        }
        if(offer>=0) reserved[offer]=true;
#ifdef OUTBREAK_AUTHORITY
        EM_ASM({ Module.onPact($0,$1,$2); },offer,solopartner(j),j);
#else
        EM_ASM({ if(Module.onPact) Module.onPact($0,$1); },offer,solopartner(j));
#endif
    }

    // Some cautious and objective-driven survivors pair up after meeting.
    // They never recruit the human automatically or steal the current offer.
    if(now<nextPair || now<30000 || outbreak_round::exit_open(now)) return;
    nextPair=now+2000;
    for(int i=humanPlayers;i<clients.length();i++)
    {
        if(reserved[i] || !seeksPartner(i) || solopartner(i)>=0) continue;
        for(int j=i+1;j<clients.length();j++)
            if(!reserved[j] && seeksPartner(j) && canPact(i,j,now,18))
            {
                joinPact(i,j,now);
                break;
            }
    }
}
