// clientgame.cpp: core game related stuff

#include "cube.h"
#ifdef OUTBREAK_BROWSER_SOLO
#include <emscripten/emscripten.h>
#include "stalker.h"
#include "predator.h"
#endif
#include "outbreaklayout.h"
#include "bot/bot.h"
#include "extractiontest.h"
#if defined(OUTBREAK_NETWORK_CLIENT) && defined(__EMSCRIPTEN__) && !defined(STANDALONE)
#include "browsernet.h"
#include "browsernet_observer.h"
extern ENetPacket *browsernet_take_packet(packetbuf &p);
#endif

int nextmode = 0;   // nextmode becomes gamemode after next map load
VAR(gamemode, 1, 0, 0);
VARP(modeacronyms, 0, 1, 1);

// This prototype never alters remote server combat or the wire protocol.
VAR(outbreak, 0, 0, 1);
bool outbreakaiming = false, outbreakreviving = false;
#if defined(OUTBREAK_NETWORK_CLIENT) && defined(__EMSCRIPTEN__) && !defined(STANDALONE)
bool outbreakactive() { return false; }
#else
bool outbreakactive() { return outbreak && !m_mp(gamemode) && !multiplayer(NULL) && !watchingdemo; }
#endif
// Presentation follows server snapshots; only the server awards extraction.
static bool roundvalid = false, roundexitset = false, roundextracted = false;
static int roundelapsed = 0, roundreceived = 0, roundwinners = 0, roundmarker = 0;
static bool eliminated = false, assisting = false;
static int assisttarget = -1;

bool outbreakeliminated() { return m_fourteam && eliminated; }

static vec roundexit(0, 0, 0);

static void resetoutbreakround()
{
    eliminated = assisting = false;
    assisttarget = -1;
    if(m_fourteam)
    {
        player1->combat.reset();
        loopv(players) if(players[i]) players[i]->combat.reset();
        keym *key = findbindc(SDLK_f);
        if(key && !key->actions[keym::ACTION_DEFAULT][0]) bindkey(key, "outbreakassist");
    }
    roundvalid = roundexitset = roundextracted = false;
    roundelapsed = roundreceived = roundwinners = roundmarker = 0;
}

bool outbreakroundlocked()
{
    return m_fourteam && roundvalid && (eliminated || roundextracted || outbreak_round::phase(roundelapsed) == outbreak_round::RESULTS);
}

void receiveoutbreaklife(ucharbuf &p)
{
    const int cn = getint(p), remaining = getint(p), helper = getint(p), progress = getint(p), health = getint(p);
    if(!m_fourteam || p.overread() || cn < 0 || cn >= MAXCLIENTS || remaining < -1 || remaining > 60000 ||
       helper < -1 || helper >= MAXCLIENTS || progress < 0 || progress > outbreak_round::REVIVE_MS)
    { neterr("Outbreak player state"); return; }
    playerent *d = getclient(cn);
    if(!d) return;
    if(d == player1)
    {
        if(remaining < 0 && !eliminated) showscores(false);
        eliminated = remaining < 0;
        if(eliminated) { assisting = false; assisttarget = -1; }
    }
    d->combat.downed = remaining > 0;
    d->combat.downmillis = totalmillis + remaining;
    d->combat.helper = helper;
    d->combat.revivemillis = totalmillis - progress;
    if(remaining >= 0) { d->health = health; d->armour = 0; }
    if(d == player1 && remaining > 0)
    {
        d->attacking = d->jumpnext = false;
        setscope(false);
    }
}

static bool outbreakallies(playerent *a, playerent *b)
{
#ifdef OUTBREAK_BROWSER_SOLO
    if(solorogue(a->clientnum) || solorogue(b->clientnum))
        return b->clientnum>=0 && solopartner(a->clientnum)==b->clientnum;
#endif
    return isteam(a->team,b->team);
}

static playerent *nearbydowned()
{
    if(player1->state != CS_ALIVE || player1->combat.downed || outbreakroundlocked()) return NULL;
    playerent *nearest = NULL;
    float best = outbreak_round::REVIVE_RANGE;
    loopv(players)
    {
        playerent *d = players[i];
        if(!d || d->state != CS_ALIVE || !d->combat.downed) continue;
        if(!outbreakallies(player1,d)) continue;
        vec delta = vec(d->o).sub(player1->o);
        delta.z += player1->eyeheight - d->eyeheight;
        float distance = delta.magnitude();
        if(distance > outbreak_round::REVIVE_RANGE || (distance > best && d->clientnum != assisttarget)) continue;
        vec end(d->o);
        intersectgeometry(player1->o, end);
        if(end.dist(d->o) > 0.1f) continue;
        if(d->clientnum == assisttarget) return d;
        nearest = d;
        best = distance;
    }
    return nearest;
}

void outbreakassist(bool held) { assisting = held && m_fourteam; }
COMMAND(outbreakassist, "d");

const char *outbreaklifehud()
{
    if(!m_fourteam || !roundvalid || roundelapsed >= outbreak_round::DURATION_MS || roundextracted) return NULL;
    static string line;
#ifdef OUTBREAK_BROWSER_SOLO
    const int wait = soloredeploy(player1->clientnum);
    if(wait > 0)
    {
        formatstring(line)(ob_browser_map::rogues ? "Redeploy in %ds" : "Redeploy in %ds | Keep a teammate standing", (wait+999)/1000);
        return line;
    }
    if(eliminated && ob_browser_map::rogues) return "Eliminated | Waiting for next round";
#endif
    if(eliminated) return player1->spectatemode == SM_DEATHCAM ? "Eliminated | Waiting for next round" : "Eliminated | Watching teammate";
    playerent *d = player1->combat.downed ? player1 : nearbydowned();
    if(d)
    {
        int seconds = max(0, d->combat.downmillis - totalmillis + 999)/1000;
        formatstring(line)("%s | Bleed-out in %ds", d == player1 ? "DOWNED - crawl to a teammate" : d->name, seconds);
        if(d->combat.helper >= 0)
            concatformatstring(line, " | Reviving %d%%", clamp(totalmillis - d->combat.revivemillis, 0, outbreak_round::REVIVE_MS)*100/outbreak_round::REVIVE_MS);
        else if(d != player1) concatstring(line, " | Hold F to revive");
        return line;
    }
#ifdef OUTBREAK_BROWSER_SOLO
    int remaining = solorecovery(player1->clientnum);
    if(remaining > 0)
    {
        formatstring(line)("Weapon ready in %.1fs", (remaining + 99)/100 * .1f);
        return line;
    }
#endif
    if(!roundexitset || player1->state != CS_ALIVE) return NULL;
#ifdef OUTBREAK_BROWSER_SOLO
    return NULL; // The browser projects the revealed exit onto the game view.
#else
    vec delta = vec(roundexit).sub(player1->o);
    int yaw = int(atan2f(delta.y, delta.x)/RAD + 90 - player1->yaw + 1080) % 360;
    static const char *direction[] = { "ahead", "ahead right", "right", "behind right", "behind", "behind left", "left", "ahead left" };
    const char *destination = "Exit";
    formatstring(line)("%s %s | %.0f units", destination, direction[((yaw+22)/45)%8], sqrtf(delta.sqrxy()));
    return line;
#endif
}

#ifdef OUTBREAK_BROWSER_SOLO
void solowaypoint()
{
    if(!roundvalid || !roundexitset || roundextracted || eliminated ||
       player1->state != CS_ALIVE || roundelapsed >= outbreak_round::DURATION_MS)
    {
        EM_ASM({ if(Module.onExitMarker) Module.onExitMarker(null); });
        return;
    }
    vec4 clip;
    vec target(roundexit);
    target.z += 6;
    mvpmatrix.transform(target, clip);
    const vec delta = vec(roundexit).sub(player1->o);
    // Behind the camera, guide the turn instead of mirroring the projection.
    const float x = clip.w > 0.01f ? clip.x/clip.w : (clip.x < 0 ? -2.f : 2.f);
    const float y = clip.w > 0.01f ? clip.y/clip.w : 0.f;
    EM_ASM({ if(Module.onExitMarker) Module.onExitMarker($0, $1, $2); },
           x, y, int(sqrtf(delta.sqrxy()) + 0.5f));
}
#endif

void receiveoutbreakround(ucharbuf &p)
{
    const int duration = getint(p), elapsed = getint(p), exitset = getint(p);
    int coords[3]; loopi(3) coords[i] = getint(p);
    const int extracted = getint(p), winners = getint(p);
    if(p.overread() || !m_fourteam || duration != outbreak_round::PHASE_MS || elapsed < 0 || elapsed > outbreak_round::DURATION_MS ||
       (exitset != 0 && exitset != 1) || (extracted != 0 && extracted != 1) || winners < 0 || (extracted && !winners))
    { neterr("Outbreak round state"); return; }
    const int previous = roundvalid ? outbreak_round::phase(roundelapsed) : -1;
    roundvalid = true;
    roundelapsed = elapsed;
    roundreceived = totalmillis;
    roundexitset = exitset != 0;
    roundextracted = extracted != 0;
    roundwinners = winners;
    loopi(3) roundexit[i] = coords[i]/DMF;
    const int phase = outbreak_round::phase(roundelapsed);
    if(previous != phase)
        conoutf("Outbreak phase: %s", outbreak_round::name(phase));
    if(phase == outbreak_round::RESULTS && previous != phase)
        conoutf("%s | Winners: %d", outbreak_round::result(roundextracted, roundwinners), roundwinners);
}

const char *outbreakroundhud()
{
    if(!m_fourteam) return NULL;
    static string text;
    if(!roundvalid) { copystring(text, "Round starting..."); return text; }
    const int phase = outbreak_round::phase(roundelapsed);
    if(phase == outbreak_round::RESULTS)
    {
        formatstring(text)("%s | Winners: %d", outbreak_round::result(roundextracted, roundwinners), roundwinners);
        return text;
    }
    // Interpolate the digits, but change phases/open the exit only on server acknowledgement.
    const int elapsed = min((phase+1)*outbreak_round::PHASE_MS, roundelapsed + clamp(totalmillis-roundreceived, 0, 2000));
    const int seconds = (outbreak_round::DURATION_MS - elapsed + 999)/1000;
#ifdef OUTBREAK_BROWSER_SOLO
    formatstring(text)("%02d:%02d | %s", seconds/60, seconds%60,
                       roundextracted ? "Extracted" : outbreak_round::name(phase));
#else
    const int phaseleft = ((phase+1)*outbreak_round::PHASE_MS - elapsed + 999)/1000;
    formatstring(text)("%02d:%02d | %s %02d:%02d | %s", seconds/60, seconds%60, outbreak_round::name(phase), phaseleft/60, phaseleft%60,
        roundextracted ? "Extracted - wait for results" : !roundexitset ? (outbreak_layout::configured(getclientmap()) ? "Exit intel at 08:00 remaining" : "Exit not marked") : phase == outbreak_round::EXIT ? "Extraction OPEN" : "Extraction closed");
#endif
    return text;
}

COMMANDF(outbreakroundstatus, "", (void)
{
    const char *text = outbreakroundhud();
    result(text ? text : "Not an Outbreak round");
});

COMMANDF(outbreaksetexit, "", (void)
{
    if(!m_fourteam) { conoutf("Select Outbreak Teams (mode 22) first."); return; }
    addmsg(SV_OUTBREAKEXIT, "r");
});

static void updateoutbreakpresentation()
{
    if(!m_fourteam || !roundvalid) return;
    if(eliminated && !intermission)
    {
        int mode = updatefollowplayer() ? SM_FOLLOW1ST : SM_DEATHCAM;
        if(player1->spectatemode != mode) { player1->spectatemode = mode; showscores(false); }
    }
    playerent *target = assisting ? nearbydowned() : NULL;
    int cn = target ? target->clientnum : -1;
    if(assisttarget != cn)
    {
        assisttarget = cn;
        addmsg(SV_OUTBREAKREVIVE, "ri", cn);
    }
    if(player1->combat.downed || target) player1->attacking = player1->jumpnext = false;
    if(outbreakroundlocked())
    {
        player1->attacking = player1->jumpnext = false;
        player1->move = player1->strafe = 0;
    }
    if(!roundexitset || outbreak_round::phase(roundelapsed) == outbreak_round::RESULTS || lastmillis - roundmarker < 100) return;
    roundmarker = lastmillis;
    loopi(24)
    {
        const float angle = i*2*PI/24;
        vec point(roundexit);
        point.x += 4*cosf(angle); point.y += 4*sinf(angle); point.z += 0.25f;
        particle_splash(outbreak_round::exit_open(roundelapsed) ? 13 : 14, 1, 200, point);
    }
}

// Owner-requested minimal local camera/timer/extraction mock. No network authority.
static extractiontestround extractionround;
static vec extractionzone(0, 0, 0);
static bool extractionzoneplaced = false;
static int extractionmarker = 0;

bool extractiontestactive()
{
    return extractionzoneplaced && !m_mp(gamemode) && !multiplayer(NULL) && !watchingdemo;
}

static bool extractiontestallowed()
{
#if defined(OUTBREAK_NETWORK_CLIENT) && defined(__EMSCRIPTEN__) && !defined(STANDALONE)
    conoutf("Extraction mock requires a native local game; network browser mode is unsupported.");
    return false;
#else
    if(m_mp(gamemode) || multiplayer(NULL) || watchingdemo || editmode ||
       player1->state != CS_ALIVE || !getclientmap()[0])
    {
        conoutf("Load a local bot-mode map, leave edit mode, and spawn before using the extraction mock.");
        return false;
    }
    return true;
#endif
}

COMMANDF(extractiontestzone, "", (void)
{
    if(!extractiontestallowed()) return;
    extractionround.reset();
    extractionzone = player1->o;
    extractionzone.z -= player1->eyeheight;
    extractionzoneplaced = true;
    extractionmarker = 0;
    conoutf("Extraction zone placed here (radius 4). Move away, then /extractionteststart 120.");
});

COMMANDF(extractionteststart, "i", (int *seconds)
{
    if(!extractiontestallowed()) return;
    if(!extractionzoneplaced) { conoutf("Place the zone first with /extractiontestzone."); return; }
    const int duration = *seconds == 0 ? 120 : *seconds;
    if(duration < 1 || duration > 120) { conoutf("Test duration must be 1..120 seconds."); return; }
    if(outbreak) { conoutf("Set /outbreak 0 first; this test does not use the combat/revive prototype."); return; }
    extractionround.start(1, duration*1000);
    setscope(false);
    conoutf("Extraction test started: %d seconds. Enter the green zone to extract.", duration);
});

COMMANDF(extractionteststop, "", (void)
{
    extractionround.reset();
    extractionzoneplaced = false;
    resetcamera();
    conoutf("Extraction test stopped.");
});

const char *extractiontesthud()
{
    static string text;
    if(!extractiontestactive()) return NULL;
    if(extractionround.finished)
        copystring(text, extractionround.won(0) ? "YOU WIN - extracted!" : "EVERYONE LOST - nobody extracted.");
    else if(extractionround.running)
    {
        const int seconds = (extractionround.remaining+999)/1000;
        formatstring(text)("EXTRACTION %02d:%02d | %s", seconds/60, seconds%60,
            extractionround.extracted[0] ? "EXTRACTED - waiting for results" : "Enter the green zone");
    }
    else copystring(text, "Zone ready: move away, then /extractionteststart 120");
    return text;
}

COMMANDF(extractionteststatus, "", (void)
{
    const char *status = extractiontesthud();
    result(status ? status : "Extraction test inactive");
});

static void updateextractiontest(int elapsed)
{
    if(!extractionzoneplaced) return;
    if(!extractiontestactive()) { extractionround.reset(); extractionzoneplaced = false; return; }
    if(editmode) { extractionround.reset(); extractionzoneplaced = false; return; }
    // Local pause freezes this mock's simulation countdown.
    if(!ispaused && !intermission) extractionround.advance(elapsed);
    if(!ispaused && !intermission && extractionround.running)
    {
        vec feet(player1->o);
        feet.z -= player1->eyeheight;
        vec delta(feet);
        delta.sub(extractionzone);
        if(delta.sqrxy() <= 16.0f && fabsf(delta.z) <= 2.0f &&
           extractionround.enter(0, player1->state == CS_ALIVE))
            hudoutf("Extracted! Your win will be recorded when the countdown ends.");
    }
    if(extractionround.extracted[0] || extractionround.finished)
    {
        player1->attacking = player1->jumpnext = false;
        player1->move = player1->strafe = 0;
    }
    if(lastmillis - extractionmarker >= 100)
    {
        extractionmarker = lastmillis;
        loopi(24)
        {
            const float angle = i*2*PI/24;
            vec point(extractionzone);
            point.x += 4*cosf(angle);
            point.y += 4*sinf(angle);
            point.z += 0.25f;
            particle_splash(13, 1, 200, point); // Existing green spawn marker.
        }
    }
}

bool outbreakthirdperson()
{
#if defined(OUTBREAK_NETWORK_CLIENT) && defined(__EMSCRIPTEN__) && !defined(STANDALONE)
    // Presentation only: never enable the offline combat/revive prototype here.
    return !watchingdemo && !editmode && player1->type == ENT_PLAYER && player1->state == CS_ALIVE &&
           player1->spectatemode == SM_NONE && !player1->scoping;
#else
    return (m_fourteam || outbreakactive() || extractiontestactive()) && !editmode && player1->state == CS_ALIVE && !player1->scoping;
#endif
}
COMMANDF(outbreakaim, "i", (int *on) { outbreakaiming = *on != 0 && outbreakactive(); });
COMMANDF(revive, "i", (int *on) { outbreakreviving = *on != 0 && outbreakactive(); });

static bool canrevive(playerent *helper, playerent *target)
{
    if(helper == target || helper->state != CS_ALIVE || helper->combat.downed ||
       !outbreakallies(helper,target) || helper->attacking || helper->weaponsel->reloading ||
       helper->o.dist(target->o) > 6.0f || lastmillis - helper->lastpain < 300 ||
       lastmillis - target->lastpain < 300) return false;
    vec end(target->o);
    intersectgeometry(helper->o, end);
    return end.dist(target->o) < 0.1f;
}

static void updateoutbreakplayer(playerent *p)
{
    if(!p->combat.downed) return;
    if(p->state != CS_ALIVE) { p->combat.reset(); return; }
    // Resolve downed players normally when leaving the prototype, too.
    if(!outbreakactive() || p->combat.expired(lastmillis))
    {
        playerent *actor = getclient(p->combat.attacker);
        p->health = 0;
        p->combat.downed = false;
        dokill(p, actor ? actor : p, false, p->combat.gun);
        return;
    }
    p->attacking = p->jumpnext = false;
    p->move = p->strafe = 0;
    playerent *helper = NULL;
    if(outbreakreviving && canrevive(player1, p)) helper = player1;
    loopv(bots) if(bots[i] && canrevive(bots[i], p) && (!helper || bots[i]->clientnum == p->combat.helper)) helper = bots[i];
    if(!helper) { p->combat.cancelrevive(); return; }
    if(p->combat.revive(lastmillis, helper->clientnum))
    {
        p->health = 40;
        p->armour = 0;
        p->lastpain = lastmillis;
        hudoutf("%s revived %s", colorname(helper), colorname(p));
    }
}

static void updateoutbreak()
{
    if(ispaused || intermission) return;
    updateoutbreakplayer(player1);
    loopv(bots) if(bots[i]) updateoutbreakplayer(bots[i]);
}

flaginfo flaginfos[2];
entitystats_s clentstats;
mapdim_s clmapdims;     // min/max X/Y and delta X/Y and min/max Z

void mode(int *n)
{
    nextmode = *n;
}
COMMAND(mode, "i");

bool intermission = false;
int arenaintermission = 0;
struct serverstate servstate = { 0 };

playerent *player1 = newplayerent();          // our client
vector<playerent *> players;                  // other clients

int lastmillis = 0, totalmillis = 0, skipmillis = 0;
int lasthit = 0;
int curtime = 0;
string clientmap = "";
int spawnpermission = SP_WRONGMAP;
int ispaused = 0;

char *getclientmap() { return clientmap; }

int getclientmode() { return gamemode; }

extern bool sendmapidenttoserver;

void setskin(playerent *pl, int skin, int team)
{
    if(!pl) return;
    pl->setskin(team, skin);
}

bool duplicatename(playerent *d, char *name = NULL)
{
    if(!name) name = d->name;
    if(d!=player1 && !strcmp(name, player1->name) && !watchingdemo) return true;
    if(!strcmp(name, "you")) return true;
    loopv(players) if(players[i] && d!=players[i] && !strcmp(name, players[i]->name)) return true;
    return false;
}

char *colorname(playerent *d, char *name, const char *prefix)
{
    if(!name) name = d->name;
    bool isdname = duplicatename(d, name);
    if(!m_fourteam && name[0] && !isdname && !getigraph(name + 1)) return name;
    static string cname[4];
    string cnum = "";
    static int num = 0;
    num = (num + 1) % 4;
    if(!name[0] || isdname) formatstring(cnum)(" \f6(%d)", d->clientnum);
    if(m_fourteam && team_isactive(d->team))
        formatstring(cname[num])("\fs\f%c[%s]\fr %s%s\fs%s\fr", "3102"[team_base(d->team)], team_string(d->team), prefix, name, cnum);
    else formatstring(cname[num])("%s%s\fs%s\fr", prefix, name, cnum);
    return cname[num];
}

char *colorping(int ping)
{
    static string cping;
    formatstring(cping)("\fs\f%d%d\fr", ping <= 500 ? 0 : ping <= 1000 ? 2 : 3, ping);
    return cping;
}

char *colorpj(int pj)
{
    static string cpj;
    formatstring(cpj)("\fs\f%d%d\fr", pj <= 90 ? 0 : pj <= 170 ? 2 : 3, pj);
    return cpj;
}

const char *highlight(const char *text)
{
    static char result[MAXTRANS + 10];
    const char *marker = getalias("HIGHLIGHT"), *sep = " ,;:!\"'";
    if(!marker || !strstr(text, player1->name)) return text;
    defformatstring(subst)("\fs%s%s\fr", marker, player1->name);
    char *temp = newstring(text);
    char *b, *s = strtok_r(temp, sep, &b), *l = temp, *c, *r = result;
    result[0] = '\0';
    while(s)
    {
        if(!strcmp(s, player1->name))
        {
            if(MAXTRANS - strlen(result) > strlen(subst) + (s - l))
            {
                for(c = l; c < s; c++) *r++ = text[c - temp];
                *r = '\0';
                strcat(r, subst);
            }
            l = s + strlen(s);
        }
        s = strtok_r(NULL, sep, &b);
    }
    if(MAXTRANS - strlen(result) > strlen(text) - (l - temp)) strcat(result, text + (l - temp));
    delete[] temp;
    return *result ? result : text;
}

void ignore(int *cn)
{
    playerent *d = getclient(*cn);
    if(d && d != player1) d->ignored = true;
}
COMMAND(ignore, "i");

void listignored()
{
    string pl;
    pl[0] = '\0';
    loopv(players) if(players[i] && players[i]->ignored) concatformatstring(pl, ", %s", colorname(players[i]));
    if(*pl) conoutf("ignored players: %s", pl + 2);
    else conoutf("no players are ignored");
}
COMMAND(listignored, "");

void clearignored(int *cn)
{
    loopv(players) if(players[i] && (*cn < 0 || *cn == i)) players[i]->ignored = false;
}
COMMAND(clearignored, "i");

void muteplayer(int *cn)
{
    playerent *d = getclient(*cn);
    if(d && d != player1) d->muted = true;
}
COMMAND(muteplayer, "i");

void listmuted()
{
    string pl;
    pl[0] = '\0';
    loopv(players) if(players[i] && players[i]->muted) concatformatstring(pl, ", %s", colorname(players[i]));
    if(*pl) conoutf("muted players: %s", pl + 2);
    else conoutf("no players are muted");
}
COMMAND(listmuted, "");

void clearmuted(char *cn)
{
    loopv(players) if(players[i] && (*cn < 0 || *cn == i)) players[i]->muted = false;
}
COMMAND(clearmuted, "i");

void newname(const char *name)
{
    if(name[0])
    {
        string tmpname;
        filtertext(tmpname, name, FTXT__PLAYERNAME, MAXNAMELEN);
        exechook(HOOK_SP, "onNameChange", "%d \"%s\"", player1->clientnum, tmpname);
        copystring(player1->name, tmpname);//12345678901234//
        if(!player1->name[0]) copystring(player1->name, "unarmed");
        updateclientname(player1);
        addmsg(SV_SWITCHNAME, "rs", player1->name);
    }
    else conoutf("your name is: %s", player1->name);
}
COMMANDN(name, newname, "s");

SVARFF(curname, { curname = exchangestr(curname, player1->name); }, {} );

int teamatoi(const char *name)
{
    return getlistindex(name, teamnames, true, -1);
}

COMMANDF(outbreakteam, "i", (int *number)
{
    if(!m_fourteam) { conoutf("Select Outbreak Teams (mode 22) first."); return; }
    if(*number < 1 || *number > OUTBREAK_TEAM_COUNT) { conoutf("Choose team 1, 2, 3 or 4."); return; }
    addmsg(SV_SWITCHTEAM, "ri", team_frombase(*number - 1));
});

void newteam(char *name)
{
    if(*name)
    {
        int nt = teamatoi(name);
        if(nt == player1->team) return; // same team
        if(!team_isvalid(nt)) { conoutf("\f3\"%s\" is not a valid team name or number", name); return; }
        if(player1->state == CS_EDITING) conoutf("you can't change team while editing");
        else addmsg(SV_SWITCHTEAM, "ri", nt);
    }
    else conoutf("your team is: %s", team_string(player1->team));
}
COMMANDN(team, newteam, "s");

void benchme()
{
    if(team_isactive(player1->team) && servstate.mastermode == MM_MATCH)
        addmsg(SV_SWITCHTEAM, "ri", team_tospec(player1->team));
}
COMMAND(benchme, "");

int _setskin(int s, int t)
{
    setskin(player1, s, t);
    addmsg(SV_SWITCHSKIN, "rii", player1->skin(0), player1->skin(1));
    return player1->skin(t);
}

COMMANDF(skin_cla, "i", (int *s) { intret(_setskin(*s, TEAM_CLA)); });
COMMANDF(skin_rvsf, "i", (int *s) { intret(_setskin(*s, TEAM_RVSF)); });
COMMANDF(skin, "i", (int *s) { intret(_setskin(*s, player1->team)); });

void curmodeattr(char *attr)
{
    if(!strcmp(attr, "fourteams")) { intret(m_fourteam); return; }
    if(!strcmp(attr, "team")) { intret(m_teammode); return; }
    else if(!strcmp(attr, "arena")) { intret(m_arena); return; }
    else if(!strcmp(attr, "flag")) { intret(m_flags_); return; }
    else if(!strcmp(attr, "bot")) { intret(m_botmode); return; }
    intret(0);
}
COMMAND(curmodeattr, "s");

COMMANDF(isclient, "i", (int *cn) { intret(getclient(*cn) != NULL ? 1 : 0); } );
COMMANDF(curmastermode, "", (void) { intret(servstate.mastermode); });
COMMANDF(curautoteam, "", (void) { intret(servstate.autoteam); });
COMMANDF(curpausemode, "", (void) { intret(ispaused); });
COMMANDF(curmap, "", (void) { result(behindpath(getclientmap())); });
COMMANDF(curplayers, "", (void) { intret(players.length() + 1); });
VARP(showscoresondeath, 0, 1, 1);
VARP(autoscreenshot, 0, 0, 1);

void stopdemo()
{
#if defined(OUTBREAK_NETWORK_CLIENT) && defined(__EMSCRIPTEN__) && !defined(STANDALONE)
    browsernet_close(BNE_TARGET); return;
#endif
    if(watchingdemo) enddemoplayback();
    else conoutf("not playing a demo");
}
COMMAND(stopdemo, "");

// macros for playerinfo() & teaminfo(). Use this to replace pstats_xxx ?
#define ATTR_INT(name, attribute)    if(!strcmp(attr, #name)) { intret(attribute); return; }
#define ATTR_FLOAT(name, attribute)  if(!strcmp(attr, #name)) { floatret(attribute); return; }
#define ATTR_STR(name, attribute)    if(!strcmp(attr, #name)) { result(attribute); return; }

void playerinfo(int *cn, const char *attr)
{
    if(!*attr || !attr) return;

    int clientnum = *cn; // get player clientnum
    playerent *p = clientnum < 0 ? player1 : getclient(clientnum);
    if(!p)
    {
        if(!m_botmode && multiplayer(NULL)) // bot clientnums are still glitchy, causing this message to sometimes appear in offline/singleplayer when it shouldn't??? -Bukz 2012may
            conoutf("invalid clientnum cn: %d attr: %s", clientnum, attr);
        return;
    }

    if(p == player1)
    {
        ATTR_INT(magcontent, p->weaponsel->mag);
        ATTR_INT(ammo, p->weaponsel->ammo);
        ATTR_INT(primary, p->primary);
        ATTR_INT(curweapon, p->weaponsel->type);
        ATTR_INT(nextprimary, p->nextprimary);
    }

    if(p == player1
        || (team_base(p->team) == team_base(player1->team) && m_teammode)
        || player1->team == TEAM_SPECT
        || m_coop)
    {
        ATTR_INT(health, p->health);
        ATTR_INT(armour, p->armour);
        ATTR_INT(attacking, p->attacking);
        ATTR_INT(scoping, p->scoping);
        ATTR_FLOAT(x, p->o.x);
        ATTR_FLOAT(y, p->o.y);
        ATTR_FLOAT(z, p->o.z);
    }
    ATTR_STR(name, p->name);
    ATTR_INT(team, p->team);
    ATTR_INT(ping, p->ping);
    ATTR_INT(pj, p->plag);
    ATTR_INT(state, p->state);
    ATTR_INT(role, p->clientrole);
    ATTR_INT(frags, p->frags);
    ATTR_INT(flags, p->flagscore);
    ATTR_INT(deaths, p->deaths);
    ATTR_INT(tks, p->tks);
    ATTR_INT(alive, p->state == CS_ALIVE ? 1 : 0);
    ATTR_INT(spect, p->team == TEAM_SPECT || p->spectatemode == SM_FLY ? 1 : 0);
    ATTR_INT(cn, p->clientnum); // only useful to get player1's client number.
    ATTR_INT(skin_cla, p->skin(TEAM_CLA));
    ATTR_INT(skin_rvsf, p->skin(TEAM_RVSF));
    ATTR_INT(skin, p->skin(player1->team));

    string addrstr;
    iptoa(p->address, addrstr);
    ATTR_STR(ip, addrstr);

    conoutf("invalid attribute: %s", attr);
}

void playerinfolocal(const char *attr)
{
    int cn = -1;
    playerinfo(&cn, attr);
}

COMMANDN(player, playerinfo, "is");
COMMANDN(player1, playerinfolocal, "s");

void teaminfo(const char *team, const char *attr)
{
    if(!team || !attr || !m_teammode) return;
    int t = teamatoi(team); // get player clientnum
    if(!team_isactive(t))
    {
        conoutf("invalid team: %s", team);
        return;
    }
    int t_flags = 0;
    int t_frags = 0;
    int t_deaths = 0;

    string teammembers = "";

    loopv(players) if(players[i] && players[i]->team == t)
    {
        t_frags += players[i]->frags;
        t_deaths += players[i]->deaths;
        t_flags += players[i]->flagscore;
        concatformatstring(teammembers, "%d ", players[i]->clientnum);
    }

    loopv(discscores) if(discscores[i].team == t)
    {
        t_frags += discscores[i].frags;
        t_deaths += discscores[i].deaths;
        t_flags += discscores[i].flags;
    }

    if(player1->team == t)
    {
        t_frags += player1->frags;
        t_deaths += player1->deaths;
        t_flags += player1->flagscore;
        concatformatstring(teammembers, "%d ", player1->clientnum);
    }

    ATTR_INT(flags, t_flags);
    ATTR_INT(frags, t_frags);
    ATTR_INT(deaths, t_deaths);
    ATTR_STR(name, team_string(t));
    ATTR_STR(players, teammembers);
    conoutf("invalid attribute: %s", attr);
}

COMMAND(teaminfo, "ss");

const char *currentserver(int i) // [client version]
{
    static string curSRVinfo;
    // using the curpeer directly we can get the info of our currently connected server
    string r;
    r[0] = '\0';
    if(curpeer)
    {
        switch(i)
        {
            case 1: // IP
            {
                uchar *ip = (uchar *)&curpeer->address.host;
                formatstring(r)("%d.%d.%d.%d", ip[0], ip[1], ip[2], ip[3]);
                break;
            }
            case 2: // HOST
            {
                char hn[1024];
                formatstring(r)("%s", (enet_address_get_host(&curpeer->address, hn, sizeof(hn))==0) ? hn : "unknown");
                break;
            }
            case 3: // PORT
            {
                formatstring(r)("%d", curpeer->address.port);
                break;
            }
            case 4: // STATE
            {
                const char *statenames[] =
                {
                    "disconnected",
                    "connecting",
                    "acknowledging connect",
                    "connection pending",
                    "connection succeeded",
                    "connected",
                    "disconnect later",
                    "disconnecting",
                    "acknowledging disconnect",
                    "zombie"
                };
                if(curpeer->state>=0 && curpeer->state<int(sizeof(statenames)/sizeof(statenames[0])))
                    copystring(r, statenames[curpeer->state]);
                break; // 5 == Connected (compare ../enet/include/enet/enet.h +165)
            }
            // CAUTION: the following are only filled if the serverbrowser was used or the scoreboard shown
            // SERVERNAME
            case 5: { serverinfo *si = getconnectedserverinfo(); if(si) copystring(r, si->name); break; }
            // DESCRIPTION (3)
            case 6: { serverinfo *si = getconnectedserverinfo(); if(si) copystring(r, si->sdesc); break; }
            case 7: { serverinfo *si = getconnectedserverinfo(); if(si) copystring(r, si->description); break; }
            // CAUTION: the following is only the last full-description _seen_ in the serverbrowser!
            case 8: { serverinfo *si = getconnectedserverinfo(); if(si) copystring(r, si->full); break; }
            // just IP & PORT as default response - always available, no lookup-delay either
             default:
            {
                uchar *ip = (uchar *)&curpeer->address.host;
                formatstring(r)("%d.%d.%d.%d %d", ip[0], ip[1], ip[2], ip[3], curpeer->address.port);
                break;
            }
        }
    }
    copystring(curSRVinfo, r);
    return curSRVinfo;
}

COMMANDF(curserver, "i", (int *i) { result(currentserver(*i)); });

COMMANDF(getmode, "i", (int *acr) { result(modestr(gamemode, *acr != 0)); });

void deathstate(playerent *pl)
{
    pl->combat.downed = false;
    pl->combat.cancelrevive();
    pl->state = CS_DEAD;
    pl->spectatemode = SM_DEATHCAM;
    pl->lastdeath = pl->lastpain = lastmillis;
    pl->move = pl->strafe = 0;
    pl->pitch = pl->roll = pl->movroll = pl->effroll = 0;
    pl->attacking = false;
    pl->weaponsel->onownerdies();

    if(pl==player1)
    {
        if(showscoresondeath) showscores(true);
        setscope(false);
        if(editmode) toggleedit(true);
        if(pl->team == TEAM_SPECT) spectatemode(SM_FLY);
        else if(team_isspect(pl->team)) spectatemode(SM_FOLLOW1ST);
        if(pl->spectatemode == SM_DEATHCAM) addmsg(SV_SPECTCN, "ri", (player1->followplayercn = FPCN_DEATHCAM));
    }
    else pl->resetinterp();
}

void spawnstate(playerent *d)              // reset player state not persistent accross spawns
{
    d->respawn();
    d->spawnstate(gamemode);
    if(d==player1)
    {
        setscope(false);
    }
    if(d->deaths==0) d->resetstats();
}

playerent *newplayerent()                 // create a new blank player
{
    playerent *d = new playerent;
    d->lastupdate = totalmillis;
    setskin(d, rnd(6));
    weapon::equipplayer(d); // flowtron : avoid overwriting d->spawnstate(gamemode) stuff from the following line (this used to be called afterwards)
    spawnstate(d);
    return d;
}

botent *newbotent()                 // create a new blank player
{
    botent *d = new botent;
    d->lastupdate = totalmillis;
    setskin(d, rnd(6));
    weapon::equipplayer(d);
    spawnstate(d); // move like above
    int nextcn = 0;
    bool lukin = true;
    while(lukin)
    {
        bool used = nextcn==getclientnum();
        loopv(players) if(!used && players[i]) if(players[i]->clientnum==nextcn) used = true;
        if(!used) lukin = false; else nextcn++;
    }
    loopv(players) if(i!=getclientnum() && !players[i])
    {
        players[i] = d;
        d->clientnum = nextcn;
        return d;
    }
    if(players.length()==getclientnum()) players.add(NULL);
    d->clientnum = nextcn;
    players.add(d);
    return d;
}

void freebotent(botent *d)
{
    loopv(players) if(players[i]==d)
    {
        DELETEP(players[i]);
        players.remove(i);
    }
}

VAR(lastpm, 1, -1, 0);
void zapplayer(playerent *&d)
{
    if(d && d->clientnum == lastpm) lastpm = -1;
    if(d == (playerent *)camera1) resetcamera();
    DELETEP(d);
}

void movelocalplayer()
{
    if(ispaused && player1->state == CS_ALIVE) return;
#ifdef OUTBREAK_BROWSER_SOLO
    // A long frame can require many physics substeps. Share the spatial
    // index across them, after incoming map changes have been processed.
    solo_collision_batch collisions;
#endif
    if(!player1->allowmove())
    {
        if(lastmillis-player1->lastpain<2000)
        {
            player1->move = player1->strafe = 0;
            moveplayer(player1, 10, false);
        }
    }
    else if(!intermission)
    {
#ifdef OUTBREAK_BROWSER_SOLO
        if(ob_browser_map::hunting() && stalker().stage == stalker_actor::PIN)
        {
            player1->vel = vec(0,0,0);
            player1->jumpnext = false;
            return;
        }
        if(ob_browser_map::predator_fight() && predator().burning)
        {
            // Reduce walking speed without modifying persistent movement stats.
            float speed = player1->maxspeed;
            player1->maxspeed *= .55f;
            moveplayer(player1, 10, true);
            player1->maxspeed = speed;
        }
        else
#endif
            moveplayer(player1, 10, true);
        if(!player1->combat.downed) checkitems(player1);
    }
}

// use physics to extrapolate player position
VARP(smoothmove, 0, 75, 100);
VARP(smoothdist, 0, 8, 16);

void predictplayer(playerent *d, bool move)
{
    d->o = d->newpos;
    d->o.z += d->eyeheight;
    d->yaw = d->newyaw;
    d->pitch = d->newpitch;
    if(move)
    {
        moveplayer(d, 1, false);
        d->newpos = d->o;
        d->newpos.z -= d->eyeheight;
    }
    float k = 1.0f - float(lastmillis - d->smoothmillis)/smoothmove;
    if(k>0)
    {
        d->o.add(vec(d->deltapos).mul(k));
        d->yaw += d->deltayaw*k;
        if(d->yaw<0) d->yaw += 360;
        else if(d->yaw>=360) d->yaw -= 360;
        d->pitch += d->deltapitch*k;
    }
}

void moveotherplayers()
{
#ifdef OUTBREAK_BROWSER_SOLO
    if(m_fourteam) return; // CPU movement runs once in the embedded server slice.
#endif
    loopv(players) if(players[i] && players[i]->type==ENT_PLAYER)
    {
        playerent *d = players[i];
        const int lagtime = totalmillis-d->lastupdate;
        if(!lagtime || intermission || ispaused) continue;
        else if(lagtime>1000 && d->state==CS_ALIVE)
        {
            d->state = CS_LAGGED;
            continue;
        }
        if(d->state==CS_ALIVE || d->state==CS_EDITING)
        {
            if(smoothmove && d->smoothmillis>0) predictplayer(d, true);
            else moveplayer(d, 1, false);
        }
        else if(d->state==CS_DEAD && lastmillis-d->lastpain<2000) moveplayer(d, 1, true);
    }
}


bool showhudtimer(int maxsecs, int startmillis, const char *msg, bool flash)
{
    static string str = "";
    static int tickstart = 0, curticks = -1, maxticks = -1;
    int nextticks = (lastmillis - startmillis) / 200;
    if(tickstart!=startmillis || maxticks != 5*maxsecs)
    {
        tickstart = startmillis;
        maxticks = 5*maxsecs;
        curticks = -1;
        copystring(str, "\f3");
    }
    if(curticks >= maxticks) return false;
    nextticks = min(nextticks, maxticks);
    while(curticks < nextticks)
    {
        if(++curticks%5) concatstring(str, ".");
        else
        {
            defformatstring(sec)("%d", maxsecs - (curticks/5));
            concatstring(str, sec);
        }
    }
    if(nextticks < maxticks) hudeditf(HUDMSG_TIMER|HUDMSG_OVERWRITE, "%s", flash ? str : str+2);
    else hudeditf(HUDMSG_TIMER, "%s", msg);
    return true;
}

int lastspawnattempt = 0;

void showrespawntimer()
{
    if(intermission || ispaused || spawnpermission > SP_OK_NUM) return;
    if(m_arena)
    {
        if(!arenaintermission) return;
        showhudtimer(5, arenaintermission, "FIGHT!", lastspawnattempt >= arenaintermission && lastmillis < lastspawnattempt+100);
    }
    else if(player1->state==CS_DEAD && m_flags_ && (!player1->isspectating() || player1->spectatemode==SM_DEATHCAM))
    {
        int secs = 5;
        showhudtimer(secs, player1->lastdeath, "READY!", lastspawnattempt >= arenaintermission && lastmillis < lastspawnattempt+100);
    }
}

struct scriptsleep { int wait, millis; char *cmd; bool persist; };
vector<scriptsleep> sleeps;
sl_semaphore *sleepssemaphore = new sl_semaphore(1, NULL);    // guard the sleeps-vector with a semaphore, so we can add sleeps from other threads

void addsleep(int msec, const char *cmd, bool persist)
{
    sleepssemaphore->wait();
    scriptsleep &s = sleeps.add();
    s.wait = max(msec, 1);
    s.millis = lastmillis;
    s.cmd = newstring(cmd);
    s.persist = persist;
    sleepssemaphore->post();
}

void addsleep_(int *msec, char *cmd, int *persist)
{
    addsleep(*msec, cmd, *persist != 0);
}
COMMANDN(sleep, addsleep_, "isi");

void resetsleep(bool force)
{
    sleepssemaphore->wait();
    loopvrev(sleeps) if(!sleeps[i].persist || force)
    {
        DELSTRING(sleeps[i].cmd);
        sleeps.remove(i);
    }
    sleepssemaphore->post();
}

COMMANDF(resetsleeps, "", (void) { resetsleep(true); });

void updateworld(int curtime, int lastmillis)        // main game update loop
{
#if defined(OUTBREAK_NETWORK_CLIENT) && defined(__EMSCRIPTEN__) && !defined(STANDALONE)
    gets2c();
    if(browsernet_state()!=BN_ACTIVE)
    {
        player1->attacking=player1->jumpnext=false;
        player1->move=player1->strafe=0;
        c2sinfo(player1); // Joining control packets, not positions/actions.
        return;
    }
    physicsframe(); checkweaponstate();
    if(getclientnum()>=0) shoot(player1,worldpos);
    movebounceents(); moveotherplayers(); showrespawntimer();
    movelocalplayer(); c2sinfo(player1);
    // No sleep execution, edit synchronisation, BotManager or updateoutbreak.
#else
    updateoutbreakpresentation();
    updateextractiontest(curtime);
    // process command sleeps
    sleepssemaphore->wait();
    loopv(sleeps)
    {
        if(lastmillis - sleeps[i].millis >= sleeps[i].wait)
        {
            char *cmd = sleeps[i].cmd;
            sleeps[i].cmd = NULL;
            sleeps.remove(i--);
            sleepssemaphore->post();
            execute(cmd);
            delete[] cmd;
            sleepssemaphore->wait();
        }
    }
    sleepssemaphore->post();

    syncentchanges();
    physicsframe();
    if(!m_fourteam) updateoutbreak();
    else if(assisttarget >= 0 || player1->combat.downed) player1->attacking = false;
    checkweaponstate();
    if(getclientnum()>=0) shoot(player1, worldpos);     // only shoot when connected to server
    movebounceents();
    moveotherplayers();
    gets2c();
    updateoutbreakpresentation();
    showrespawntimer();

    // Added by Rick: let bots think
    if(m_botmode) BotManager.Think();

    movelocalplayer();
    c2sinfo(player1);   // do this last, to reduce the effective frame lag
#endif
}

#define SECURESPAWNDIST 15
int spawncycle = -1;
int fixspawn = 2;

// returns -1 for a free place, else dist to the nearest enemy
float nearestenemy(vec place, int team)
{
    float nearestenemydist = -1;
    loopv(players)
    {
        playerent *other = players[i];
        if(!other || isteam(team, other->team)) continue;
        float dist = place.dist(other->o);
        if(dist < nearestenemydist || nearestenemydist == -1) nearestenemydist = dist;
    }
    if(nearestenemydist >= SECURESPAWNDIST || nearestenemydist < 0) return -1;
    else return nearestenemydist;
}

void gotoplayerstart(playerent *d, entity *e)
{
    d->o.x = e->x;
    d->o.y = e->y;
    d->o.z = e->z;
    d->yaw = float(e->attr1) / ENTSCALE10;
    d->pitch = 0;
    d->roll = d->movroll = d->effroll = 0;
}

void findplayerstart(playerent *d, bool mapcenter, int arenaspawn)
{
#ifdef OUTBREAK_BROWSER_SOLO
    if(m_fourteam && ob_browser_map::rogues && !mapcenter && arenaspawn>=0 && arenaspawn<solo_pacts::PLAYERS)
    {
        const auto &p=outbreak_layout::active_starts().rogue[arenaspawn];
        d->o=vec(p.x,p.y,p.z+d->eyeheight);
        d->yaw=atan2f(512.f-p.y,512.f-p.x)/RAD+90;
        d->pitch=d->roll=d->movroll=d->effroll=0;
        entinmap(d);
        exechook(HOOK_SP, "onSpawn", "%d", d->clientnum);
        return;
    }
#endif
    if(m_fourteam && !mapcenter && arenaspawn >= 0 && arenaspawn < 16)
    {
        const int area = arenaspawn / 4;
        const outbreak_layout::point &p = outbreak_layout::start(area, arenaspawn % 4);
        d->o = vec(p.x, p.y, p.z + d->eyeheight);
        d->yaw = outbreak_layout::facing(area);
        d->pitch = d->roll = d->movroll = d->effroll = 0;
        entinmap(d);
        exechook(HOOK_SP, "onSpawn", "%d", d->clientnum);
        return;
    }
    int r = fixspawn-->0 ? 4 : rnd(10)+1;
    entity *e = NULL;
    if(!mapcenter)
    {
        int type = m_teammode && !m_fourteam ? team_base(d->team) : 100;
        if(m_arena && arenaspawn >= 0)
        {
            int x = -1;
            loopi(arenaspawn + 1) x = findentity(PLAYERSTART, x+1, type);
            if(x >= 0) e = &ents[x];
        }
        else if((m_teammode || m_arena) && !m_ktf && !m_fourteam) // ktf uses ffa spawns
        {
            loopi(r) spawncycle = findentity(PLAYERSTART, spawncycle+1, type);
            if(spawncycle >= 0) e = &ents[spawncycle];
        }
        else
        {
            float bestdist = -1;

            loopi(r)
            {
                spawncycle = clentstats.hasffaspawns ? findentity(PLAYERSTART, spawncycle+1, 100) : findentity(PLAYERSTART, spawncycle+1); // if not enough ffa-spawns are available, use all
                if(spawncycle < 0) continue;
                float dist = nearestenemy(vec(ents[spawncycle].x, ents[spawncycle].y, ents[spawncycle].z), d->team);
                if(!e || dist < 0 || (bestdist >= 0 && dist > bestdist)) { e = &ents[spawncycle]; bestdist = dist; }
            }
        }
    }

    if(e)
    {
        gotoplayerstart(d, e);
    }
    else
    {
        d->o.x = d->o.y = (float)ssize/2;
        d->o.z = 4;
    }
    entinmap(d);
    exechook(HOOK_SP, "onSpawn", "%d", d->clientnum);
}

void spawnplayer(playerent *d)
{
#if defined(OUTBREAK_NETWORK_CLIENT) && defined(__EMSCRIPTEN__) && !defined(STANDALONE)
    browsernet_close(BNE_MILESTONE); return; // Real SPAWNSTATE owns network spawning.
#endif
    d->respawn();
    d->spawnstate(gamemode);
    d->state = (d==player1 && editmode) ? CS_EDITING : CS_ALIVE;
    findplayerstart(d);
}

void respawnself()
{
    if(outbreakroundlocked()) return;
    if(extractiontestactive() && (extractionround.running || extractionround.finished)) return;
#if defined(OUTBREAK_NETWORK_CLIENT) && defined(__EMSCRIPTEN__) && !defined(STANDALONE)
    if(browsernet_spawn_request_allowed()) addmsg(SV_TRYSPAWN,"r");
    return;
#endif
    if( m_mp(gamemode) ) addmsg(SV_TRYSPAWN, "r");
    else
    {
        if(team_isspect(player1->team))
        {
            addmsg(SV_SWITCHTEAM, "ri", m_teammode ? teamatoi(BotManager.GetBotTeam()) : rnd(2));
        }
        showscores(false);
        setscope(false);
        lasthit = 0;
        spawnplayer(player1);
        player1->lifesequence++;
        player1->weaponswitch(player1->primweap);
        player1->weaponchanging -= player1->weapons[player1->gunselect]->weaponchangetime/2; // 2011jan16:ft: for a little no-shoot after spawn
    }
}

inline const char * spawn_message()
{
    if (spawnpermission == SP_WRONGMAP)
    {
        // Don't use "/n" within these messages. If you do, the words won't align to the middle of the screen.
        if (securemapcheck(getclientmap()))
        return "3The server will NOT allow spawning or getmap!";   // Also see client.cpp which has a conoutf message
        else return "3You must be on the correct map to spawn. Type /getmap to download it.";
    }
    else if (m_coop) return "3Type /getmap or send a map and vote for it to start co-op edit.";
    else if (multiplayer(NULL)) return "4Awaiting permission to spawn. \f2DON'T PANIC!";
    else return ""; // theres no waiting for permission in sp
    // Despite its many glaring (and occasionally fatal) inaccuracies, AssaultCube itself has outsold the
    // Encyclopedia Galactica because it is slightly cheaper, and because it has the words "Don't Panic"
    // in large, friendly letters.
}

int waiting_permission = 0;

bool tryrespawn()
{
#if defined(OUTBREAK_NETWORK_CLIENT) && defined(__EMSCRIPTEN__) && !defined(STANDALONE)
    if(browsernet_state()!=BN_ACTIVE)
    {
        if(!browsernet_spawn_request_allowed()) return false;
        respawnself(); return true;
    }
#endif
    if(spawnpermission > SP_OK_NUM)
    {
        hudeditf(HUDMSG_TIMER, "\f%s", spawn_message());
    }
    else if(player1->state==CS_DEAD || player1->state==CS_SPECTATE)
    {
        if(team_isspect(player1->team))
        {
            respawnself();
            return true;
        }
        else
        {
            int respawnmillis = player1->lastdeath + (m_arena ? 0 : (m_flags_ ? 5000 : 2000));
            if(lastmillis>respawnmillis)
            {
                player1->attacking = false;
                if(m_arena)
                {
                    if(!arenaintermission) hudeditf(HUDMSG_TIMER, "waiting for new round to start...");
                    else lastspawnattempt = lastmillis;
                    return false;
                }
                if (lastmillis > waiting_permission)
                {
                    waiting_permission = lastmillis + 1000;
                    respawnself();
                }
                else hudeditf(HUDMSG_TIMER, "\f%s", spawn_message());
                return true;
            }
            else lastspawnattempt = lastmillis;
        }
    }
    return false;
}

VARP(hitsound, 0, 0, 2);

// client kill messages
void setkillmessage(const char *gun, bool gib, const char *message)
{
    int guni = getlistindex(gun, gunnames, true, -1);
    if(!valid_weapon(guni))
    {
        conoutf("invalid gun specified");
    }
    else
    {
        defformatstring(aname)("%smessage_%s", gib ? "gib" : "frag", gunnames[guni]);
        if(*message) alias(aname, message);
        const char *res = getalias(aname);
        result(res ? res : killmessages[gib ? 1 : 0][guni]);
    }
}

COMMANDF(fragmessage, "ss", (const char *gun, const char *message) { setkillmessage(gun, false, message); });
COMMANDF(gibmessage, "ss", (const char *gun, const char *message) { setkillmessage(gun, true, message); });

const char *killmessage(int gun, bool gib = false)
{
    if(valid_weapon(gun))
    {
        defformatstring(aname)("%smessage_%s", gib ? "gib" : "frag", gunnames[gun]);
        const char *res = getalias(aname);
        return res ? res : killmessages[gib ? 1 : 0][gun];
    }
    return "";
}

COMMANDF(burstshots, "si", (char *gun, int *shots)
{
    int guni = getlistindex(gun, gunnames, true, -1);
    if(guni >= 0 && guns[guni].isauto)
    {
        if(*shots >= 0) burstshotssettings[guni] = min(*shots, (guns[guni].magsize-1));
        else intret(burstshotssettings[guni]);
    }
    else conoutf("invalid gun specified");
});

// damage arriving from the network, monsters, yourself, all ends up here.

void dodamage(int damage, playerent *pl, playerent *actor, int gun, bool gib, bool local)
{
    if(pl->state != CS_ALIVE || intermission || ispaused) return;
    pl->lastpain = lastmillis;
    playerent *h = player1->isspectating() && player1->followplayercn >= 0 && (player1->spectatemode == SM_FOLLOW1ST || player1->spectatemode == SM_FOLLOW3RD || player1->spectatemode == SM_FOLLOW3RD_TRANSPARENT) ? getclient(player1->followplayercn) : NULL;
    if(!h) h = player1;
    exechook(HOOK_SP, "onHit", "%d %d %d %d %d", actor->clientnum, pl->clientnum, damage, gun, gib ? 1 : 0);

    if(actor==h && pl!=actor)
    {
        if( (hitsound == 1 || (hitsound && h != player1) ) && lasthit != lastmillis) audiomgr.playsound(S_HITSOUND, SP_HIGHEST);
        lasthit = lastmillis;
    }

    if (pl != player1)
    {
        damageeffect(damage, pl);
        audiomgr.playsound(S_PAIN1+rnd(5), pl);
    }

    if(local) damage = pl->dodamage(damage, gun);
    else if(actor==player1)
    {
#ifdef OUTBREAK_BROWSER_SOLO
        // The embedded server identifies unowned infected hits with the
        // victim's ID. Health was applied by SV_DAMAGE, but feedback is local.
        if(pl != player1 || !m_fourteam || !ob_browser_map::checkpoint || ob_browser_map::walkthrough) return;
#else
        return;
#endif
    }

    if(pl == h)
    {
        if(pl != actor) updatedmgindicator(pl, actor->o);
        damageblend(damage, pl);
        pl->damageroll(damage);
    }

    if(pl->health <= 0 && local && outbreakactive() && m_teammode && !gib && pl != actor &&
       team_isactive(pl->team) && pl->combat.down(lastmillis, actor->clientnum, gun))
    {
        pl->health = 1;
        pl->attacking = pl->jumpnext = false;
        pl->move = pl->strafe = 0;
        pl->weaponsel->onownerdies();
        if(pl == player1) setscope(false);
        hudoutf("%s is down! Revive within 20 seconds.", colorname(pl));
        return;
    }
    if(pl->health<=0) { if(local) dokill(pl, actor, gib, gun >= 0 ? gun : actor->weaponsel->type); }
    else if(pl==player1) audiomgr.playsound(S_PAIN6, SP_HIGH);
    else audiomgr.playsound(S_PAIN1+rnd(5), pl);
}

void dokill(playerent *pl, playerent *act, bool gib, int gun)
{
    if(pl->state!=CS_ALIVE || intermission) return;

    exechook(HOOK_SP, "onKill", "%d %d %d %d", act->clientnum, pl->clientnum, gun, gib ? 1 : 0);

    const char *pname = pl == player1 ? "you" : colorname(pl);
    const char *aname = act == player1 ? "you" : colorname(act);
    const char *death = killmessage(gun, gib);
    void (*outf)(const char *s, ...) = (pl == player1 || act == player1) ? hudoutf : conoutf;

    if(pl==act)
    {
        outf("\f2%s suicided%s", pname, pl==player1 ? "!" : "");
    }
    else if(isteam(pl->team, act->team))
    {
        if(pl==player1) outf("\f2you were %s by teammate %s", death, aname);
        else outf("%s%s %s teammate %s", act==player1 ? "\f3" : "\f2", aname, death, pname);
    }
    else
    {
        if(pl==player1) outf("\f2you were %s by %s", death, aname);
        else outf("\f2%s %s %s", aname, death, pname);
    }

    if(pl == act || isteam(pl->team, act->team))
    {
        if(pl != act) act->tks++;
        if(!m_mp(gamemode)) act->frags--;
    }
    else if(!m_mp(gamemode)) act->frags += ( gib && gun != GUN_GRENADE && gun != GUN_SHOTGUN) ? 2 : 1;

    if(gib)
    {
        if(pl!=act && gun == GUN_SNIPER) audiomgr.playsound(S_HEADSHOT, SP_LOW);
        addgib(pl);
    }

    deathstate(pl);
    pl->deaths++;
    audiomgr.playsound(rnd(2) ? S_DIE1 : S_DIE2, pl);
}

void pstat_weap(int *cn)
{
    string weapstring = "";
    playerent *pl = getclient(*cn);
    if(pl) loopi(NUMGUNS) concatformatstring(weapstring, "%s%d %d", strlen(weapstring) ? " " : "", pl->pstatshots[i], pl->pstatdamage[i]);
    result(weapstring);
}

COMMAND(pstat_weap, "i");

VAR(minutesremaining, 1, 0, 0);
VAR(gametimecurrent, 1, 0, 0);
VAR(gametimemaximum, 1, 0, 0);
VAR(lastgametimeupdate, 1, 0, 0);

void silenttimeupdate(int milliscur, int millismax)
{
    lastgametimeupdate = lastmillis;
    gametimecurrent = milliscur;
    gametimemaximum = millismax;
    minutesremaining = (gametimemaximum - gametimecurrent + 60000 - 1) / 60000;
}

void timeupdate(int milliscur, int millismax)
{
    if(ispaused && !m_fourteam) return;
    static int lastgametimedisplay = 0;

    silenttimeupdate(milliscur, millismax);
    int lastdisplay = lastmillis - lastgametimedisplay;
    if(minutesremaining && lastdisplay >= 0 && lastdisplay <= 1000) return; // never suppress the deadline
    lastgametimedisplay = lastmillis;

    if(!minutesremaining)
    {
        intermission = true;
        extern bool needsautoscreenshot;
        if(autoscreenshot) needsautoscreenshot = true;
        player1->attacking = false;
        conoutf("intermission:");
        conoutf("game has ended!");
        consolescores();
        showscores(true);
        player1->type = ENT_CAMERA; // for intermission VP - reset to ENT_PLAYER in startmap
        gotovantagepoint();
        exechook(HOOK_SP_MP, "start_intermission", "");
    }
    else
    {
        extern int gametimedisplay; // only output to console if no hud-clock with game time is being shown
        int sec = 60 - ( (gametimecurrent + ( lastmillis - lastgametimeupdate ) ) / 1000) % 60;
        if(minutesremaining==1)
        {
            audiomgr.musicsuggest(M_LASTMINUTE1 + rnd(2), 70*1000, true);
            hudoutf("%s1 minute left!", sec==60 ? "" : "less than ");
            exechook(HOOK_SP_MP, "onLastMin", "");
        }
        else if(!gametimedisplay) conoutf("time remaining: %d minutes", minutesremaining);
        else clientlogf("time remaining: %d minutes", minutesremaining);
    }
}

playerent *newclient(int cn)   // ensure valid entity
{
    if(cn<0 || cn>=MAXCLIENTS)
    {
        neterr("clientnum");
        return NULL;
    }
    while(cn>=players.length()) players.add(NULL);
    playerent *d = players[cn];
    if(d) return d;
    d = newplayerent();
    players[cn] = d;
    d->clientnum = cn;
    return d;
}

playerent *getclient(int cn)   // ensure valid entity
{
    if(cn == player1->clientnum) return player1;
    return players.inrange(cn) ? players[cn] : NULL;
}

void initclient()
{
    newname("unarmed");
    player1->team = TEAM_SPECT;
}

entity flagdummies[2] = // in case the map does not provide flags
{
    entity(-1, -1, -1, CTF_FLAG, 0, 0, 0, 0),
    entity(-1, -1, -1, CTF_FLAG, 0, 1, 0, 0)
};

void initflag(int i)
{
    flaginfo &f = flaginfos[i];
    f.flagent = &flagdummies[i];
    f.pos = vec(f.flagent->x, f.flagent->y, f.flagent->z);
    f.ack = true;
    f.actor = NULL;
    f.actor_cn = -1;
    f.team = i;
    f.state = m_ktf ? CTFF_IDLE : CTFF_INBASE;
}

void zapplayerflags(playerent *p)
{
    loopi(2) if(flaginfos[i].state==CTFF_STOLEN && flaginfos[i].actor==p) initflag(i);
}

void preparectf(bool cleanonly=false)
{
    loopi(2) initflag(i);
    if(!cleanonly)
    {
        loopv(ents)
        {
            entity &e = ents[i];
            if(e.type==CTF_FLAG)
            {
                e.spawned = true;
                if(e.attr2>=2) { conoutf("\f3invalid ctf-flag entity (%d)", i); e.attr2 = 0; }
                flaginfo &f = flaginfos[e.attr2];
                f.flagent = &e;
                f.pos.x = (float) e.x;
                f.pos.y = (float) e.y;
                f.pos.z = (float) e.z;
            }
        }
    }
}

struct gmdesc { int mode; char *desc; };
vector<gmdesc> gmdescs;

void gamemodedesc(int *modenr, char *desc)
{
    if(!desc) return;
    struct gmdesc &gd = gmdescs.add();
    gd.mode = *modenr;
    gd.desc = newstring(desc);
}

COMMAND(gamemodedesc, "is");

void resetmap(bool mrproper)
{
    resetsleep();
    resetzones();
    clearminimap();
    cleardynlights();
    reseteditor();
    changedents.setsize(0);
    deleted_ents.setsize(0);
    particlereset();
    setmapinfo("", "");
    if(mrproper)
    {
        audiomgr.clearworldsounds();
        setvar("gamespeed", 100);
        setvar("paused", 0);
        setvar("fog", DEFAULT_FOG);
        setvar("fogcolour", DEFAULT_FOGCOLOUR);
        setvar("shadowyaw", DEFAULT_SHADOWYAW);
    }
}

int suicided = -1;

VARP(showmodedescriptions, 0, 1, 1);

void startmap(const char *name, bool reset, bool norespawn)   // called just after a map load
{
    extractionround.reset();
    extractionzoneplaced = false;
    resetoutbreakround();
    player1->type = ENT_PLAYER; // intermission VP requires ENT_CAMERA
    extern bool canceldownloads;
    canceldownloads = false;
    copystring(clientmap, name);
#if defined(OUTBREAK_NETWORK_CLIENT) && defined(__EMSCRIPTEN__) && !defined(STANDALONE)
    sendmapidenttoserver=true;
    if(reset) { player1->startmap(); loopv(players) if(players[i]) players[i]->startmap(); }
    player1->state=CS_SPECTATE; player1->clientrole=CR_DEFAULT;
    if(browsernet_state()==BN_IDLE || browsernet_state()==BN_OPENING || browsernet_state()==BN_OPEN) player1->clientnum=-1;
    player1->attacking=player1->jumpnext=false; player1->move=player1->strafe=0;
    intermission=false; ispaused=0;
    return; // No local respawn/findplayerstart/mapstart sleep fallback.
#endif

    if(norespawn) return;

    sendmapidenttoserver = true;
    if(m_botmode) BotManager.BeginMap(name);
    else kickallbots();
    showmipstats = false;
    clearbounceents();
    preparectf(!m_flags_);
    suicided = -1;
    spawncycle = -1;
    lasthit = 0;
    if(m_valid(gamemode) && !m_mp(gamemode)) respawnself();
    else findplayerstart(player1);
	editingsettingsshowminimal = true; // 1st edittoggle shows edithideentmask(!=0); turned off health pickups last session 2 months ago? now you remember!

    if(!reset) return;

    player1->startmap();
    loopv(players) if(players[i]) players[i]->startmap();
    if(editmode) toggleedit(true);
    intermission = false;
    showscores(false);
    closemenu("Download demo");    // close and reset demo list, because it may be no longer accurate, since a new game has started
    extern void *downloaddemomenu;
    menureset(downloaddemomenu);
    needscoresreorder = true;
    minutesremaining = -1;
    lastgametimeupdate = 0;
    arenaintermission = 0;
    ispaused = 0;
    bool noflags = (m_ctf || m_ktf) && !clentstats.hasflags;
    if(*clientmap) conoutf("game mode is \"%s\"%s", modestr(gamemode, modeacronyms > 0), noflags ? " - \f2but there are no flag bases on this map" : "");

    if(showmodedescriptions && (multiplayer(NULL) || m_botmode))
    {
        loopv(gmdescs) if(gmdescs[i].mode == gamemode) conoutf("\f1%s", gmdescs[i].desc);
    }

    // execute mapstart event once
    const char *mapstartonce = getalias("mapstartonce");
    if(mapstartonce && mapstartonce[0])
    {
        addsleep(0, mapstartonce); // do this as a sleep to make sure map changes don't recurse inside a welcome packet
        // BTW: in v1.0.4 sleep 1 was required to make it work on initial mapload [flowtron:2010jun25]
        alias("mapstartonce", "");
    }
    // execute mapstart event
    const char *mapstartalways = getalias("mapstartalways");
    if(mapstartalways && mapstartalways[0])
    {
        addsleep(0, mapstartalways);
    }
}

void suicide()
{
    if(player1->state == CS_ALIVE && suicided!=player1->lifesequence && !ispaused)
    {
        addmsg(SV_SUICIDE, "r");
        suicided = player1->lifesequence;
    }
}

COMMAND(suicide, "");

// console and audio feedback

void flagmsg(int flag, int message, int actor, int flagtime)
{
    static int musicplaying = -1;
    playerent *act = getclient(actor);
    if(actor != getclientnum() && !act && message != FM_RESET) return;
    bool own = flag == team_base(player1->team);
    bool neutral = team_isspect(player1->team);
    bool firstperson = actor == getclientnum();
    bool teammate = !act ? true : isteam(player1->team, act->team);
    bool firstpersondrop = false;
    defformatstring(ownerstr)("the %s", teamnames[flag]);
    const char *teamstr = m_ktf ? "the" : neutral ? ownerstr : own ? "your" : "the enemy";
    const char *flagteam = (m_ktf && !neutral) ? (teammate ? "your teammate " : "your enemy ") : "";

    exechook(HOOK_SP, "onFlag", "%d %d %d", message, actor, flag);

    switch(message)
    {
        case FM_PICKUP:
            audiomgr.playsound(S_FLAGPICKUP, SP_HIGHEST);
            if(firstperson)
            {
                hudoutf("\f2you have the %sflag", m_ctf ? "enemy " : "");
                audiomgr.musicsuggest(M_FLAGGRAB, m_ctf ? 90*1000 : 900*1000, true);
                musicplaying = flag;
            }
            else hudoutf("\f2%s%s has %s flag", flagteam, colorname(act), teamstr);
            break;

        case FM_LOST:
        case FM_DROP:
        {
            const char *droplost = message == FM_LOST ? "lost" : "dropped";
            audiomgr.playsound(S_FLAGDROP, SP_HIGHEST);
            if(firstperson)
            {
                hudoutf("\f2you %s the flag", droplost);
                firstpersondrop = true;
            }
            else hudoutf("\f2%s %s %s flag", colorname(act), droplost, teamstr);
            break;
        }
        case FM_RETURN:
            audiomgr.playsound(S_FLAGRETURN, SP_HIGHEST);
            if(firstperson) hudoutf("\f2you returned your flag");
            else hudoutf("\f2%s returned %s flag", colorname(act), teamstr);
            break;

        case FM_SCORE:
            audiomgr.playsound(S_FLAGSCORE, SP_HIGHEST);
            if(firstperson)
            {
                hudoutf("\f2you scored");
                if(m_ctf) firstpersondrop = true;
            }
            else hudoutf("\f2%s scored for %s", colorname(act), neutral ? teamnames[act->team] : teammate ? "your team" : "the enemy team");
            break;

        case FM_KTFSCORE:
        {
            audiomgr.playsound(S_KTFSCORE, SP_HIGHEST);
            const char *ta = firstperson ? "you have" : colorname(act);
            const char *tb = firstperson ? "" : " has";
            const char *tc = firstperson ? "" : flagteam;
            int m = flagtime / 60;
            if(m)
                hudoutf("\f2%s%s%s kept the flag for %d min %d s now", tc, ta, tb, m, flagtime % 60);
            else
                hudoutf("\f2%s%s%s kept the flag for %d s now", tc, ta, tb, flagtime);
            break;
        }
        case FM_SCOREFAIL: // sound?
            hudoutf("\f2%s failed to score (own team flag not taken)", firstperson ? "you" : colorname(act));
            break;

        case FM_RESET:
            audiomgr.playsound(S_FLAGRETURN, SP_HIGHEST);
            hudoutf("the server reset the flag");
            firstpersondrop = true;
            break;
    }
    if(firstpersondrop && flag == musicplaying)
    {
        audiomgr.musicfadeout(M_FLAGGRAB);
        musicplaying = -1;
    }
}

void dropflag() { tryflagdrop(true); }
COMMAND(dropflag, "");

char *votestring(int type, const char *arg1, const char *arg2, const char *arg3)
{
    const char *msgs[] = { "kick player %s, reason: %s", "ban player %s, reason: %s", "remove all bans", "set mastermode to %s", "%s autoteam", "force player %s to team %s", "give admin to player %s", "load map %s in mode %s%s%s", "%s demo recording for the next match", "stop demo recording", "clear all demos", "set server description to '%s'", "shuffle teams", "%s the game" };
    const char *msg = msgs[type];
    char *out = newstring(MAXSTRLEN);
    out[MAXSTRLEN] = '\0';
    switch(type)
    {
        case SA_KICK:
        case SA_BAN:
        case SA_FORCETEAM:
        case SA_GIVEADMIN:
        {
            int cn = atoi(arg1);
            playerent *p = getclient(cn);
            if(!p) break;
            if (type == SA_KICK || type == SA_BAN)
            {
                string reason = "";
                if(m_teammode) formatstring(reason)("%s (%d tk%s, ping %d)", arg2, p->tks, p->tks == 1 ? "" : "s", p->ping);
                else formatstring(reason)("%s (ping %d)", arg2, p->ping);
                formatstring(out)(msg, colorname(p), reason);
            }
            else if(type == SA_FORCETEAM)
            {
                int team = atoi(arg2);
                formatstring(out)(msg, colorname(p), team_isvalid(team) ? teamnames[team] : "");
            }
            else formatstring(out)(msg, colorname(p));
            break;
        }
        case SA_MASTERMODE:
            formatstring(out)(msg, mmfullname(atoi(arg1)));
            break;
        case SA_AUTOTEAM:
        case SA_RECORDDEMO:
            formatstring(out)(msg, atoi(arg1) == 0 ? "disable" : "enable");
            break;
        case SA_MAP:
        {
            int n = atoi(arg2);
            string timestr = "";
            if(arg3 && arg3[0])
            {
                int time = atoi(arg3);
                if(time > 0 && time != defaultgamelimit(n)) formatstring(timestr)(" for %d minute%s", time, time == 1 ? "" : "s");
            }

            if ( n >= GMODE_NUM )
            {
                formatstring(out)(msg, arg1, modestr(n-GMODE_NUM, modeacronyms > 0)," (in the next game)", timestr);
            }
            else
            {
                formatstring(out)(msg, arg1, modestr(n, modeacronyms > 0), "", timestr);
            }
            break;
        }
        case SA_SERVERDESC:
            formatstring(out)(msg, arg1);
            break;
        case SA_PAUSE:
            formatstring(out)(msg, atoi(arg1) == 1 ? "pause" : "resume");
            break;
        default:
            formatstring(out)(msg, arg1, arg2);
            break;
    }
    return out;
}

votedisplayinfo *newvotedisplayinfo(playerent *owner, int type, const char *arg1, const char *arg2, const char *arg3)
{
    if(type < 0 || type >= SA_NUM) return NULL;
    votedisplayinfo *v = new votedisplayinfo();
    v->owner = owner;
    v->type = type;
    v->millis = totalmillis + (30+10)*1000;
    char *votedesc = votestring(type, arg1, arg2, arg3);
    copystring(v->desc, votedesc);
    DELETEA(votedesc);
    return v;
}

votedisplayinfo *curvote = NULL, *calledvote = NULL;

void callvote(int type, const char *arg1, const char *arg2, const char *arg3)
{
#if defined(OUTBREAK_NETWORK_CLIENT) && defined(__EMSCRIPTEN__) && !defined(STANDALONE)
    if(browsernet_state()!=BN_ACTIVE) return;
    if(type==SA_MAP || type==SA_RECORDDEMO || type==SA_STOPDEMO || type==SA_CLEARDEMOS) { browsernet_close(BNE_TARGET); return; }
#endif
    if(calledvote) return;
    votedisplayinfo *v = newvotedisplayinfo(player1, type, arg1, arg2, arg3);
    if(v)
    {
        calledvote = v;
        packetbuf p(MAXTRANS, ENET_PACKET_FLAG_RELIABLE);
        putint(p, SV_CALLVOTE);
        putint(p, v->type);
        switch(v->type)
        {
            case SA_KICK:
            case SA_BAN:
                putint(p, atoi(arg1));
                sendstring(arg2, p);
                break;
            case SA_MAP:
                sendstring(arg1, p);
                putint(p, atoi(arg2));
                putint(p, atoi(arg3));
                break;
            case SA_SERVERDESC:
                sendstring(arg1, p);
                break;
            case SA_STOPDEMO:
                // compatibility
                break;
            case SA_REMBANS:
            case SA_SHUFFLETEAMS:
                break;
            case SA_FORCETEAM:
                putint(p, atoi(arg1));
                putint(p, atoi(arg2));
                break;
            case SA_PAUSE:
                putint(p, atoi(arg1));
                break;
            default:
                putint(p, atoi(arg1));
                break;
        }
#if defined(OUTBREAK_NETWORK_CLIENT) && defined(__EMSCRIPTEN__) && !defined(STANDALONE)
        sendpackettoserv(1, browsernet_take_packet(p));
#else
        sendpackettoserv(1, p.finalize());
#endif
        exechook(HOOK_SP_MP, "onCallVote", "%d %d [%s] [%s]", type, player1->clientnum, arg1, arg2);
    }
    else conoutf("\f3invalid vote");
}

void scallvote(int *type, const char *arg1, const char *arg2)
{
    if(type && inmainloop)
    {
        int t = *type;
        switch (t)
        {
            case SA_MAP:
            {
                //FIXME: this stupid conversion of ints to strings and back should
                //  really be replaced with a saner method
                defformatstring(m)("%d", nextmode);
                callvote(t, arg1, m, arg2);
                break;
            }
            case SA_PAUSE:
            {
                if (!arg1 || !isdigit(arg1[0]) || !multiplayer(NULL))
                {
                    if(!multiplayer(NULL))
                        conoutf("\f3pause is not available in singleplayer.");
                    else if (arg1 && !isdigit(arg1[0])) conoutf("\f3invalid vote");
                    break;
                }
                callvote(t, arg1, arg2);
                break;
            }
            case SA_KICK:
            case SA_BAN:
            {
                if (!arg1 || !isdigit(arg1[0]) || !arg2 || strlen(arg2) <= 3 || !multiplayer(NULL))
                {
                    if(!multiplayer(NULL))
                        conoutf("\f3%s is not available in singleplayer.", t == SA_BAN ? "Ban" : "Kick");
                    else if(arg1 && !isdigit(arg1[0])) conoutf("\f3invalid vote");
                    else conoutf("\f3invalid reason");
                    break;
                }
            }
            case SA_FORCETEAM:
            {
                int team = atoi(arg2);
                if(team < 0) arg2 = (team == 0) ? "RVSF" : "CLA";
                // fall through
            }
            default:
                callvote(t, arg1, arg2);
        }
    }
}

int vote(int v)
{
#if defined(OUTBREAK_NETWORK_CLIENT) && defined(__EMSCRIPTEN__) && !defined(STANDALONE)
    if(browsernet_state()!=BN_ACTIVE) return 0;
#endif
    if(!curvote || v < 0 || v >= VOTE_NUM) return 0;
    if(curvote->localplayervoted) { conoutf("\f3you voted already"); return 0; }
    packetbuf p(MAXTRANS, ENET_PACKET_FLAG_RELIABLE);
    putint(p, SV_VOTE);
    putint(p, v);
#if defined(OUTBREAK_NETWORK_CLIENT) && defined(__EMSCRIPTEN__) && !defined(STANDALONE)
    sendpackettoserv(1, browsernet_take_packet(p));
#else
    sendpackettoserv(1, p.finalize());
#endif
    if(!curvote) return 0;
    curvote->stats[v]++;
    curvote->localplayervoted = true;
    return 1;
}

VAR(votepending, 1, 0, 0);

void displayvote(votedisplayinfo *v)
{
    if(!v) return;
    DELETEP(curvote);
    curvote = v;
    conoutf("%s called a vote: %s", v->owner ? colorname(v->owner) : "", curvote->desc);
    audiomgr.playsound(S_CALLVOTE, SP_HIGHEST);
    curvote->localplayervoted = false;
    votepending = 1;
}

void callvotesuc()
{
    if(!calledvote) return;
    displayvote(calledvote);
    calledvote = NULL;
    vote(VOTE_YES); // not automatically done by callvote to keep a clear sequence
}

void callvoteerr(int e)
{
    if(e < 0 || e >= VOTEE_NUM) return;
    conoutf("\f3could not vote: %s", voteerrorstr(e));
    DELETEP(calledvote);
}

void votecount(int v) { if(curvote && v >= 0 && v < VOTE_NUM) curvote->stats[v]++; }
void voteresult(int v)
{
    if(curvote && v >= 0 && v < VOTE_NUM)
    {
        curvote->result = v;
        curvote->millis = totalmillis + 5000;
        conoutf("vote %s", v == VOTE_YES ? "passed" : "failed");
        if(multiplayer(NULL)) audiomgr.playsound(v == VOTE_YES ? S_VOTEPASS : S_VOTEFAIL, SP_HIGH);
        exechook(HOOK_SP_MP, "onVoteEnd", "");
        votepending = 0;
    }
}

void clearvote() { DELETEP(curvote); DELETEP(calledvote); }

const char *modestrings[] =
{
    "tdm", "coop", "dm", "lms", "ts", "ctf", "pf", "btdm", "bdm", "lss",
    "osok", "tosok", "bosok", "htf", "tktf", "ktf", "tpf", "tlss", "bpf", "blss", "btsurv", "btosok"
};

void setnext(char *mode, char *map)
{
    if(!multiplayer(NULL)) { //RR 10/12/12 - Is this the action we want?
        conoutf("You cannot use setnext in singleplayer.");
        return;
    }
    if(!mode || !map) return;
    loopi(GMODE_NUM)
    {
        switch(i)
        {
            case GMODE_COOPEDIT:
            case GMODE_BOTTEAMDEATHMATCH:
            case GMODE_BOTDEATHMATCH:
            case GMODE_BOTONESHOTONEKILL:
            case GMODE_BOTLSS:
            case GMODE_BOTPISTOLFRENZY:
            case GMODE_BOTTEAMONESHOTONKILL:
                continue;
        }
        if(!strcmp(mode, modestrings[i]))
        {
            nextmode=i+GMODE_NUM;
            string nm = ""; itoa(nm, nextmode);
            callvote(SA_MAP, map, nm, "0");
            break;
        }
    }
}
COMMAND(setnext, "ss");

void gonext(int *arg1)
{
#if defined(OUTBREAK_NETWORK_CLIENT) && defined(__EMSCRIPTEN__) && !defined(STANDALONE)
    browsernet_close(BNE_TARGET); return;
#endif
    if(calledvote || !multiplayer(NULL)) return;
    packetbuf p(MAXTRANS, ENET_PACKET_FLAG_RELIABLE);
    putint(p, SV_CALLVOTE);
    putint(p, SA_MAP);
    sendstring("+1", p);
    putint(p, *arg1);
    putint(p, -1);
#if defined(OUTBREAK_NETWORK_CLIENT) && defined(__EMSCRIPTEN__) && !defined(STANDALONE)
    sendpackettoserv(1, browsernet_take_packet(p));
#else
    sendpackettoserv(1, p.finalize());
#endif
}
COMMAND(gonext, "i");

COMMANDN(callvote, scallvote, "iss"); //fixme,ah
COMMANDF(vote, "i", (int *v) { vote(*v); });

void cmd_pause(int* arg1)
{
    if(*arg1 != 0 && *arg1 != 1) return;
    if(servstate.mastermode != MM_MATCH && servstate.mastermode != MM_PRIVATE)
    {
        conoutf("You may only pause the game in mastermode private or match.");
        return;
    }
    defformatstring(m)("%d", *arg1);
    callvote(SA_PAUSE, m, "-1", "0");
}
COMMANDN(pause, cmd_pause, "i");

void cleanplayervotes(playerent *p)
{
    if(calledvote && calledvote->owner==p) calledvote->owner = NULL;
    if(curvote && curvote->owner==p) curvote->owner = NULL;
}

void whois(int *cn)
{
    string tmp;
    loopv(players) if(players[i] && players[i]->type == ENT_PLAYER && (*cn == -1 || players[i]->clientnum == *cn))
    {
        playerent *p = players[i];
        conoutf("WHOIS client %d:\tname %s , IP %s , %d teamkill%s", p->clientnum, colorname(p), iptoa(p->address, tmp), p->tks, p->tks == 1 ? "" : "s"); // full IP
    }
}
COMMAND(whois, "i");

void getvita(int *cn)
{
    addmsg(SV_GETVITA, "ri", *cn);
}
COMMAND(getvita, "i");


void findcn(char *name)
{
    loopv(players) if(players[i] && !strcmp(name, players[i]->name))
    {
        intret(players[i]->clientnum);
        return;
    }
    if(!strcmp(name, player1->name)) { intret(player1->clientnum); return; }
    intret(-1);
}
COMMAND(findcn, "s");

int sessionid = 0;

void setadmin(int *claim, char *password)
{
    if(!*claim && (player1->clientrole))
    {
        conoutf("you released admin status");
        addmsg(SV_SETADMIN, "ri", 0);
    }
    else if(*claim != 0 && *password)
        addmsg(SV_SETADMIN, "ris", *claim, genpwdhash(player1->name, password, sessionid));
    else if(*claim != 0)
        addmsg(SV_SETADMIN, "ri", *claim);
}
COMMAND(setadmin, "is");

static vector<mline> mlines;

void *kickmenu = NULL, *banmenu = NULL, *forceteammenu = NULL, *giveadminmenu = NULL;

void refreshsopmenu(void *menu, bool init)
{
    menureset(menu);
    mlines.shrink(0);
    mlines.reserve(players.length());
    loopv(players) if(players[i])
    {
        mline &m = mlines.add();
        copystring(m.name, colorname(players[i]));
        string kbr;
        if(getalias("_kickbanreason")!=NULL) formatstring(kbr)(" [ %s ]", getalias("_kickbanreason")); // leading space!
        formatstring(m.cmd)("%s %d%s", menu==kickmenu ? "kick" : (menu==banmenu ? "ban" : (menu==forceteammenu ? "forceteam" : "giveadmin")), i, (menu==kickmenu||menu==banmenu)?(strlen(kbr)>8?kbr:" NONE"):""); // 8==3 + "format-extra-chars"
        menuitemmanual(menu, m.name, m.cmd);
    }
}

extern bool watchingdemo;
VARP(spectatepersistent,0,1,1);

// rotate through all spec-able players
playerent *updatefollowplayer(int shiftdirection)
{
    playerent *f = players.inrange(player1->followplayercn) ? players[player1->followplayercn] : NULL; // last spectated player

    // collect spec-able players
    int omit_team = m_teammode && !watchingdemo && player1->team != TEAM_SPECT ? team_opposite(team_base(player1->team)) : TEAM_NUM; // don't spect enemy team in team mode
    bool stayondeadplayers = spectatepersistent || !m_arena;
    vector<playerent *> available;
    loopv(players) if(players[i])
    {
        if(outbreakeliminated() && (!team_isactive(player1->team) || players[i]->state != CS_ALIVE ||
            players[i]->combat.downed || players[i]->team != player1->team)) continue;
        if(m_fourteam && !watchingdemo && player1->team != TEAM_SPECT && team_group(players[i]->team) != team_group(player1->team)) continue;
        if(team_group(players[i]->team) == omit_team) continue; // if not team SPECT and not watchingdemo and teammode: don't spectate enemy team
        if((players[i]->state == CS_DEAD || players[i]->isspectating()) && (!stayondeadplayers || players[i] != f)) continue; // don't spect dead players, but in some cases stay on them
        available.add(players[i]);
    }
    if(available.length() < 1) return NULL;

    // rotate
    int oldidx = f ? available.find(f) : 0;
    if(oldidx < 0) oldidx = 0;
    int idx = ((oldidx + shiftdirection) % available.length() + available.length()) % available.length();

    if(player1->followplayercn != available[idx]->clientnum) addmsg(SV_SPECTCN, "ri", available[idx]->clientnum);
    player1->followplayercn = available[idx]->clientnum;
    return players[player1->followplayercn];
}

void spectate()
{
    if(m_demo || editmode) return;
    if(!team_isspect(player1->team)) addmsg(SV_SWITCHTEAM, "ri", TEAM_SPECT);
    else tryrespawn();
}
COMMAND(spectate, "");

void setfollowplayer(int cn)
{
    // silently ignores invalid player-cn value passed
    if(players.inrange(cn) && players[cn] && !m_botmode)
    {
        if(!(m_teammode && player1->team != TEAM_SPECT && !watchingdemo && team_base(players[cn]->team) != team_base(player1->team)))
        {
            if(player1->followplayercn != cn) addmsg(SV_SPECTCN, "ri", (player1->followplayercn = cn));
            if(player1->spectatemode == SM_FLY) player1->spectatemode = SM_FOLLOW1ST;
        }
    }
}
COMMANDF(setfollowplayer, "i", (int *cn) { setfollowplayer(*cn); });

// SM_OVERVIEW shows all players and their activity - could be used unfairly, possible TODO: allow restricting access by server config and votes
bool smoverviewflyforbidden()
{
    return outbreakeliminated() || (player1->team != TEAM_SPECT && !watchingdemo);
}

// set new spect mode
void spectatemode(int mode)
{
    if((player1->state != CS_DEAD && player1->state != CS_SPECTATE && !team_isspect(player1->team)) || (!m_teammode && !team_isspect(player1->team) && servstate.mastermode == MM_MATCH)) return;  // during ffa matches only SPECTATORS can spectate
    if(mode == player1->spectatemode) return;
    if((mode == SM_OVERVIEW || mode == SM_FLY) && smoverviewflyforbidden()) return;
    showscores(false);
    switch(mode)
    {
        case SM_DEATHCAM:
        case SM_FOLLOW1ST:
        case SM_FOLLOW3RD:
        case SM_FOLLOW3RD_TRANSPARENT:
        {
            if(players.length() && updatefollowplayer()) break;
            else if (smoverviewflyforbidden()) mode = SM_DEATHCAM;
            else mode = SM_FLY;
        }
        case SM_FLY:
        {
            if(player1->spectatemode != SM_FLY)
            {
                playerent *f = getclient(player1->followplayercn);
                if(f)
                {
                    player1->o = f->o;
                    player1->yaw = f->yaw;
                    player1->pitch = 0.0f;
                    player1->resetinterp();
                    physent d = *player1;
                    d.radius = d.eyeheight = d.maxeyeheight = d.aboveeye = 0.1;
                    if(collide(&d, false)) // need air around
                    {
                        int x = findentity(PLAYERSTART,rnd(ents.length()));
                        if(x>=0)
                        {
                            gotoplayerstart(player1, &ents[x]);
                            player1->o.z = S((int)player1->o.x, (int)player1->o.y)->floor + player1->maxeyeheight;
                            entinmap(player1);
                        }
                        else
                        {
                            spectatemode(SM_OVERVIEW); // fail-safe
                        }
                    }
                }
                else entinmap(player1); // or drop 'em at a random place
                addmsg(SV_SPECTCN, "ri", (player1->followplayercn = FPCN_FLY));
            }
            break;
        }
        case SM_OVERVIEW:
            addmsg(SV_SPECTCN, "ri", (player1->followplayercn = FPCN_OVERVIEW));
            break;
        default: break;
    }
    player1->spectatemode = mode;
}
COMMANDF(spectatemode, "i", (int *mode) { spectatemode(*mode); });

void togglespect() // cycle through all spectating modes
{
    int mode;
    if(player1->spectatemode==SM_NONE) mode = SM_FOLLOW1ST; // start with 1st person spect
    else mode = SM_FOLLOW1ST + ((player1->spectatemode - SM_FOLLOW1ST + 1) % ((smoverviewflyforbidden() ? SM_FLY : SM_NUM/*SM_OVERVIEW*/)-SM_FOLLOW1ST)); // replace SM_OVERVIEW by SM_NUM to enable overview mode
    spectatemode(mode);
}
COMMAND(togglespect, "");

void changefollowplayer(int *shift)
{
    updatefollowplayer(*shift);
}
COMMAND(changefollowplayer, "i");

void spectatecn()
{
    int spectcn = -1;
    if(player1->isspectating() && player1->spectatemode >= SM_FOLLOW1ST && player1->spectatemode <= SM_FOLLOW3RD_TRANSPARENT)
        spectcn = player1->followplayercn;
    intret(spectcn);
}
COMMAND(spectatecn, "");

void serverextension(char *ext, char *args)
{
    if(!ext || !ext[0]) return;
    size_t n = args ? strlen(args)+1 : 0;
    if(n>0) addmsg(SV_EXTENSION, "rsis", ext, n, args);
    else addmsg(SV_EXTENSION, "rsi", ext, n);
}
COMMAND(serverextension, "ss");
