// Included only by the Node build of server.cpp. Each room gets a fresh
// engine instance. Only controls enter the engine, never positions or hits.
#include "onlinemotion.h"
namespace match
{
    enum { FIRE=1, RELOAD=2, AID=4, JUMP=8, CROUCH=16, USE=32, DROP=64, SCOPE=128, TAP=256 };
    struct input
    {
        int forward=0, right=0, buttons=0, slot=-1, cycle=0;
        bool left=false, sliced=false, firing=false;
        float recoil=0;
        int life=-1, lastGun=-1, lastShot=-10000, burst=0;
        online_motion::command steps[online_motion::SLICES];
    } controls[MAX_HUMANS];
    static vector<grenadeent *> grenades;

    static void accepted(int cn,int gun,int time)
    {
        input &in=controls[cn];
        if(!in.sliced) return;
        const int interval=((attackdelay(gun)+49)/50)*50;
        in.burst=in.lastGun==gun && time-in.lastShot<=interval ? in.burst+1 : 1;
        in.lastGun=gun;
        in.lastShot=time;
        online_motion::kick(*getclient(cn),gun,in.burst);
        EM_ASM({ Module.onAccepted($0,$1,$2,$3); },cn,gun,time,in.burst);
    }

    static vec direction(const playerent &d)
    {
        float yaw=(d.yaw-90)*RAD, pitch=d.pitch*RAD;
        return vec(cosf(yaw)*cosf(pitch),sinf(yaw)*cosf(pitch),sinf(pitch));
    }

    static void grenade(client &c, playerent &d, bool fire)
    {
        int cn=c.clientnum;
        sololoot::kit &k=sololoot::kits[cn];
        if(!k.fuseEnd)
        {
            if(!fire || !sololoot::available(cn) || k.doing!=sololoot::READY || !k.grenades) return;
            d.mag[GUN_GRENADE]=c.state.mag[GUN_GRENADE]=--k.grenades;
            k.fuseEnd=lastmillis+sololoot::FUSE_MS;
            return;
        }
        const bool drop=!sololoot::available(cn) || lastmillis>=k.fuseEnd;
        if(fire && !drop) return;
        grenadeent *g=new grenadeent(&d,sololoot::FUSE_MS+lastmillis-k.fuseEnd);
        g->activate(d.o,vec(0,0,0));
        vec velocity=drop ? vec(0,0,0) : direction(d).mul(1.5f);
        if(!drop) g->moveoutsidebbox(velocity,&d);
        g->_throw(g->o,velocity);
        grenades.add(g);
        k.fuseEnd=0;
        sololoot::equip(c,k.previous);
    }

    static float spread(const playerent &d, const sololoot::kit &k)
    {
        return k.active>=sololoot::KNIFE_SLOT ? 0 :
            k.spread[k.active].radius(lastmillis,k.type(k.active),d.move || d.strafe || d.vel.sqrxy()>.01f,
                                      !d.onfloor,d.crouching);
    }

    static void shoot(client &c, playerent &d)
    {
        const int cn=c.clientnum, now=sg->gamemillis, gun=c.state.gunselect;
        sololoot::kit &k=sololoot::kits[cn];
        if(!sololoot::available(cn) || k.doing!=sololoot::READY || now-c.state.lastshot<c.state.gunwait[gun]) return;
        if(!c.state.mag[gun]) { sololoot::reload(cn); return; }

        // Reconstruct the shoulder camera at the authoritative position. Aim
        // through the reticle, then check the muzzle path again against cover.
        const vec ray=direction(d);
        vec eye=d.o;
        if(!d.scoping && gun!=GUN_KNIFE)
        {
            vec boom=vec(ray).mul(-7).add(vec(1.6f*cosf(d.yaw*RAD),1.6f*sinf(d.yaw*RAD),1.1f));
            vec end=vec(eye).add(boom);
            intersectgeometry(eye,end);
            eye.add(boom.mul(max(0.f,(end.dist(eye)-.35f)/boom.magnitude())));
        }
        vec end=vec(ray).mul(gun==GUN_KNIFE ? 4.5f : 1024.f).add(eye);
        intersectgeometry(eye,end);
        sololoot::clipShot(eye,end);
        float best=1.f, t;
        loopi(solo::POOL)
        {
            solo::infected &w=solo::zombie(i);
            if(w.hp && infectedintersection(eye,end,w,t) && t>0 && t<best) best=t;
        }
        loopv(clients) if(i!=cn && solo::attackable(clients[i]) &&
            infectedintersection(eye,end,*getclient(i),t) && t>0 && t<best) best=t;
        if(best<1)
        {
            vec line=vec(end).sub(eye);
            const float len=max(.01f,line.magnitude());
            end=line.mul(min(1.f,best+.35f/len)).add(eye);
            vec aim=vec(end).sub(d.o);
            if(aim.dot(ray)>0) end=aim.normalize().mul(len).add(d.o);
        }
        const float radius=spread(d,k);
        if(k.active<sololoot::KNIFE_SLOT) k.spread[k.active].shot(lastmillis);
        if(radius>0)
        {
            vec right, up;
            right.orthogonal(ray);
            right.normalize();
            up.cross(ray,right);
            float angle=rnd(3600)*.1f*RAD, r=radius*d.o.dist(end)*sqrtf(rnd(10000)/10000.f);
            end.add(right.mul(r*cosf(angle))).add(up.mul(r*sinf(angle)));
        }
        intersectgeometry(d.o,end);
        sololoot::clipShot(d.o,end);
        shotevent &e=c.addevent().shot;
        e.type=GE_SHOT; e.millis=e.id=now; e.gun=gun;
        loopi(3) { e.from[i]=d.o[i]; e.to[i]=end[i]; }
        if(gun==GUN_SHOTGUN) return; // Engine resolves the individual pellets.
        client *hit=NULL;
        best=1.001f;
        loopv(clients) if(i!=cn && solo::attackable(clients[i]) &&
            infectedintersection(d.o,end,*getclient(i),t) && t>=0 && t<best)
        {
            hit=clients[i];
            best=t;
        }
        if(!hit) return;
        hitevent &h=c.addevent().hit;
        h.type=GE_HIT; h.target=hit->clientnum;
        h.lifesequence=hit->state.lifesequence;
        vec impact=vec(end).sub(d.o).mul(best).add(d.o);
        h.info=impact.z>=getclient(h.target)->o.z-.35f;
        loopi(3) h.dir[i]=ray[i];
    }

    static int patient(client &c)
    {
        int id=-1;
        float best=1e9f;
        loopv(clients) if(canassist(c,*clients[i]))
        {
            float dist=c.state.o.squareddist(clients[i]->state.o);
            if(dist<best) { best=dist; id=i; }
        }
        return id;
    }

    static void move(int cn)
    {
        client &c=*clients[cn];
        input &in=controls[cn];
        in.firing=false;
        if(in.left || c.life.eliminated || c.life.redeployAt || c.outbreakextracted || c.state.state!=CS_ALIVE) return;
        playerent &d=*getclient(cn);
        const int b=in.buttons;
        d.lastupdate=totalmillis;
        d.combat.downed=c.life.bleedend!=0;
        if(in.sliced)
        {
            if(in.life!=c.state.lifesequence)
            {
                in.life=c.state.lifesequence;
                in.lastGun=-1;
                in.recoil=d.pitchvel=0;
            }
            const float yaw=d.yaw,pitch=d.pitch;
            d.o=d.newpos;
            d.o.z+=d.eyeheight;
            loopi(online_motion::SLICES)
                online_motion::advance(d,in.steps[i],lastmillis-(online_motion::SLICES-1-i)*online_motion::STEP,in.recoil);
            d.resetinterp();
            // The shot uses trigger-time aim even when the last slice includes
            // a newer mouse sample. Movement always uses its own slice's aim.
            d.yaw=yaw;
            d.pitch=clamp(pitch+in.recoil,-90.f,90.f);
        }
        else
        {
            d.trycrouch=d.combat.downed || (b&CROUCH);
            updatecrouch(&d,d.trycrouch);
            d.jumpnext=(b&JUMP) && !d.trycrouch;
            d.move=in.forward;
            d.strafe=-in.right;
            moveplayer(&d,4,true);
        }
        c.state.o=d.o;
        c.state.o.z-=d.eyeheight;
        c.outbreakpositionmillis=sg->gamemillis;
        const int target=(b&AID) ? patient(c) : -1;
        if(c.life.intent!=target) { stopassisting(c); c.life.intent=target; }
        sololoot::kit &k=sololoot::kits[cn];
        if(k.fuseEnd) { grenade(c,d,b&FIRE); return; }
        if(d.combat.downed) return;
        if(in.slot>=0) sololoot::draw(cn,in.slot);
        if(in.cycle) for(int n=1;n<sololoot::SLOT_COUNT;++n)
            if(sololoot::draw(cn,(k.active+in.cycle*n+sololoot::SLOT_COUNT)%sololoot::SLOT_COUNT)) break;
        if(b&DROP) sololoot::dropFor(cn);
        if(b&RELOAD) sololoot::reload(cn);
        solo::restraint &r=solo::control[cn];
        const bool pinned=r.slot>=0 && solo::zombie(r.slot).kind==solo::STALKER;
        if(pinned && (b&TAP)) ++r.taps;
        bool use=!pinned && (b&USE);
        if(!solo_run::take(use,cn))
        {
            if(use) sololoot::interact(c);
            else if(k.doing==sololoot::SWAP) k.doing=sololoot::READY;
        }
        loopv(sg->sents)
        {
            server_entity &item=sg->sents[i];
            if(!item.spawned || !ents.inrange(i) || sololoot::manual(item.type) || !c.state.canpickup(item.type)) continue;
            vec p(item.x,item.y,ents[i].z);
            if(c.state.o.dist(p)<3 && solo::visible(d.o,p.add(vec(0,0,2)))) serverpickup(i,cn);
        }
        d.scoping=(b&SCOPE) && k.type(k.active)==GUN_SNIPER && k.doing==sololoot::READY;
        if(k.active==sololoot::GRENADE_SLOT) grenade(c,d,b&FIRE);
        else if(b&FIRE)
        {
            if(in.sliced) in.firing=true;
            else shoot(c,d);
        }
    }
}

void match_start()
{
    player1->clientnum=0;
    startgame(ob_browser_map::name(),GMODE_OUTBREAKTEAMS,-1,false);
    loopi(humanPlayers)
    {
        client &c=addclient();
        c.type=ST_LOCAL;
        c.isauthed=c.haswelcome=c.isonrightmap=true;
        c.team=team_frombase(ob_browser_map::rogues ? i%OUTBREAK_TEAM_COUNT : i/4);
        formatstring(c.name)("Survivor %d",i+1);
        sendspawn(&c);
    }
}

extern "C" EMSCRIPTEN_KEEPALIVE void match_input(int cn, int forward, int right, float yaw, float pitch, int buttons, int slot, int cycle)
{
    match::input &in=match::controls[cn];
    in.forward=forward; in.right=right; in.buttons=buttons; in.slot=slot; in.cycle=cycle;
    getclient(cn)->yaw=yaw;
    getclient(cn)->pitch=pitch;
}

extern "C" EMSCRIPTEN_KEEPALIVE void match_controls(int cn)
{
    match::input &in=match::controls[cn];
    in.sliced=true;
    EM_ASM({ HEAPF32.set(Module.slices[$0],$1>>>2); },cn,in.steps);
}

extern "C" EMSCRIPTEN_KEEPALIVE void match_leave(int cn)
{
    client &c=*clients[cn];
    match::controls[cn].left=true;
    if(sololoot::kits[cn].fuseEnd) match::grenade(c,*getclient(cn),false);
    solo_run::state.use[cn]=solo_run::interaction();
    stopassisting(c);
    solo_life::retire(c);
    c.life.bleedend=0;
    c.state.state=getclient(cn)->state=CS_DEAD;
}

extern "C" EMSCRIPTEN_KEEPALIVE int match_tick()
{
    curtime=50;
    lastmillis+=curtime;
    totalmillis+=curtime;
    physicsframe();
    solo_collision_batch collisions;
    loopi(humanPlayers) match::move(i);
    // Resolve every human's ray against the same post-movement frame.
    loopi(humanPlayers) if(match::controls[i].firing) match::shoot(*clients[i],*getclient(i));
    loopvrev(match::grenades)
    {
        grenadeent *g=match::grenades[i];
        movebounceent(g,1,false);
        if(g->isalive(lastmillis)) continue;
        grenadeBlast(g->o,g->owner->clientnum);
        EM_ASM({ if(Module.onBlast) Module.onBlast($0,$1,$2); },g->o.x,g->o.y,g->o.z);
        delete g;
        match::grenades.remove(i);
    }
    serverslice(0);
    return sg->gamemillis;
}

// Private details stay in the room process. The gateway constructs a separate
// view for each survivor before anything is written to a socket.
extern "C" EMSCRIPTEN_KEEPALIVE void match_snapshot(int minimal)
{
    const int now=sg->gamemillis;
    EM_ASM({
        Module.world=({time:$0,phase:UTF8ToString($1),result:!!$2,seats:$3,winners:$4,
                      defense:$5,paused:!!$6,open:!!$7,players:[],infected:[],items:[],props:[],personal:[]});
    }, now,outbreak_round::name(sg->outbreaklastphase),int(sg->outbreaklastphase==outbreak_round::RESULTS),
       solo_director::seats,sg->outbreakwinners,solo_director::defense.remaining,
       int(solo_director::defense.paused()),int(solo_director::canboard()));
    loopv(clients)
    {
        client &c=*clients[i];
        playerent &d=*getclient(i);
        const sololoot::kit &k=sololoot::kits[i];
        int life=c.outbreakextracted ? 3 : c.life.eliminated ? 2 : c.life.redeployAt ? 4 : c.life.bleedend ? 1 : 0;
        int gun=k.type(k.active);
        EM_ASM({
            Module.world.players.push({id:$0,x:$1,y:$2,z:$3,yaw:$4,moving:!!$5,life:$6,team:$7,gun:$8,
                hp:$9,shot:$10,sequence:$11,eye:$12,first:$13,second:$14,active:$15});
        },i,c.state.o.x,c.state.o.y,c.state.o.z,d.yaw,int(d.move || d.strafe),life,soloFaction(c),gun,
          c.state.health,c.state.lastshot,c.state.lifesequence,d.eyeheight,k.type(0),k.type(1),k.active);
        EM_ASM({ Module.world.players[$0].returning=$1; },i,max(0,c.life.redeployAt-now));
        if(i>=humanPlayers || minimal) continue;
        const solo::restraint &r=solo::control[i];
        const char *cue=sololoot::promptFor(i);
        int patient=match::patient(c);
        int progress=patient>=0 && clients[patient]->life.helper==i ?
                     clamp((now-clients[patient]->life.started)*100/outbreak_round::REVIVE_MS,0,100) : -1;
        EM_ASM({
            Module.world.personal.push({armour:$0,ammo:$1,reserve:$2,grenades:$3,lives:$4,cue:$5?UTF8ToString($5):"",
                patient:$6,progress:$7,bleed:$8,known:$9,secured:!!$10,control:[$11,$12,$13],spread:$14,
                name:UTF8ToString($15)});
        },c.state.armour,k.active<sololoot::KNIFE_SLOT ? c.state.mag[gun] : -1,c.state.ammo[gun],k.grenades,
           sololives(i),cue,patient,progress,max(0,c.life.bleedend-now),solo_director::knownSites(now,c),
           int(solo_run::informed(c)),r.slot>=0 ? solo::zombie(r.slot).kind : r.acid>=0 ? solo::SCREAMER : -1,
           r.taps,max(0,r.until-now),match::spread(d,k),gun==GUN_SNIPER ? "AD-81 Sniper" : guns[gun].title);
        EM_ASM({
            Object.assign(Module.world.personal[$0],{scope:!!$1,partner:$2,helper:$3});
        },i,int(d.scoping),solopartner(i),c.life.helper);
        if(match::controls[i].sliced)
        {
            online_motion::checkpoint state;
            state.capture(d,r.speed);
            // Send only bodies close enough to affect the next 240 ms.
            // Respect pacts, downed pass-through and the Walker grid order.
            EM_ASM({ Module.world.personal[$0].bodies=[]; },i);
            if(sololoot::live(i))
            {
                auto addBody=[&](const playerent &body, bool walker) {
                    if(fabsf(body.o.x-d.o.x)>12 || fabsf(body.o.y-d.o.y)>12) return;
                    EM_ASM({ Module.world.personal[$0].bodies.push($1,$2,$3,$4,$5); },
                        i,body.o.x,body.o.y,body.o.z-body.eyeheight,body.eyeheight,int(walker));
                };
                loopj(clients.length()) if(j!=i && !sololoot::passThrough(i,j)) addBody(*getclient(j),false);
                using namespace solo::walker_grid;
                if(dirty) rebuild();
                for(int x=cell(d.o.x-12);x<=cell(d.o.x+12);++x)
                    for(int y=cell(d.o.y-12);y<=cell(d.o.y+12);++y)
                        for(int at=head[x][y];at;at=solo::walker_grid::next[at-1])
                        {
                            const solo::infected &w=solo::zombie(at-1);
                            if(w.hp && w.kind==solo::WALKER) addBody(w,true);
                        }
            }
            EM_ASM({
                const start=$0>>>2;
                Object.assign(Module.world.personal[$1],{
                    motion:Array.from(HEAPF32.subarray(start,start+21)),
                    ready:!!$2,delay:$3,wait:$4,revision:$5,recoil:$6,burst:$7
                });
            },&state,i,int(sololoot::available(i) && k.doing==sololoot::READY),
                attackdelay(gun),max(0,c.state.lastshot+c.state.gunwait[gun]-now),online_motion::REVISION,
                match::controls[i].recoil,match::controls[i].burst);
        }
    }
    if(minimal) return;
    loopi(solo::POOL)
    {
        solo::infected &w=solo::zombie(i);
        if(!w.hp && (!w.falling() || w.nocorpse)) continue;
        const bool once=w.strike || w.climbEnd || w.recover>now || !w.hp || w.bruteState==solo::infected::BRACE || w.bruteState==solo::infected::RECOVER;
        EM_ASM({
            const row=([$0,$1,$2,$3,$4,$5,$6,$7,$8,$9]);
            if(Module.slices)row.push($10);
            Module.world.infected.push(row);
        }, i,w.o.x,w.o.y,w.o.z-w.eyeheight,w.yaw,w.kind,w.variant,w.clip,int(once),w.hp,w.generation);
    }
    loopv(sg->sents) if(sg->sents[i].spawned && isitem(sg->sents[i].type))
        EM_ASM({ Module.world.items.push($0); },i);
    loopv(sololoot::loose)
    {
        const auto &l=sololoot::loose[i];
        EM_ASM({ Module.world.props.push([$0,$1,$2,$3]); },l.foot.x,l.foot.y,l.foot.z,l.item.type);
    }
    loopv(match::grenades)
    {
        const vec &o=match::grenades[i]->o;
        EM_ASM({ Module.world.props.push([$0,$1,$2,-1]); },o.x,o.y,o.z);
    }
    loopi(solo::PREDATOR_CAP)
    {
        const auto &w=solo::zombie(solo::WALKER_CAP+i);
        if(w.hp && w.strike && w.kind==solo::APEX)
            EM_ASM({ Module.world.props.push([$0,$1,$2,-5]); },w.o.x,w.o.y,w.o.z-w.eyeheight);
        if(w.hp && w.strike && w.kind==solo::SCREAMER && w.spit)
            EM_ASM({ Module.world.props.push([$0,$1,$2,-6]); },w.target.x,w.target.y,w.target.z-3);
        const auto &p=solo::pools[i];
        if(p.until>now) EM_ASM({ Module.world.props.push([$0,$1,$2,-2]); },p.foot.x,p.foot.y,p.foot.z);
    }
}
