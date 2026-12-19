// Blackwood's embedded server only. Resolve the entire squad against one
// post-combat snapshot so a pending redeployment cannot prevent a wipe.
#include "soloreturn.h"
namespace solo_life
{
    enum { DOWN_HEALTH = 50, BLEED = -10, WIPE = -11, NO_HELP = -12 };

    static void retire(client &c)
    {
        c.life.redeployAt = 0;
        c.life.eliminated = true;
        solo_director::leavePact(c.clientnum);
        solo_event("out", c.clientnum, c.clientnum, 0, 0);
    }

    static void die(client &c, bool wiped)
    {
        const int cn = c.clientnum;
        const bool finished = c.state.health <= 0;
        const int actor = finished ? c.life.finisher : c.life.downer;
        const bool unassisted = ob_browser_map::rogues && sg->gamemillis < c.life.bleedend;
        const int cause = finished ? c.life.finishSource : wiped ? WIPE : unassisted ? NO_HELP : BLEED;
        if(finished && !solorogue(cn) && !solorogue(actor) && clients.inrange(actor) && team_isactive(clients[actor]->team) && team_isactive(c.team))
            solo_director::recordAggression(team_base(clients[actor]->team),team_base(c.team),true);
        // Capture membership at the down. An enemy execution belongs to
        // the executioner. Bleed, wipe and infected finishes retain the downer.
        const int responsible = friendlyDown[cn];
        friendlyDown[cn] = -1;
        solo_event("death", actor, cn, wiped || sololives(cn) == 1 ? 0 : sololives(cn), cause);
        if(responsible >= 0 && (!finished || actor < 0) && !solorogue(responsible))
        {
            client &offender = *clients[responsible];
            const int count = ++betrayals[responsible];
            if(count == 1) solo_director::incident(responsible,cn,true);
            if(count == 2)
            {
                stopassisting(offender);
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
        const int due = solo_return::deadline(sg->gamemillis);
        if((!ob_browser_map::rogues && (solorogue(cn) || wiped)) || !due) retire(c);
        else
        {
            c.life.redeployAt = due;
            solo_event("queued", cn, cn, due - sg->gamemillis, sololives(cn));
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
        solo_event("redeploy", c.clientnum, c.clientnum, sololives(c.clientnum), 0);
    }

    static bool update()
    {
        bool changed = false, wiped[OUTBREAK_TEAM_COUNT] = {};
        // Resolve deaths before releasing any queued survivor. A finish can
        // turn the last standing teammate Rogue in this very tick.
        for(int pass = 0; pass < 2; ++pass)
        {
            bool standing[OUTBREAK_TEAM_COUNT] = {};
            loopv(clients)
            {
                const client &c = *clients[i];
                if(!solorogue(i) && c.type != ST_EMPTY && c.isauthed && team_isactive(c.team) && !c.outbreakextracted &&
                   !c.life.locked() && c.state.state == CS_ALIVE) standing[team_base(c.team)] = true;
            }
            loopv(clients)
            {
                client &c = *clients[i];
                if(c.type == ST_EMPTY || !c.isauthed || !team_isactive(c.team) ||
                   (!c.life.bleedend && !c.life.redeployAt)) continue;
                if(ob_browser_map::rogues)
                {
                    // A partner can save a downed Rogue, but survival of a
                    // partner is never a condition for an early return.
                    const int mate=solopartner(i);
                    const bool help=clients.inrange(mate) && !clients[mate]->life.locked() &&
                        !clients[mate]->outbreakextracted && clients[mate]->state.state==CS_ALIVE;
                    if(c.life.bleedend && (!help || c.state.health<=0 || sg->gamemillis>=c.life.bleedend))
                        die(c,false);
                    else if(pass && c.life.redeployAt && sg->gamemillis>=c.life.redeployAt) redeploy(c);
                    else continue;
                    changed=true;
                    continue;
                }
                const int team = team_base(c.team);
                const bool lost = solorogue(i) || !standing[team];
                if(!solorogue(i) && lost && !wiped[team])
                {
                    solo_event("wipe", -1, -1, team, 0);
                    wiped[team] = true;
                }
                if(c.life.bleedend && (lost || c.state.health <= 0 || sg->gamemillis >= c.life.bleedend))
                    die(c,lost);
                else if(c.life.redeployAt && lost) retire(c);
                else if(pass && c.life.redeployAt && sg->gamemillis >= c.life.redeployAt) redeploy(c);
                else continue;
                changed = true;
            }
        }
        return changed;
    }
}
