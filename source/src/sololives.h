// Blackwood's embedded server only. Resolve the entire squad against one
// post-combat snapshot so a pending redeployment cannot prevent a wipe.
namespace solo_life
{
    enum { DOWN_HEALTH = 50, REDEPLOY_MS = 30000, BLEED = -10, WIPE = -11 };

    static void retire(client &c)
    {
        c.life.redeployAt = 0;
        c.life.eliminated = true;
        solo_event("out", c.clientnum, c.clientnum, 0, 0);
    }

    static void die(client &c, bool wiped)
    {
        const int cn = c.clientnum;
        const bool finished = c.state.health <= 0;
        const int actor = finished ? c.life.finisher : c.life.downer;
        const int cause = finished ? c.life.finishSource : wiped ? WIPE : BLEED;
        if(finished && !solorogue(cn) && !solorogue(actor) && clients.inrange(actor) && team_isactive(clients[actor]->team) && team_isactive(c.team))
            solo_director::recordAggression(team_base(clients[actor]->team),team_base(c.team),true);
        // Capture membership at the down. An enemy execution belongs to
        // the executioner. Bleed, wipe and infected finishes retain the downer.
        const int responsible = friendlyDown[cn];
        friendlyDown[cn] = -1;
        solo_event("death", actor, cn, --c.life.lives, cause);
        if(responsible >= 0 && (!finished || actor < 0) && !solorogue(responsible))
        {
            client &offender = *clients[responsible];
            const int count = ++betrayals[responsible];
            if(count == 1) solo_director::incident(responsible,cn,true);
            if(count == 2)
            {
                stopassisting(offender);
                offender.life.lives = min(offender.life.lives,1);
                loopv(clients) if(clients[i]->life.intent == responsible) clients[i]->life.intent = -1;
            }
            solo_event(count == 2 ? "rogue" : "betrayal",responsible,cn,count,team_base(offender.team));
        }
        stopassisting(c);
        loopv(clients) if(clients[i]->life.intent == cn) clients[i]->life.intent = -1;
        c.life.bleedend = c.life.recoveruntil = 0;
        c.life.helper = -1;
        c.state.deaths++;
        c.events.setsize(0);
        c.position.setsize(0);
        forcedeath(&c);
        c.state.health = 0;
        sololoot::kits[cn] = sololoot::kit();
        const int due = sg->gamemillis + REDEPLOY_MS;
        if(solorogue(cn) || wiped || !c.life.lives || due >= 2*outbreak_round::PHASE_MS) retire(c);
        else
        {
            c.life.redeployAt = due;
            solo_event("queued", cn, cn, REDEPLOY_MS, c.life.lives);
        }
    }

    static void redeploy(client &c)
    {
        c.life.redeployAt = 0;
        // Clear the local spectator lock before the normal spawn packet restores
        // the camera, fresh loadout and life sequence. CPUs spawn synchronously.
        if(!c.clientnum)
        {
            packetbuf p(64, ENET_PACKET_FLAG_RELIABLE);
            putlife(p,c);
            sendpacket(c.clientnum,1,p.finalize());
        }
        sendspawn(&c);
        solo_event("redeploy", c.clientnum, c.clientnum, c.life.lives, 0);
    }

    static bool update()
    {
        bool standing[OUTBREAK_TEAM_COUNT] = {}, wiped[OUTBREAK_TEAM_COUNT] = {};
        loopv(clients)
        {
            const client &c = *clients[i];
            if(!solorogue(i) && c.type != ST_EMPTY && c.isauthed && team_isactive(c.team) && !c.outbreakextracted &&
               !c.life.locked() && c.state.state == CS_ALIVE) standing[team_base(c.team)] = true;
        }
        bool changed = false;
        loopv(clients)
        {
            client &c = *clients[i];
            if(c.type == ST_EMPTY || !c.isauthed || !team_isactive(c.team) ||
               (!c.life.bleedend && !c.life.redeployAt)) continue;
            int team = team_base(c.team);
            if(solorogue(i))
            {
                if(c.life.redeployAt) retire(c);
                else die(c,true);
                changed = true;
                continue;
            }
            if(!standing[team] && !wiped[team])
            {
                solo_event("wipe", -1, -1, team, 0);
                wiped[team] = true;
            }
            if(c.life.redeployAt)
            {
                if(wiped[team] || outbreak_round::exit_open(sg->gamemillis)) retire(c);
                else if(sg->gamemillis >= c.life.redeployAt) redeploy(c);
                else continue;
            }
            else if(wiped[team] || c.state.health <= 0 || sg->gamemillis >= c.life.bleedend)
                die(c, wiped[team]);
            else continue;
            changed = true;
        }
        return changed;
    }
}
