// Keep counters and short histories in memory. Only the rendered report is saved.
// Combat callbacks are synchronous with the embedded server, before its next snapshot.
const BlackwoodTelemetry = (() => {
  'use strict';
  const {rosterSize,roundClock} = typeof module !== 'undefined' && module.exports
    ? require('./director.js') : globalThis.BlackwoodDirector;
  const species = ['Walker','Stalker','Screamer','Brute','Apex','Crawler'];
  const weapons = ['knife','pistol','carbine','shotgun','SMG','sniper','rifle','grenade','akimbo'];
  const teams = ['Red','Blue','Green','Gold'];
  const strategies = ['aggressive','cautious','opportunistic','objective'];
  const name = id => id ? 'CPU '+String(id).padStart(2,'0') : 'You';
  const seconds = ms => (ms/1000).toFixed(1)+'s';
  const count = (n,word,plural=word+'s') => n+' '+(n===1?word:plural);
  const lifeLabel = lives => lives===-2 ? 'unlimited returns' : count(lives,'life','lives');
  const clock = ms => Math.floor(ms/60000)+':'+String(Math.floor(ms/1000)%60).padStart(2,'0');
  const source = (actor,detail) => actor < 0 ? species[-detail-1]+' #'+(-actor-1) :
    name(actor)+' ('+weapons[detail]+')';

  function create() {
    const hunters = new Map();
    const players = new Map(), waves = [], slots = new Map(), regions = new Map();
    const control={converted:0,grabs:0,pins:0,grabMs:0,pinMs:0,acid:0,interrupts:0,calls:0,rallied:0};
    const counts = species.map(()=>({spawn:0,attempt:0,hit:0,damage:0,down:0,killed:0,stall:0,longest:0}));
    const totals = {pvp:0,friendly:0,self:0,infected:0,downs:0,deaths:0,finishes:0,revives:0,returns:0};
    const squad = [], periods = new Map(), objectives = [], timeline=[];
    let rogues=false;
    let lastBeat='';
    let latest=0, board=null, waveCount=0, assigned=0, contacted=0, redirects=0, retired=0;
    let lastFrame=null, frames=0, elapsed=0, slow=0, longest=0;
    let peak=0, peakPredators=0, capMs=0, last=null, peakShots=0;
    function player(id) {
      if(!players.has(id)) players.set(id,{
        id, damageTaken:0, lastPvp:-Infinity, headshots:0, assists:0, rescues:0, rescuedAt:new Map(), enemyDowns:0, enemyKills:0,
        activeMs:0, accounted:0, milestones:0, history:[], omitted:0, dealt:0, received:0, infected:0, hunted:0,
        kills:species.map(()=>0), revives:0, downs:0, deaths:0, finishes:0, visits:0,
        entered:null, defense:0, foes:new Map(), fights:0, swarms:0, lastContact:-Infinity, lastSample:-Infinity
      });
      return players.get(id);
    }
    // Stop the survival clock on a down, death or extraction, even between snapshots.
    function accountLife(p,time,life) {
      if(p.life==='active') {
        p.activeMs+=Math.max(0,time-p.accounted);
        if(p.accounted<roundClock.run && time>=roundClock.run) p.milestones+=50;
        if(p.accounted<roundClock.exit && time>=roundClock.exit) p.milestones+=100+(p.deaths===0?150:0);
      }
      p.accounted=Math.max(time,p.accounted);
      p.life=life;
    }
    function scores() {
      const roster=[...players.values()].filter(p=>p.team!==undefined);
      const rows=roster.map(p=>{
        const escaped=p.life==='extracted';
        const squad=roster.filter(q=>q.team===p.team);
        const rescued=squad.filter(q=>q.id!==p.id && q.life==='extracted').length;
        const defense=p.defense+(p.entered===null?0:Math.max(0,(board ?? latest)-p.entered));
        const points={
          Survival:10*Math.floor(p.activeMs/60000)+p.milestones+
            (escaped && !p.downs?100:0)+(escaped && !p.deaths && (rogues || p.team<4)?100:0),
          Infected:p.kills.reduce((sum,n,i)=>sum+n*[5,25,35,50,200,5][i],0)+15*p.assists,
          Teamwork:100*(p.rescues+rescued)+(escaped && rescued===3?300:0),
          PvP:75*p.enemyDowns+50*p.enemyKills,
          Objective:(p.visits?100:0)+5*Math.min(60,Math.floor(defense/1000)),
          Extraction:escaped?1000:0
        };
        return {id:p.id,name:name(p.id),team:p.team,escaped,points,total:Object.values(points).reduce((a,b)=>a+b,0),
          kills:p.kills.reduce((a,b)=>a+b,0),headshots:p.headshots,revives:p.revives,assists:p.assists};
      }).sort((a,b)=>b.total-a.total || a.id-b.id);
      const winners=rows.filter(r=>r.escaped);
      const mvp=winners.filter(r=>r.total===winners[0].total).map(r=>r.name).join(' / ');
      const squads=teams.map((name,i)=>{
        const members=rows.filter(r=>r.team===i);
        return {name,escapes:members.filter(r=>r.escaped).length,total:members.reduce((n,r)=>n+r.total,0)};
      }).filter(s=>s.escapes).sort((a,b)=>b.total-a.total);
      for(const r of winners) if(r.team>=4) squads.push({name:rogues?r.name:'Rogue '+r.name,escapes:1,total:r.total});
      return {rows,mvp,squads};
    }
    function record(p,time,text) {
      if(p.history.length===80) { p.history.shift(); p.omitted++; }
      p.history.push(clock(time)+' '+text);
    }
    function contact(p,time,kind) {
      if(time-p.lastContact>15000) {
        p.swarms++;
        record(p,time,'Infected contact · '+kind);
      }
      p.lastContact=time;
    }
    function leave(p,time) {
      if(p.entered===null) return;
      p.defense += Math.max(0,(board ?? time)-p.entered);
      p.entered=null;
    }
    function frame(time) {
      if(time!==null && lastFrame!==null && time>lastFrame) {
        const dt=time-lastFrame;
        frames++;
        elapsed+=dt;
        if(dt>50) slow++;
        longest=Math.max(longest,dt);
      }
      lastFrame=time;
    }
    function loadout(time,id,lives,armour,gun,mag,reserve,grenades) {
      const p=player(id);
      p.loadout=lifeLabel(lives)+', '+armour+' armor, '+(weapons[gun] || 'unarmed')+
        (gun>0 && gun!==7 ? ' '+mag+'/'+reserve : '')+', '+count(grenades,'grenade');
    }

    // Keep CPU samples separate from the bounded survivor event histories.
    const bots=new Map(), beats=new Map(), stances=[];
    const roles=['lead','scout','support','rear guard'];
    const attitudes=['pass','retaliate','supplies','encounter','seats','threat','avoid'];
    const withdrawals=new Set(['flank','escape horde','escape crowd','escape close','break noise','withdraw']);
    function bot(id) {
      if(!bots.has(id)) bots.set(id,{shots:0,firstGun:[null],aims:new Map(),elapsed:new Map(),last:null,downs:[],changes:[],
        formation:{samples:0,far:0,max:0,roles:new Set()}, rescue:[0,0,0],
        rescues:0,retreats:0,clear:0,caught:0,retreating:false,quietSince:null});
      return bots.get(id);
    }
    function account(b,time) {
      if(!b.last) return;
      const {action,at}=b.last;
      b.elapsed.set(action,(b.elapsed.get(action)||0)+Math.max(0,time-at));
    }
    function cpu(time,id,action,near,chasing,distance,ammo,gap) {
      latest=Math.max(latest,time);
      const b=bot(id);
      account(b,time);
      if(action==='escape horde' && b.last?.action!==action) b.hordeRetreat=time;
      if(withdrawals.has(action)) {
        if(!b.retreating) b.retreats++;
        b.retreating=true;
        b.quietSince=null;
      } else if(b.retreating) {
        if(chasing || (distance>=0 && distance<15)) b.quietSince=null;
        else {
          b.quietSince ??= time;
          if(time-b.quietSince>=3000) { b.clear++; b.retreating=false; }
        }
      }
      const text=clock(time)+' '+action+' · '+near+' near, '+chasing+' chasing, closest '+
        (distance<0?'–':distance)+', ammo '+(ammo<0?'–':ammo)+', leader '+(gap<0?'self':gap);
      if(b.last?.action!==action) {
        if(action==='revive') b.rescues++;
        if(b.changes.length===8) b.changes.shift();
        b.changes.push(text);
      }
      b.last={action,at:time,text};
    }
    function cpuReport() {
      if(!bots.size) return '';
      const lines=['CPU DECISIONS · elapsed time',
        'Near counts visible infected within 25 units. Chasing counts those targeting this CPU. Closest checks 32 units.',
        'A retreat clears after 3 seconds without a pursuer or infected closer than 15 units. A down before that counts as caught.',
        'Aimed attempts are firearm decisions before accuracy, cover and interception. Return fire follows direct damage within four seconds.',
        'Ammo includes reserve for the selected gun. Leader is distance to the standing leader. Shots exclude melee and grenades.'];
      for(const [id,b] of [...bots].sort(([a],[b])=>a-b)) {
        const times=new Map(b.elapsed);
        if(b.last) times.set(b.last.action,(times.get(b.last.action)||0)+Math.max(0,latest-b.last.at));
        const f=b.formation;
        lines.push('',name(id)+' · '+count(b.shots,'shot')+' · '+count(b.rescues,'revive attempt'),
          'First loaded gun · '+b.firstGun.map((gun,i)=>(i?'return '+i:'start')+' '+(gun || 'none recorded')).join(' | '),
          ...[...b.aims].map(([target,a])=>'Aimed at '+name(target)+' · '+count(a.attempts,'attempt')+
            ' · '+a.returns+' returning fire · mean range '+Math.round(a.range/a.attempts)),
          ...(f.roles.size ? ['Roles '+[...f.roles].join(', ')+' · last leader '+name(f.leader)+
            (f.samples ? ' · over 42 units '+f.far+'/'+f.samples+' follower samples · max gap '+f.max : ''),
            'Rescue assignments '+b.rescue[0]+' · interrupted '+b.rescue[1]+' · cover '+b.rescue[2]] : []),
          'Retreats '+b.retreats+' · clear '+b.clear+' · caught '+b.caught+' · unresolved '+(b.retreats-b.clear-b.caught),
          [...times].map(([key,ms])=>key+' '+seconds(ms)).join(' | '),
          ...b.downs,'Recent changes',...b.changes);
      }
      return lines.join('\n');
    }
    function event(time,kind,actor,target,value,detail) {
      latest=Math.max(latest,time);
      if(kind==='roundFired') {
        // Attribute each accepted firearm round once, to the closest wave
        // currently pressuring the shooter (not to every wave in the area).
        const p=player(actor);
        if(p.wave && time-p.underPressure<=2000) p.wave.rounds++;
        return;
      }
      if(kind==='confirm') return;
      if(kind==='crawl') { control.converted++; return; }
      if(kind==='rally') { control.calls++; control.rallied+=value; return; }
      if(kind==='interrupt') { control.interrupts++; return; }
      if(kind==='restrained' || kind==='released' || kind==='acid') {
        if(kind==='acid') control.acid++;
        else if(kind==='restrained') control[detail===1?'pins':'grabs']++;
        else control[detail===1?'pinMs':'grabMs']+=value;
        record(player(target),time,kind==='acid'?'Entered acid':species[detail]+
          (kind==='released'?' released after '+seconds(value):' restraint'));
        return;
      }
      if(['pact','pactEnd','pactBroken'].includes(kind)) {
        const a=player(actor), b=player(target);
        a.team=value;
        b.team=detail;
        if(kind==='pactBroken') b.split={actor,time};
        const action=kind==='pact'?' formed a pact with ':kind==='pactBroken'?' broke a pact by hitting ':' ended a pact with ';
        const text=name(actor)+action+name(target);
        record(a,time,text);
        record(b,time,text);
        objectives.push(clock(time)+' '+text);
        return;
      }
      if(kind==='rogue' || kind==='betrayal') {
        const p=player(actor);
        if(kind==='rogue') p.team=4+actor;
        const text=name(actor)+(kind==='rogue'?' declared Rogue':' received final warning')+' after losing '+name(target);
        objectives.push(clock(time)+' '+text);
        record(p,time,text);
        return;
      }
      if(kind==='trust') {
        const text='Squad '+(value===2?'avoiding ':'wary of ')+name(actor)+' after incident with '+name(target);
        objectives.push(clock(time)+' '+text);
        record(player(actor),time,text);
        return;
      }
      if(kind==='reputation') {
        objectives.push(clock(time)+' '+teams[actor]+' became '+['unknown','suspicious','hostile','ruthless'][value]+
          ' after '+(detail?'finishing':'engaging')+' '+teams[target]);
        return;
      }
      if(kind==='hub') {
        const site=['School & clinic','Market Square','Pine Trail','Freight Road'][value];
        objectives.push(clock(time)+' '+teams[target]+' reached '+site+' · '+name(actor));
        return;
      }
      if(kind==='formation') {
        const f=bot(actor).formation;
        f.leader=target;
        f.roles.add(roles[value]);
        if(actor!==target && detail>=0) {
          f.samples++;
          if(detail>42) f.far++;
          f.max=Math.max(f.max,detail);
        }
        return;
      }
      if(kind==='rescue') {
        bot(actor).rescue[value]++;
        record(player(actor),time,['Rescue assigned','Rescue interrupted','Covering rescue'][value]+' · '+name(target));
        return;
      }
      if(kind==='stance') {
        if(stances.length===24) stances.shift();
        stances.push(clock(time)+' '+teams[actor]+' sees '+teams[target]+' · '+attitudes[value]+' at '+detail+' units');
        return;
      }
      if(kind==='cpuArmed') {
        const guns=bot(actor).firstGun;
        const entry=weapons[detail]+' in '+seconds(value);
        guns[guns.length-1]=entry;
        record(player(actor),time,'First loaded gun · '+entry);
        return;
      }
      if(kind==='cpuAim') {
        const aims=bot(actor).aims;
        const a=aims.get(target) || {attempts:0,returns:0,range:0};
        a.attempts++;
        a.returns+=detail;
        a.range+=value;
        aims.set(target,a);
        return;
      }
      if(kind==='cpuShot') { bot(actor).shots++; return; }
      if(['down','death','extract','out'].includes(kind) && bots.has(target)) {
        const b=bots.get(target);
        account(b,time);
        if(b.retreating && kind==='down') b.caught++;
        b.retreating=false;
        b.quietSince=null;
        if(kind==='down' && b.last) b.downs.push(clock(time)+' down · last decision '+b.last.text);
        b.last=null;
      }
      if(kind==='strategy') {
        squad[actor]=teams[actor]+' '+strategies[value]+' · departure '+clock(detail);
        return;
      }
      if(kind==='wipe') { objectives.push(clock(time)+' '+teams[value]+' wiped'); return; }
      if(kind==='board') {
        board=time;
        objectives.push(clock(time)+' boarding opened');
        return;
      }
      if(kind==='headshot') { player(actor).headshots++; return; }
      if(kind==='zombieHit' || kind==='zombieKill') {
        const p=player(actor);
        if(kind==='zombieHit') {
          p.hunted+=value; contact(p,time,species[detail]);
          if(detail>0 && detail<5) {
            if(!hunters.has(target)) hunters.set(target,new Set());
            hunters.get(target).add(actor);
          }
        }
        else {
          counts[detail].killed++;
          p.kills[detail]++;
          if(detail>0 && detail<5) for(const helper of hunters.get(target)||[]) {
            if(helper!==actor) player(helper).assists++;
          }
          hunters.delete(target);
          slots.delete(-target-1);
        }
        return;
      }
      const slot=actor<0 ? slots.get(-actor-1) : null;
      if(kind==='attempt') {
        counts[detail].attempt++;
        if(slot) slot.wave.attempts++;
        return;
      }
      if(kind==='stall') {
        const c=counts[detail];
        c.stall++;
        c.longest=Math.max(c.longest,value);
        if(slot) slot.wave.stalls++;
        return;
      }
      if(target<0) return;
      const p=player(target);
      const splitHit=p.split?.actor===actor && p.split?.time===time;
      const opponent=!splitHit && actor>=0 && actor!==target && p.team!==undefined &&
        player(actor).team!==undefined && player(actor).team!==p.team;
      if(kind==='damage') {
        p.damageTaken+=value;
        if(opponent) player(actor).lastPvp=p.lastPvp=time;
        if(actor<0) {
          const c=counts[-detail-1];
          c.hit++; c.damage+=value;
          p.infected+=value;
          contact(p,time,species[-detail-1]);
          totals.infected+=value;
          if(slot) {
            slot.wave.first ??= time;
            slot.wave.victims.add(target);
            slot.wave.hits++;
            slot.wave.damage+=value;
            if(!slot.hit) { slot.hit=true; slot.wave.contacted++; contacted++; }
          }
        } else if(actor===target) totals.self+=value;
        else {
          const attacker=player(actor);
          if(p.team!==undefined && p.team===attacker.team) totals.friendly+=value;
          else {
            totals.pvp+=value;
            p.received+=value;
            attacker.dealt+=value;
            // Treat another exchange after 15 quiet seconds as a new encounter.
            if(time-(p.foes.get(actor) ?? -Infinity)>15000) {
              p.fights++; attacker.fights++;
              record(p,time,'Fought '+name(actor));
              record(attacker,time,'Fought '+name(target));
            }
            p.foes.set(actor,time);
            attacker.foes.set(target,time);
          }
        }
      } else if(kind==='down') {
        accountLife(p,time,'downed');
        p.friendlyDown=splitHit || (actor>=0 && actor!==target && p.team!==undefined && player(actor).team===p.team) ? actor : null;
        if(p.friendlyDown!=null) record(player(actor),time,'Friendly down · '+name(target));
        if(opponent) player(actor).enemyDowns++;
        totals.downs++; p.downs++;
        if(actor<0) counts[-detail-1].down++;
        if(slot) slot.wave.downs++;
        record(p,time,'Downed by '+source(actor,detail));
      } else if(kind==='death') {
        accountLife(p,time,'waiting');
        // A delayed bleed-out can resolve after the downer has gone Rogue.
        if(opponent && p.friendlyDown!==actor) player(actor).enemyKills++;
        if(p.friendlyDown!=null) {
          const result=detail===-10?'bleed-out':detail===-11?'squad wipe':detail===-12?'loss of partner':
            actor<0?'infected finish':'rival execution';
          objectives.push(clock(time)+' Friendly down by '+name(p.friendlyDown)+' · '+name(target)+' died by '+result);
        }
        p.friendlyDown=null;
        totals.deaths++; p.deaths++;
        const attr=actor<0 ? 'infected #'+(-actor-1) : name(actor);
        const cause=detail===-10 ? 'Bled out after down by '+attr :
          detail===-11 ? 'Squad wipe after down by '+attr :
          detail===-12 ? 'No partner available after down by '+attr : 'Finished by '+source(actor,detail);
        if(detail!==-10 && detail!==-11 && detail!==-12) {
          totals.finishes++;
          if(actor>=0) {
            player(actor).finishes++;
            record(player(actor),time,'Finished '+name(target));
          }
        }
        record(p,time,cause);
        leave(p,time);
      } else if(kind==='revive') {
        if(p.friendlyDown!=null) record(player(p.friendlyDown),time,'Friendly down cleared · '+name(target)+' revived');
        p.friendlyDown=null;
        const helper=player(actor);
        if(p.life==='downed' && actor!==target && p.team!==undefined && p.team===helper.team &&
           time-(helper.rescuedAt.get(target) ?? -Infinity)>=60000) {
          helper.rescues++;
          helper.rescuedAt.set(target,time);
        }
        accountLife(p,time,'active');
        totals.revives++; helper.revives++;
        record(p,time,'Revived by '+name(actor)+' at '+value+' HP');
        record(player(actor),time,'Revived '+name(target));
      } else if(kind==='queued') record(p,time,'Return due '+clock(time+value));
      else if(kind==='redeploy') {
        if(target>0) bot(target).firstGun.push(null);
        accountLife(p,time,'active');
        totals.returns++;
        record(p,time,'Redeployed · '+lifeLabel(value));
      }
      else if(kind==='out') record(p,time,'Eliminated');
      else if(kind==='presence') {
        if(value && p.entered===null) { p.entered=time; p.visits++; }
        if(!value) leave(p,time);
        record(p,time,(value?'Entered':'Left')+' defense area · '+seconds(detail)+' remaining');
      } else if(kind==='extract') {
        accountLife(p,time,'extracted');
        leave(p,time);
        record(p,time,'Extracted · seat '+value+'/'+detail);
        objectives.push(clock(time)+' '+name(target)+' extracted');
      }
    }

    // Sample before assigning new orders. Actor positions describe the
    // previous assignments, and the server can reuse a slot in this scan.
    function samplePressure(time,roster,actors) {
      const active=new Map(), close=new Map();
      for(const s of roster) {
        const p=player(s.id);
        p.wave=null;
        if(s.life==='active' && s.position) active.set(s.id,s.position);
      }
      for(const a of actors) {
        const w=slots.get(a.id)?.wave, pos=active.get(a.owner);
        if(!w || !pos || !a.pressing || time>w.until+15000) continue;
        const gap=Math.hypot(pos[0]-a.x,pos[1]-a.y);
        if(gap>30) continue;
        if(gap<=15) close.set(w,(close.get(w)||0)+1);
        const p=player(a.owner);
        if(!p.wave || gap<p.gap) { p.wave=w; p.gap=gap; p.underPressure=time; }
        w.first ??= time;
        if(w.last!==time) {
          if(w.last!=null && time-w.last<=2500) w.pursuit+=time-w.last;
          w.last=time;
        }
        let track=w.tracks.get(a.owner);
        if(!track) {
          track={origin:pos,damage:p.damageTaken,downs:p.downs,deaths:p.deaths,peak:0,
            fighting:time-p.lastPvp<=4000};
          w.tracks.set(a.owner,track);
        }
        track.seen=time;
      }
      for(const w of waves) {
        if(time>w.until+15000) continue;
        w.peak15=Math.max(w.peak15,close.get(w)||0);
        for(const [id,t] of w.tracks) {
          if(t.done) continue;
          const pos=active.get(id), p=player(id);
          if(!pos || p.downs!==t.downs || p.deaths!==t.deaths) { t.done=true; continue; }
          const retreat=bots.get(id)?.hordeRetreat;
          if(retreat>=w.first-1000 && retreat<=t.seen+1000) t.withdrawing=true;
          t.peak=Math.max(t.peak,Math.hypot(pos[0]-t.origin[0],pos[1]-t.origin[1]));
          if(t.peak>=35 && t.fighting && time-p.lastPvp>=6000) t.interrupted=true;
          if(time-t.seen>=4000) {
            t.escaped=t.peak>=35 && !w.victims.has(id) && p.damageTaken===t.damage;
            t.done=true;
          }
        }
      }
    }

    function report({state,world,accepted,decisions,caps}) {
      const time=state.timeMs;
      rogues=!!state.rogues;
      const arc=state.match;
      if(arc && state.phase!=='Results' && state.players.length===rosterSize(rogues)) {
        const label=arc.mode && arc.beat==='Finale' ?
          arc.mode+' · '+['Approach','Pressure','Last push'][arc.step] : arc.beat;
        if(label!==lastBeat) {
          if(timeline.length>=48) timeline.shift();
          timeline.push(clock(time)+' '+label+' · '+count(arc.left,'survivor')+' in '+count(arc.teams,'group'));
          lastBeat=label;
        }
      }
      latest=Math.max(latest,time);
      if(last) {
        const dt=Math.max(0,time-last.time);
        if(last.walkers===caps.walkers) capMs+=dt;
        last.period.ms+=dt;
        last.period.total+=dt*last.walkers;
      }
      if(!periods.has(state.phase)) periods.set(state.phase,{ms:0,total:0,spawn:0});
      const period=periods.get(state.phase);
      last={time,walkers:world.walkers,period};
      peak=Math.max(peak,world.walkers);
      peakPredators=Math.max(peakPredators,world.predators);
      for(const d of decisions) if(d.pace) {
        const key=state.phase+' · '+d.pace.beat;
        beats.set(key,(beats.get(key)||0)+1);
      }
      for(const r of Object.values(state.regions)) peakShots=Math.max(peakShots,r.shots15s);
      for(const survivor of state.players) {
        const p=player(survivor.id);
        p.team=survivor.team;
        accountLife(p,time,survivor.life);
        if(p.life!=='active') leave(p,time);
        if((p.life==='active' || p.life==='downed') && time-p.lastSample>=30000) {
          p.lastSample=time;
          record(p,time,(survivor.region || 'Unknown area')+' · '+survivor.health+' HP'+(p.loadout?', '+p.loadout:''));
        }
      }
      for(const actor of world.retired || []) { retired++; slots.delete(actor.id); hunters.delete(-actor.id-1); }
      samplePressure(time,state.players,world.actors || []);
      for(const a of accepted) {
        if(a.kind==='Redirect') redirects++;
        else {
          counts[species.indexOf(a.kind)].spawn++;
          if(a.kind==='Walker' || a.kind==='Crawler') period.spawn++;
        }
        // A spawn id identifies a map node. Attribution follows the engine slot
        // until its next accepted assignment, removal or death.
        slots.delete(a.slot);
        if(!/HORDE|OVERRUN/.test(a.event)) continue;
        const decision=decisions.find(d=>d.region===a.region && (!d.event || d.event===a.event));
        const until=decision?.march?.until ?? decision?.response?.until ?? time;
        const key=decision?.march ? a.region+'/roaming' : a.region;
        let wave=regions.get(key);
        if(!wave || wave.until!==until || wave.event!==a.event) {
          wave={time,until,tracks:new Map(),victims:new Set(),peak15:0,pursuit:0,rounds:0,event:a.event,region:a.region,orders:0,contacted:0,attempts:0,hits:0,damage:0,downs:0,stalls:0};
          regions.set(key,wave);
          waveCount++;
          if(waves.length===100) waves.shift();
          waves.push(wave);
        }
        wave.orders++;
        if(Number.isInteger(a.slot) && a.slot>=0) { assigned++; hunters.delete(-a.slot-1); slots.set(a.slot,{wave,hit:false}); }
      }
    }

    function summary() {
      const {rows,mvp,squads}=scores();
      const lines=[
        'ROUND REVIEW · '+clock(latest)+' elapsed',
        'HP lost · infected '+totals.infected+' | opponents '+totals.pvp+' | friendly '+totals.friendly+' | self '+totals.self,
        'Downs '+totals.downs+' | deaths '+totals.deaths+' ('+count(totals.finishes,'finish','finishes')+') | revives '+totals.revives+' | redeployments '+totals.returns,
        'Peak population · '+peak+' walkers, '+peakPredators+' predators | Walker cap '+seconds(capMs),
        'Redirected '+redirects+' | retired '+retired+' | peak regional shots in 15s '+peakShots,
        frames ? 'Visible frame intervals · '+(elapsed/frames).toFixed(1)+' ms mean, '+Math.round(longest)+' ms max, '+slow+'/'+frames+' over 50 ms' : 'No visible frame intervals recorded',
        ...[...periods].filter(([,p])=>p.ms).map(([phase,p])=>phase+' · '+(p.total/p.ms).toFixed(1)+' walkers on average, '+p.spawn+' spawned'),
        '', 'SCORES · MVP '+(mvp||'none'),
        ...rows.map(r=>r.name+' · '+r.total+' pts · '+Object.entries(r.points).map(([k,n])=>k+' '+n).join(' | ')+
          ' · '+r.headshots+' fatal headshots · '+r.assists+' predator assists'),
        (rogues?'Extracted · ':'Qualified squads · ')+(squads.map(s=>s.name+' '+s.total).join(' | ')||'none'),
        '', rogues?'PACTS AND EXTRACTION':'SQUADS AND EXTRACTION', ...squad.filter(Boolean),...objectives,
        ...(timeline.length ? ['', 'MATCH PACING · includes downed and returning survivors',...timeline] : []),
        ...(beats.size ? ['', 'DIRECTOR PACING · regional decisions',...[...beats].map(([k,n])=>k+' '+n)] : []),
        ...(stances.length ? ['', 'RECENT SQUAD STANCES · sightings, not confirmed hits',...stances] : []),
        '', 'INFECTED · hits count victims, so slams can hit several',
        'Movement · '+count(control.grabs,'ankle grab')+' ('+seconds(control.grabMs)+' completed) | '+
          count(control.pins,'pin')+' ('+seconds(control.pinMs)+' completed) | '+count(control.acid,'acid entry','acid entries'),
        'Abilities · '+count(control.converted,'Walker conversion')+' | '+count(control.interrupts,'Screamer interrupt')+' | '+
          count(control.calls,'call')+' redirected '+control.rallied+' common infected',
        ...counts.map((c,i)=>species[i]+' · '+c.spawn+' spawned, '+c.killed+' killed, '+count(c.attempt,'attempt')+', '+count(c.hit,'hit')+', '+c.damage+' HP dealt, '+count(c.down,'down')+', '+count(c.stall,'stall')+' (longest '+seconds(c.longest)+')'),
        '', 'SURVIVORS · encounters reset after 15s without damage per PvP pair or against any infected'
      ];
      const histories=[];
      for(const p of [...players.values()].sort((a,b)=>a.id-b.id)) {
        const duration=p.defense+(p.entered===null?0:Math.max(0,(board ?? latest)-p.entered));
        const kills=p.kills.map((n,i)=>n?species[i]+' '+n:'').filter(Boolean).join(', ') || 'none';
        const label=name(p.id)+' · '+(p.team>=4?'Rogue':teams[p.team] || 'Unassigned')+' · '+(p.life || 'waiting');
        const stats=label+' | PvP '+count(p.fights,'encounter')+', '+p.dealt+' dealt / '+p.received+' taken | infected '+count(p.swarms,'encounter')+', '+p.hunted+' dealt / '+p.infected+' taken | kills '+kills+
          ' | '+count(p.downs,'down')+', '+count(p.deaths,'death')+', '+count(p.finishes,'finish','finishes')+', '+count(p.revives,'revive')+
          ' | defense '+seconds(duration)+' in '+count(p.visits,'visit');
        lines.push(stats);
        histories.push({label,text:[stats,...(p.omitted?[p.omitted+' earlier entries omitted']:[]),...p.history].join('\n')});
      }
      lines.push('', 'HORDES · '+count(waveCount,'wave')+', '+contacted+'/'+assigned+' assignments hit a survivor before reassignment, removal or death');
      if(waveCount>waves.length) lines.push('Showing the last '+waves.length+' waves');
      lines.push('Approach within 30 units. Displaced at 35 units. Possible PvP break and clean escape are inferred from movement, damage and time clear.');
      for(const w of waves) {
        const tracked=[...w.tracks.values()], displaced=tracked.filter(t=>t.peak>=35);
        lines.push(clock(w.time)+' '+w.region+' '+w.event+' · '+w.contacted+'/'+w.orders+' made contact, '+count(w.attempts,'attempt')+', '+count(w.hits,'hit')+', '+w.damage+' HP dealt, '+count(w.downs,'down')+', '+count(w.stalls,'stall')+
          ' · first approach '+(w.first==null?'unseen':seconds(w.first-w.time))+
          ', peak within 15 '+w.peak15+', displaced '+displaced.length+'/'+tracked.length+
          ', CPU retreats '+displaced.filter(t=>t.withdrawing).length+
          ', furthest retreat '+Math.round(Math.max(0,...tracked.map(t=>t.peak)))+
          ', possible PvP breaks '+tracked.filter(t=>t.interrupted).length+
          ', pursuit '+seconds(w.pursuit)+', rounds fired '+w.rounds+
          ', escaped unhurt '+tracked.filter(t=>t.escaped).length);
      }
      return {text:lines.join('\n'),histories,cpu:cpuReport()};
    }
    return {event,cpu,loadout,frame,report,summary,scores};
  }
  return {create};
})();
if(typeof module==='object' && module.exports) module.exports=BlackwoodTelemetry;
