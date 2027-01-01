// Blackwood solo policy. The embedded server validates and commits each order.
(function () {
  'use strict';
  // Common infected only. Keep the trigger thresholds, timing and special
  // infected independent of the number of bodies in each response.
  const commonScale = 4;
  const defenseRadius = 32, exitWaveLimit = 24;
  const caps = Object.freeze({walkers: 384*commonScale, predators: 3, apexPerRound: 1});
  const seats = typeof module !== 'undefined' && module.exports
    ? require('../../assets/manifests/rosters.json') : globalThis.outbreakRosters;
  const rosterSize = rogues => rogues ? seats.rogues : seats.squads;
  const common = kind => kind==='Walker' || kind==='Crawler';
  const limits = {Stalker:[1,2,2],Screamer:[1,2,2],Brute:[0,1,2],Apex:[0,0,1]};
  const phases = ['Gather', 'Make the run', 'Attempt to exit', 'Results'];
  // Elapsed milliseconds, matching outbreak_round and solo_run on the authority.
  const phaseMs = 4*60*1000;
  const roundClock = Object.freeze({run:phaseMs, pair:phaseMs*1.5, exit:phaseMs*2, end:phaseMs*3});
  const lives = ['active', 'downed', 'eliminated', 'extracted', 'waiting'];
  const sectors = ['NW','N','NE','W','Central','E','SW','S','SE'];
  const cell = n => Math.min(2, Math.max(0, Math.floor(n*3/1024)));
  const region = ([x,y]) => sectors[cell(y)*3 + cell(x)];
  const distance = (a,b) => Math.hypot(a[0]-b[0], a[1]-b[1]);

  // Overrun eligibility is fixed for the round, independent of scan frequency.
  function rolls(seed) {
    const state = (Math.imul(seed, 1664525) + 1013904223) >>> 0;
    return {overrun: Math.floor(100 * state / 4294967296) + 1};
  }

  // The server fixes this offer at the start of the last phase. Count
  // recoverable survivors too, so rescuing someone never costs a seat.
  function capacity(alive, teams) {
    if(teams <= 1) return alive;
    return Math.min(alive, Math.max(2, Math.ceil(alive * (teams === 2 ? 2/3 : teams === 3 ? 0.6 : 0.5))));
  }

  // Soft population targets for a full Blackwood roster. A temporary
  // knockdown or a return queue does not count as a permanent loss.
  function matchPace(time,phase,roster,extraction,rogues) {
    const live=roster.filter(p=>['active','downed','waiting'].includes(p.life));
    const left=live.length, teams=new Set(live.map(p=>p.team)).size;
    const stage=phase===2 ? (extraction?.remainingMs ?? 60000) : 60000;
    const mode=phase!==2 || !left ? null : teams>1 ? 'Contested' : left>1 ? 'Squad' : 'Solo';
    const step=stage<=20000 ? 2 : stage<=40000 ? 1 : 0;
    const match={left,teams,mode,step,beat:'Steady'};
    if(phase===2) match.beat=stage===0 ? 'Boarding' : 'Finale';
    else if(phase<2 && roster.length===rosterSize(rogues) && left) {
      const [low,high]=time<=phaseMs*3/5 ? [13,16] : time<=roundClock.run ? [10,14] :
        time<=roundClock.pair ? [8,12] : [6,10];
      const equivalent=left*16/roster.length;
      match.beat=left===1 ? 'Last survivor' : teams===1 ? 'Last squad' :
        equivalent<low || (time<roundClock.run && teams<3) ? 'Regroup' : equivalent>high ? 'Build' : 'Steady';
    }
    return match;
  }

  // A shot belongs to a fight only while someone is still close enough to
  // hear it. A three-second gap breaks the chain even in a noisy district.
  function engagement(group,events,time,teams) {
    let best;
    for(const p of group) {
      const shots=events.filter(e=>!e.down && e.position && e.time<=time &&
        distance(p.position,e.position)<=60);
      if(!shots.length) continue;
      let last=shots.length-1, first=last;
      const quiet=time-shots[last].time;
      if(quiet>=9000) continue;
      while(first && shots[first].time-shots[first-1].time<=3000) first--;
      const recent=shots.slice(first).filter(e=>e.time>time-15000);
      const strength=Math.min(1,(9000-quiet)/6000);
      const count=Math.floor(recent.length*strength);
      const ms=Math.round((shots[last].time-shots[first].time)*strength);
      const squads=new Set(recent.map(e=>teams.get(e.actor)).filter(t=>t!=null)).size;
      const score=count+ms/1000-distance(p.position,shots[last].position)/100;
      if(!best || score>best.score) best={anchor:p.id,ms,quiet,count,squads,score,
        participants:group.filter(q=>distance(q.position,p.position)<=48).length};
    }
    return best || null;
  }

  // Lane numbers run clockwise from east. Use the final segment of each
  // navigable approach, not a straight line through walls to the spawn.
  function formation(anchor,offers,previous) {
    const exits=anchor.exits;
    let escape=previous?.escape;
    if(escape==null || !(exits & (1<<escape))) {
      const score=[0,0,0,0];
      for(const o of offers) score[o.lane]+=100/Math.max(1,o.score);
      let best=-Infinity;
      for(let lane=0;lane<4;lane++) if(exits & (1<<lane)) {
        const value=score[(lane+2)%4]*2-score[lane];
        if(value>best) { best=value; escape=lane; }
      }
    }
    return {anchor:anchor.id,escape,primary:(escape+2)%4,counts:previous?.counts?.slice() || [0,0,0,0]};
  }

  function converge(offers,plan,need,spawns,redirects) {
    const lanes=[[],[],[],[]], chosen=[], taken=plan.counts.slice();
    for(const o of offers) if(o.lane!==plan.escape && o.lane>=0) lanes[o.lane].push(o);
    for(const lane of lanes) lane.sort((a,b)=>a.score-b.score);
    const weights=[60,25,0,15];
    while(chosen.length<need) {
      let best=-1, cost=Infinity;
      for(let i=0;i<4;i++) {
        const lane=(plan.primary+i)%4, queue=lanes[lane];
        while(queue.length && !(queue[0].redirect ? redirects : spawns)) queue.shift();
        if(queue.length && (taken[lane]+0.5)/weights[i]<cost) {
          cost=(taken[lane]+0.5)/weights[i];
          best=lane;
        }
      }
      if(best<0) break;
      const next=lanes[best].shift();
      if(next.redirect) redirects--; else spawns--;
      taken[best]++;
      chosen.push(next);
    }
    return chosen;
  }

  function snapshot({time, phase, exit, players, events, seed, extraction, supplies=[], fights=[], rogues=false}) {
    const emptyArea = () => ({
      active: [], squads: [], downed: 0, reviving: 0, shots15s: 0, downs15s: 0, nearExit: 0
    });
    const regions = Object.fromEntries(sectors.map(key => [key, emptyArea()]));
    const revealed = phase < 2 ? null : exit;
    // Group the wider approach across districts, but count actual defenders separately.
    const siege = phase === 2 && revealed;
    if(siege) regions.Exit = emptyArea();
    const areaOf = pos => siege && distance(pos,revealed)<=80 ? 'Exit' : region(pos);
    const roster = players.map(p => ({...p, region: p.position ? areaOf(p.position) : null}));
    for(const p of roster) {
      if(!p.region) continue;
      const area = regions[p.region];
      if(p.life === 'downed') {
        area.downed++;
        if(p.helper !== null) area.reviving++;
      }
      if(p.life !== 'active') continue;
      area.active.push(p.id);
      if(!area.squads.includes(p.team)) area.squads.push(p.team);
      if(p.region==='Exit' && distance(p.position,revealed)<=defenseRadius) area.nearExit++;
    }
    for(const e of events) {
      if(e.time > time-15000 && e.time <= time)
        regions[e.position ? areaOf(e.position) : e.region][e.down ? 'downs15s' : 'shots15s']++;
    }
    // Keep older district-only replays readable. The engine reports shot
    // coordinates and shooter IDs, including shots across a district line.
    const localized=events.some(e=>!e.down && e.position);
    const teams=new Map(roster.map(p=>[p.id,p.team]));
    const standing = roster.filter(p => p.life === 'active' && p.region);
    for(const [key,area] of Object.entries(regions)) {
      if(!area.active.length) continue;
      const group = standing.filter(p => p.region === key);
      if(localized) area.fire=engagement(group,events,time,teams);
      // Old captures without inventory data keep their original noise policy.
      if(!group.every(p => Number.isFinite(p.ammo))) continue;
      const count = fn => group.filter(fn).length;
      const stock = [0,0,0];
      for(const s of supplies)
        if(group.some(p => Math.abs(s.position[0]-p.position[0])<=80 &&
          Math.abs(s.position[1]-p.position[1])<=80 && distance(s.position,p.position)<=80)) stock[s.kind]++;
      const pvp = fights.reduce((sum,f) => sum + (f.time>time-15000 && f.time<=time &&
        areaOf(f.position)===key ? f.damage : 0),0);
      area.resources = {
        rearming:count(p=>p.returning && !p.ammo), armed:count(p=>p.ammo>0), lowAmmo:count(p=>p.ammo<12), total:group.length,
        protected:count(p=>p.armour>0), hurt:count(p=>p.health<50), lastLife:count(p=>p.lives===1),
        teams:area.squads.length, shortHanded:area.squads.filter(team=>
          standing.filter(p=>p.team===team).length<=2).length,
        tracked:count(p=>p.moving!=null), moving:count(p=>p.moving===true), pvp,
        weapons:stock[0], medicine:stock[1], armor:stock[2], caches:stock[0]+stock[1]+stock[2]
      };
    }
    return {timeMs: time, phase: phases[phase], exit: revealed, players: roster, regions, extraction, rogues, match:matchPace(time,phase,roster,extraction,rogues), seed, rolls: rolls(seed)};
  }

  function pressure(r) {
    const shots='fire' in r ? r.fire?.count || 0 : r.shots15s;
    const ms=r.fire?.ms || 0, count=r.fire?.participants ?? r.active.length;
    if(shots>100 || ms>=30000) return {level:5,event:'OVERRUN',goal:Math.min(100,70+3*(count-1))};
    if(shots>60 || ms>=20000) {
      const major=r.fire?.squads>=2;
      return {level:4,event:'LARGE HORDE',goal:major ? Math.min(65,45+2*(count-1)) : Math.min(45,30+2*(count-1))};
    }
    if(shots>30 || ms>=10000) return {level:3,event:'HORDE',goal:Math.min(25,19+count)};
    if(shots>15) return {level:2,event:'REINFORCE',goal:Math.min(25,17+count)};
    if(shots>5 || ms>=5000) return {level:1,event:'INVESTIGATE',goal:Math.min(12,9+count)};
    return {level:0,event:'PATROL',goal:Math.min(10,5+count)};
  }

  // Adjust the next local target, never actors already in play. Gunfire
  // remains dangerous even during a lull. No down/revive check gates spawns.
  function pacing(r,atExit,afterWave,running) {
    const g = r.resources;
    if(!g) return null;
    const beat = (beat,reason,goalDelta=0) => ({...g,beat,reason,goalDelta});
    if(atExit) return beat('Finale','Exit defense');
    if(pressure(r).level>=3) return beat('Peak','Sustained fire');
    if(g.rearming) return beat('Relief','Rearming after return',-3);
    if(g.pvp>0) return beat('Relief','Squads exchanging fire',-2);
    if(afterWave) return beat('Relief','Recent horde',-3);
    if(g.lowAmmo*2>=g.total)
      return beat('Scavenge',g.weapons ? 'Resupply nearby' : 'Ammunition scarce',g.weapons ? -1 : -3);
    if(g.hurt*2>=g.total)
      return beat('Relief',g.medicine ? 'Wounded near aid' : 'Wounded without aid',g.medicine ? -1 : -2);
    if(g.shortHanded===g.teams && g.lastLife)
      return beat('Relief','Depleted squad',-2);
    if(g.tracked===g.total && !g.moving && g.caches>=3)
      return beat('Build','Holding supplies',2);
    if(running && g.teams>1 && g.moving)
      return beat('Build','Shared district on the run',2);
    if(g.protected*2>=g.total && !g.shortHanded && g.moving)
      return beat('Build','Equipped and moving',1);
    return beat('Steady','Patrol');
  }

  // Roaming is on its own seeded clock. A fight across the map must never
  // consume a quiet district's turn. Only committed crossings advance it.
  function roamingHorde(state,world,space,collect) {
    const plan=world.roam;
    if(!plan || state.rogues || space<8 || state.match?.beat==='Boarding') return;
    const candidates=state.players.filter(p=>p.life==='active' && p.position && p.exits && p.region!=='Exit');
    const order=p=>((p.id-plan.offset+rosterSize(false))%rosterSize(false));
    candidates.sort((a,b)=>(plan.visited[a.region]||0)-(plan.visited[b.region]||0) || order(a)-order(b));
    const goal=Math.min(space,[20,24,28][phases.indexOf(state.phase)]);
    const point=s=>[s.x,s.y];
    const along=(a,b,d)=>{
      const scale=d/Math.max(1,distance(a,b));
      return a.slice(0,2).map((v,i)=>Math.round(v+(b[i]-v)*scale));
    };
    for(const p of candidates) {
      const from=p.position;
      const others=candidates.filter(q=>q.region!==p.region)
        .sort((a,b)=>distance(from,a.position)-distance(from,b.position));
      const intercept=state.exit && plan.intercept && distance(from,state.exit)>110;
      collect?.([p.id],-1);
      const offers=plan.sites.filter(s=>s.owner===p.id && s.hidden && s.safeDistance && s.reachable &&
        s.id!=null && s.route<=204 && s.lane>=0 && s.lane<4);
      if(offers.length<8) continue;
      // Keep a verified exit open, including any lane already reserved for
      // a gunfire response. Start together on one side of the crossing.
      const prior=world.responses[p.region];
      const escape=formation(p,offers.map(s=>({...s,score:s.route})),
        prior?.until>state.timeMs ? prior.approach : null).escape;
      const sites=offers.filter(s=>s.lane!==escape);
      if(sites.length<8) continue;
      const toward=intercept ? state.exit : others[0]?.position;
      const ahead=intercept ? along(from,state.exit,Math.min(80,distance(from,state.exit)-70)) :
        p.heading ? along(from,[from[0]+p.heading[0],from[1]+p.heading[1]],36) : from;
      const loot=plan.loot.filter(pos=>distance(pos,ahead)<=48)
        .sort((a,b)=>distance(a,ahead)-distance(b,ahead))[0];
      const via=(intercept ? ahead : loot || ahead).slice(0,2);
      // Favor a start across the route from the destination. With one
      // occupied district, continue past the crossing to its far side.
      if(toward) sites.sort((a,b)=>distance(point(b),toward)-distance(point(a),toward));
      let pack=[],start;
      for(const lead of sites) {
        const group=sites.filter(s=>(s.x-lead.x)**2+(s.y-lead.y)**2<=48*48);
        if(group.length<=pack.length) continue;
        start=point(lead);
        pack=group.sort((a,b)=>distance(start,point(a))-distance(start,point(b))).slice(0,goal);
        if(pack.length===goal) break;
      }
      if(pack.length<8) continue;
      const end=intercept || !toward ? along(start,via,distance(start,via)+96) : toward.slice(0,2).map(Math.round);
      return {region:p.region,event:'ROAMING HORDE',reason:intercept ? 'Exit interception' :
        loot ? 'Scavenging route' : 'District crossing',goal,startsHorde:true,
        march:{via,end,escape,until:state.timeMs+90000},commands:[{type:'SPAWN',kind:'Walker',sites:pack.map(s=>s.id)}]};
    }
  }

  // The caller supplies confirmed population, reservations and spawn checks.
  // A live frame uses the same budget as the standalone scenarios.
  function evaluate(state, world, collect) {
    const {walkers, predators, pendingWalkers, pendingPredators, apexUsed, overrunUsed,
           available, recoveryUntil, sites} = world;
    const hold = reason => ({event: 'HOLD', reason, commands: []});
    if(state.phase === 'Results' || state.timeMs >= roundClock.end) return [hold('Round over')];
    if(![walkers,predators,pendingWalkers,pendingPredators].every(n => Number.isSafeInteger(n) && n >= 0)
       || !Array.isArray(available) || !world.local || !recoveryUntil || typeof apexUsed !== 'boolean' || typeof overrunUsed !== 'boolean')
      return [hold('Missing population or event history')];
    let free = caps.walkers-walkers-pendingWalkers, special = caps.predators-predators-pendingPredators;
    if(free < 0 || special < 0) return [hold('Existing population exceeds cap')];
    const local = Object.values(world.local).reduce((n, count) => n+count, 0);
    if(!Object.values(world.local).every(n => Number.isSafeInteger(n) && n >= 0)
       || local + available.length > walkers || new Set(available).size !== available.length)
      return [hold('Inconsistent Walker inventory')];
    // Resolve competing regions in one pass, reserving every actor and site once.
    const idle = new Set(available), usedSites = new Set();
    const actors = new Map(world.actors?.map(a => [a.id,a]));
    const positions = new Map(state.players.map(p => [p.id,p.position]));
    const now = state.timeMs;
    const phase = phases.indexOf(state.phase);
    const match = state.match;
    const regroup = match?.beat==='Regroup';
    const unopposed = match?.beat==='Last survivor' || match?.beat==='Last squad';
    const used = {};
    for(const a of actors.values()) used[a.kind]=(used[a.kind]||0)+1;
    let population=walkers, crawlers=used.Crawler||0;
    // Keep the cost of a single server update bounded even during an overrun.
    // Large waves continue across subsequent scans until filled or expired.
    let spawnBudget = 16*commonScale, redirectBudget = 16*commonScale;
    const reserveExit = world.live && now >= roundClock.exit-30000;
    let reserved = reserveExit ? Math.max(0,exitWaveLimit-(world.local.Exit || 0)) : 0;
    // Predators can survive the phase change. Keep the last slot available
    // from round start until the engine actually accepts the Apex.
    let apexReserved = !apexUsed && !used.Apex;
    let hordeDue = world.live && now >= world.nextHorde;
    let surge = !overrunUsed && state.rolls.overrun <= 10 && state.phase !== 'Gather';
    const active = Object.entries(state.regions).filter(([,r]) => r.active.length)
      .map(([key,r]) => [key,r,pacing(r,key==='Exit',world.reliefUntil?.[key]>now,state.phase==='Make the run')])
      .sort(([,a,pa],[,b,pb]) => b.nearExit-a.nearExit || pressure(b).level-pressure(a).level || b.shots15s-a.shots15s ||
        (pb?.goalDelta||0)-(pa?.goalDelta||0) || b.squads.length-a.squads.length || b.active.length-a.active.length);
    if(!active.length) return [hold('No active players with fresh positions')];
    const pack=roamingHorde(state,world,Math.min(spawnBudget,free-reserved),collect);
    if(pack) {
      const claimed=pack.commands[0].sites;
      for(const id of claimed) usedSites.add(id);
      free-=claimed.length;
      population+=claimed.length;
      spawnBudget-=claimed.length;
    }
    const decisions=active.map(([key,r,pace]) => {
      const commands = [];
      // The review log shows the bias in the same units as the final target.
      const decision = (event, reason) => ({region:key, event, reason, commands,
        ...(pace ? {pace:{...pace,goalDelta:pace.goalDelta*commonScale}} : {})});
      const atExit = key === 'Exit';
      const finale=atExit && match?.mode ? match : null;
      if(finale?.beat==='Boarding') return decision('HOLD','Boarding open');
      const pressing=world.local[key] || 0;
      const inbound=world.inbound?.[key] || 0;
      let nearby=pressing+inbound;
      const prior = world.responses?.[key];
      const apex = atExit && apexReserved && special>0;
      let waveHold;
      // Let the defenders clear a push. A shot, a new arrival, or losing
      // progress and crossing the same milestone again cannot refill it.
      if(atExit) {
        if(!r.nearExit || state.extraction?.paused) return decision('HOLD','No standing defender on site');
        const progress=60000-(state.extraction?.remainingMs ?? 60000);
        if(prior?.step >= match.step) waveHold='Defense wave already sent';
        else if(progress-match.step*20000>=6000) waveHold='Between defense waves';
        if(waveHold && !apex) return decision('HOLD',waveHold);
        // Include stragglers, idle crowds and attackers chasing someone
        // else. The route counters alone can miss a packed courtyard.
        let present=0;
        for(const a of actors.values()) {
          if(!common(a.kind)) continue;
          const closing=(a.pressing || a.wave) && r.active.includes(a.owner);
          if(closing || distance([a.x,a.y],state.exit)<=60) present++;
        }
        nearby=Math.max(nearby,present);
      }
      const noise = pressure(r);
      const called = world.calls?.includes(key);
      if(called && noise.level<3) Object.assign(noise,{level:3,event:'HORDE',goal:Math.min(25,19+r.active.length)});
      const rising = prior && noise.level > prior.level;
      if(recoveryUntil[key] > now && !rising && !called) {
        if(!apex) return decision('HOLD','Regional recovery');
        waveHold ||= 'Regional recovery';
      }
      const defenders=atExit ? r.active.filter(id=>distance(positions.get(id),state.exit)<=defenseRadius) : r.active;
      const anchorId=defenders.includes(r.fire?.anchor) ? r.fire.anchor : defenders[0], center=positions.get(anchorId);
      const nearFight=id=>defenders.includes(id) && distance(center,positions.get(id))<=48;
      const sameFight=prior && (!prior.center || distance(center,prior.center)<=60) &&
        (!prior.gunfire || noise.level>=prior.level);
      const continuing = !atExit && sameFight && prior.event !== 'HUNT' && prior.until > now && prior.remaining > 0 &&
        nearby < prior.goal && (!rising || noise.goal*commonScale < prior.goal);
      if(pace && !atExit && !continuing && noise.level<3) {
        if(regroup && !pace.rearming) Object.assign(pace,{beat:'Relief',reason:'Early losses',goalDelta:Math.min(-2,pace.goalDelta)});
        else if(match?.beat==='Build' && pace.goalDelta>=0)
          Object.assign(pace,{beat:'Build',reason:'High survivor count',goalDelta:Math.max(1,pace.goalDelta)});
        else if(unopposed && pace.goalDelta>=0)
          Object.assign(pace,{beat:'Build',reason:match.beat,goalDelta:2});
      }
      const build = !pace || pace.goalDelta>=0;
      const periodic = !continuing && hordeDue && build && !atExit && noise.level < 3 && r.active.length >= 2 && nearby < 15*commonScale;
      const target = r.active.length === 1 && state.players.find(p => p.id === r.active[0]);
      const isolated = state.phase === 'Make the run' && target && !target.restrained &&
        state.players.every(p => p.id === r.active[0] || p.life !== 'active' ||
          (p.position && distance(p.position, target.position) > 48));
      let {level,event,goal} = noise;
      if(atExit) {
        event = 'EXIT HORDE';
        // Real headcounts, independent of the map-wide population scale.
        goal=Math.min(exitWaveLimit,4+2*defenders.length+3*match.step);
        if(pace) pace.reason=match.mode+' · '+['Approach','Pressure','Last push'][match.step];
        if(nearby>=goal) waveHold ||= 'Existing crowd at exit';
        if(waveHold && !apex) return {...decision('HOLD',waveHold),goal,pressing,inbound};
      } else if(continuing) {
        ({level,event} = prior);
      } else if(periodic) {
        event = 'HORDE';
        goal = Math.min(25,Math.max(18,15+2*(r.active.length-1)+2*(r.squads.length-1)));
      } else if(surge && level >= 3 && level < 5) {
        event = 'OVERRUN';
        goal = Math.min(100,70+3*(r.active.length-1));
      } else if(!level && isolated && build) {
        event = 'HUNT';
      } else if(!level && (!world.live || now < 6000)) return decision('HOLD','Quiet region');
      if(pace && !atExit) {
        if(continuing || periodic || level>=3) {
          pace.goalDelta = 0;
          if(periodic || level>=3 || event==='HORDE') {
            pace.beat='Peak';
            pace.reason=continuing ? 'Completing wave' : periodic ? 'Scheduled horde' : 'Sustained fire';
          } else {
            pace.beat='Steady';
            pace.reason='Completing patrol';
          }
        } else goal+=pace.goalDelta;
      }
      const blocked = [];
      if(!atExit && event==='INVESTIGATE') goal=Math.max(8,Math.min(12,goal));
      if(!atExit && event==='REINFORCE') goal=Math.max(18,Math.min(25,goal));
      // Stored responses, inbound actors and reservations use real headcounts.
      // Continue an existing wave without multiplying its remaining target again.
      if(!atExit) goal = continuing ? prior.goal : goal*commonScale;
      const wave=/HORDE|OVERRUN/.test(event);
      const directed=wave && world.routed;
      const offers=[];
      let ranked, approach;
      for(const id of idle) {
        const a=actors.get(id);
        if(a && (!defenders.includes(a.owner) || a.route>42 || (level && !nearFight(a.owner)))) continue;
        offers.push({id,owner:a?.owner,route:a?.route || 0,lane:a?.lane,redirect:true});
      }
      let requested=0;
      if(directed) {
        // A survivor away from the navigation grid can share a nearby
        // teammate's route. Never guess at an escape when both are missing.
        const anchor=state.players.find(p=>p.id===anchorId && p.exits) ||
          state.players.find(p=>p.exits && nearFight(p.id));
        if(!anchor) return decision('HOLD','No verified escape route');
        collect?.(r.active,0);
        for(const site of sites || []) if(site.region===key && !usedSites.has(site.id) &&
          site.hidden && site.safeDistance && site.reachable && site.route<=84) offers.push(site);
        const valid=offers.filter(o=>o.lane>=0 && o.lane<4 && nearFight(o.owner)).map(o=>{
          // Approach the defended site even if the first survivor is running away.
          if(apex && !o.redirect) return {...o,score:o.route+distance([o.x,o.y],state.exit)};
          const heading=anchor.heading;
          const ahead=heading ? [heading[0],heading[1],-heading[0],-heading[1]][o.lane]/Math.max(1,Math.hypot(...heading)) : 0;
          return {...o,score:o.route+distance(center,positions.get(o.owner))*0.5-ahead*(finale?.mode==='Solo'?28:10)};
        });
        // Escalating a fight can add a flank without closing the route
        // left by the preceding wave. Start fresh lane counts for a new wave.
        const previous=sameFight && prior.until>now && prior.approach;
        const canPlace=o=>!o.redirect && o.apexSafe!==false;
        const placements=apex ? valid.filter(canPlace) : [];
        approach=formation(anchor,placements.length ? placements : valid,continuing ? previous :
          {escape:pack?.region===key ? pack.march.escape : previous?.escape});
        ranked=valid.filter(o=>o.lane!==approach.escape).sort((a,b)=>a.score-b.score);
        if(atExit && ranked.length) {
          // A single navigable approach per push gives defenders a front
          // to cover. Prefer another angle next time if the layout allows.
          const last=prior?.approach?.primary;
          // Require a route with Apex headroom. After a rejection, prefer
          // a fresh site on the committed front when possible.
          const preferred=o=>waveHold ? o.lane===last : o.lane!==last;
          if(apex) ranked.sort((a,b)=>Number(canPlace(b))-Number(canPlace(a)) ||
            (a.apexFailures||0)-(b.apexFailures||0) || Number(preferred(b))-Number(preferred(a)));
          const front=apex ? ranked[0] : ranked.find(preferred) || ranked[0];
          approach.primary=front.lane;
          // Lanes are relative to a survivor's own route graph.
          ranked=ranked.filter(o=>o.owner===front.owner && o.lane===front.lane);
        }
      }
      function spawn(kind, count) {
        if(!count) return;
        if(limits[kind] && (used[kind]||0)>=limits[kind][phase]) { blocked.push(kind+' phase limit'); return; }
        const slots = kind === 'Walker' ? free : special;
        const reserve = kind === 'Walker' ? (atExit ? 0 : reserved) : Number(kind!=='Apex' && apexReserved);
        const budget = Math.max(0,slots-reserve);
        const allowed = Math.min(budget, count, spawnBudget);
        if(allowed < count) {
          if(spawnBudget < Math.min(budget,count)) blocked.push('Scan budget');
          else if(budget < slots) blocked.push('Exit reserve');
          else blocked.push(kind === 'Walker' ? 'Walker cap' : 'Predator cap');
        }
        if(!allowed) return;
        if(!sites) { blocked.push('Spawn checks unavailable'); return; }
        if(!ranked) {
          // Ranking needs all alternatives. An unranked patrol consumes a
          // prefix, including any sites already claimed by a special.
          if(world.routed && level) {
            collect?.(r.active,0);
            ranked=sites.filter(s=>nearFight(s.owner)).sort((a,b)=>a.route-b.route);
          } else collect?.(r.active,requested+=allowed);
        }
        const selected = [];
        for(const site of ranked || sites) {
          if(kind==='Apex' && site.apexSafe===false) continue;
          if(site.redirect || site.region !== key || site.id == null || usedSites.has(site.id) ||
             site.hidden !== true || site.safeDistance !== true || site.reachable !== true) continue;
          usedSites.add(site.id);
          selected.push(site.id);
          if(selected.length === allowed) break;
        }
        if(selected.length < allowed) blocked.push('Insufficient safe sites');
        if(!selected.length) return;
        if(kind==='Walker' && world.live) {
          population+=selected.length;
          // Match the per-phase engine limits so a full Crawler quota
          // leaves the remaining safe sites available to Walkers.
          const quota=Math.min([5,10,14][phase]*commonScale,Math.round(population*[.05,.10,.15][phase]));
          const count=Math.min(selected.length,Math.max(0,quota-crawlers));
          if(count) {
            // Favor safe sites ahead of moving survivors. The engine checks
            // visibility, reachability and clearance again before committing.
            const ranked=selected.map(id=>{
              const site=sites.find(s=>s.id===id), p=state.players.find(p=>p.id===site.owner);
              const ahead=p?.moving && p.heading ?
                (site.x-p.position[0])*p.heading[0]+(site.y-p.position[1])*p.heading[1] : 0;
              return {id,ahead};
            }).sort((a,b)=>b.ahead-a.ahead);
            const crawl=new Set(ranked.slice(0,count).map(s=>s.id));
            crawlers+=count;
            commands.push({type:'SPAWN',kind:'Crawler',sites:[...crawl]});
            if(count<selected.length) commands.push({type:'SPAWN',kind,sites:selected.filter(id=>!crawl.has(id))});
          } else commands.push({type:'SPAWN',kind,sites:selected});
        } else commands.push({type:'SPAWN',kind,sites:selected});
        used[kind]=(used[kind]||0)+selected.length;
        spawnBudget -= selected.length;
        if(kind === 'Walker') free -= selected.length;
        else {
          special -= selected.length;
          if(kind==='Apex') apexReserved=false;
        }
      }
      const predatorsHere = world.localPredators?.[key] || 0;
      // A crowded exit or a rejected placement must never require another
      // common wave to get the Apex onto the map.
      if(waveHold) {
        spawn('Apex',1);
        return {...decision(commands.length ? 'APEX' : 'HOLD',waveHold),approach,goal,pressing,inbound};
      }
      const group = state.players.filter(p=>defenders.includes(p.id));
      const clustered = !!r.resources && group.some(p=>group.filter(q=>p.team===q.team &&
        distance(p.position,q.position)<16).length>=3);
      const camping = group.some(p=>p.stationaryMs>=15000);
      const lone = group.find(p=>p.moving && !p.restrained &&
        state.players.every(q=>p.id===q.id || q.life!=='active' ||
          (q.position && distance(p.position,q.position)>48)));
      let tactic=called?'Screamer call':'';
      if(apex) spawn('Apex',1);
      else if(finale && finale.mode!=='Contested' && !used.Apex && predatorsHere<2 &&
              (finale.step>0 || (predatorsHere && (camping || clustered)))) {
        const kind=finale.mode==='Solo' && !used.Stalker && !group[0]?.restrained && group[0]?.moving ?
          'Stalker' : !used.Screamer ? 'Screamer' : 'Brute';
        spawn(kind,1);
        tactic=kind==='Stalker' ? 'Intercept runner' : kind==='Screamer' ? 'Displace defenders' : 'Break formation';
      }
      else if(atExit && predatorsHere && predatorsHere<2 && !used.Screamer && !used.Apex && (camping || clustered)) {
        spawn('Screamer',1);
        tactic='Displace defenders';
      }
      else if(atExit && predatorsHere < Math.min(finale?.mode==='Contested'?2:3,r.squads.length)) spawn('Brute',1);
      else if(!atExit && !predatorsHere && (level >= 4 || event === 'OVERRUN')) spawn('Screamer',1);
      else if(!predatorsHere && build && phase>0 && clustered) {
        spawn('Brute',1);
        tactic='Break formation';
      } else if(!predatorsHere && build && camping && now>=45000) {
        spawn('Screamer',1);
        tactic='Displace stationary survivors';
      } else if(!predatorsHere && build && lone && !atExit && now>=45000) {
        spawn('Stalker',1);
        tactic='Intercept isolated runner';
        if(commands.length) commands.push({type:'HUNT',initialTarget:lone.id,
          lastKnownPosition:[...lone.position],expiresMs:now+30000});
      } else if(event === 'HUNT' && target && !target.restrained) {
        if(!predatorsHere) spawn('Stalker',1);
        if(commands.length) commands.push({type:'HUNT', initialTarget:target.id, lastKnownPosition:[...target.position],
                                          expiresMs:now+30000});
        else event = 'PATROL';
      }
      // Inbound wave members reserve places while closing, but are reported
      // separately from actual threats. Idle bodies require a short route.
      const need=Math.min(Math.max(0,goal-nearby),continuing ? prior.remaining : goal);
      let redirected;
      if(approach) {
        const budget=Math.min(spawnBudget,Math.max(0,free-(atExit?0:reserved)));
        const chosen=converge(ranked.filter(o=>o.redirect || !usedSites.has(o.id)),approach,need,budget,redirectBudget);
        redirected=chosen.filter(o=>o.redirect).map(o=>o.id);
        ranked=chosen.filter(o=>!o.redirect);
      } else {
        redirected=offers.sort((a,b)=>a.route-b.route).slice(0,Math.min(need,redirectBudget)).map(o=>o.id);
      }
      for(const id of redirected) idle.delete(id);
      redirectBudget -= redirected.length;
      if(redirected.length) commands.push({type:atExit ? 'CONVERGE' : 'INVESTIGATE', walkers:redirected});
      spawn('Walker',need-redirected.length);
      const added = redirected.length + commands.reduce((n,c) => n+(common(c.kind) ? c.sites.length : 0),0);
      if(event === 'OVERRUN' && added) surge = false;
      if(atExit) reserved = Math.max(0,reserved-added);
      if(added && (periodic || level >= 3)) hordeDue = false;
      const reason = blocked.join(', ') || (!commands.length ? 'Local group sufficient' : atExit ? 'Exit approach' :
        continuing ? 'Wave in progress' : periodic ? 'Periodic horde' : level ? 'Gunfire' :
        event === 'HUNT' ? 'Isolated survivor' : 'Occupied district');
      const result = decision(commands.length ? event : 'HOLD',reason);
      if(tactic && commands.length) result.tactic=tactic;
      Object.assign(result,{goal,pressing,inbound});
      if(approach) result.approach=approach;
      if(commands.length) {
        result.response = {level,event,goal,remaining:need,until:continuing ? prior.until : now+(wave?30000:18000),
          ...(atExit ? {step:match.step} : {}),
          center:continuing ? prior.center : center,approach,gunfire:continuing ? prior.gunfire : !atExit && !called && !periodic && level>0};
        result.recoveryMs = atExit ? (finale?.mode==='Contested' ? 10000 : 8000-1000*(finale?.step||0)) : level >= 3 ? 6000 : level ? 9000 : 15000;
        result.startsHorde = !continuing && (periodic || (!atExit && level >= 3));
      }
      return result;
    });
    if(pack) decisions.push(pack);
    return decisions;
  }

  // Opposite districts give every starting corner one nearby route. Keep
  // this in checkpoint.HUBS order (north, south, west, east).
  const opposite = [1,0,3,2];
  // Favor a cache that two surviving groups can reach. During regroup,
  // give the nearest group a shorter trip instead. Never consult
  // the selected exit. The siren is in the building beside the first cache.
  function runPlan(hubs, state, seed, recent=[]) {
    const groups = new Map();
    for(const p of state?.players || []) {
      if(p.life!=='active' || !p.position) continue;
      const distances=groups.get(p.team) || hubs.map(()=>Infinity);
      hubs.forEach((h,i)=>distances[i]=Math.min(distances[i],distance(h,p.position)));
      groups.set(p.team,distances);
    }
    const scores=hubs.map((_,i)=>{
      const d=[...groups.values()].map(g=>g[i]).sort((a,b)=>a-b);
      const cost=state?.match?.beat==='Regroup' ? d[0] : d[1] ?? d[0];
      return (cost ?? 0) + (d[0]<35 ? 100 : 0) + ((seed >>> (i*8))&255)*.55;
    });
    // Rotating the hub also rotates the opposite radio through all four sites.
    const previous=recent[recent.length-1];
    const cycle=recent.length===4 ? [] : recent;
    const sites=hubs.map((_,i)=>i);
    const supplies=sites.filter(i=>!cycle.some(p=>p%4===i));
    supplies.sort((a,b)=>scores[a]-scores[b]);
    const hub=supplies.find(i=>previous===undefined || i!==previous%4);
    return hub+4*opposite[hub];
  }

  const rotationKey='blackwood.runSites';
  function loadRotation() {
    try {
      const recent=JSON.parse(globalThis.localStorage.getItem(rotationKey));
      if(Array.isArray(recent) && recent.length<=4 && recent.every(p=>
        Number.isInteger(p) && p>=0 && p<16 && opposite[p%4]===(p>>2))) return recent;
    } catch {} // Storage can be unavailable in a private browser.
    return [];
  }

  function observe(publish, newSeed = () => crypto.getRandomValues(new Uint32Array(1))[0], rogues=false) {
    let events, frame, seed, extraction, nextHorde, world, recoveryUntil, responses, apexUsed, overrunUsed, orders, report;
    let fights, movement, reliefUntil, calls, anchors, returns, apexFailures;
    let plan, recent=loadRotation(), nextRoam, visits, roll, lastCue, traveling;
    const nextRoll=()=>roll=(Math.imul(roll,1664525)+1013904223)>>>0;
    const crossingPlan = () => ({visited:{...visits},offset:roll>>>28,intercept:!!(roll&1),
      loot:frame.supplies.map(s=>s.position),sites:[]});
    const kinds = ['Walker','Stalker','Screamer','Brute','Apex','Crawler'];
    return {
      reset() {
        report = null;
        recoveryUntil = {};
        reliefUntil = {};
        fights = new Map();
        movement = new Map();
        anchors = new Map();
        returns = new Map();
        calls = [];
        responses = {};
        extraction = null;
        nextHorde = 45000;
        apexUsed = overrunUsed = false;
        apexFailures = new Map();
        events = [];
        frame = null;
        seed = newSeed();
        roll=seed^0x6d2b79f5;
        visits={};
        lastCue=new Map();
        traveling=new Map();
        nextRoam=60000+nextRoll()%30001;
        plan = undefined;
        publish(null);
      },
      runPlan(hubs) {
        if(plan!==undefined) return plan;
        plan=runPlan(hubs,report?.state,seed,recent);
        if(recent.length===4) recent=[];
        recent.push(plan);
        try { globalThis.localStorage.setItem(rotationKey,JSON.stringify(recent)); } catch {}
        return plan;
      },
      open(alive,teams) {
        extraction ??= {alive,teams,seats:capacity(alive,teams),boarding:0};
        return extraction.seats;
      },
      defend(boarding, remainingMs, paused) {
        if(extraction) Object.assign(extraction,{boarding,remainingMs,paused:!!paused});
      },
      scream(time,x,y) {
        calls.push({time,position:[x,y]});
      },
      activity(time,x,y,down,actor) {
        events.push({time,position:[x,y],down:!!down,actor});
      },
      pvp(time,x,y,damage) {
        // One bucket per second per district. Retain only the recent window.
        if(!(damage>0)) return;
        const position=[x,y], second=Math.floor(time/1000);
        const key=region(position)+'/'+(second%16);
        const old=fights.get(key);
        fights.set(key,{time,position,second,damage:damage+(old?.second===second ? old.damage : 0)});
      },
      begin(time,phase,exit) {
        events = events.filter(e => e.time > time-40000);
        for(const [key,f] of fights) if(f.time<=time-15000) fights.delete(key);
        calls=calls.filter(c=>time-c.time<=6000);
        frame = {time,phase,exit,players:[],events,seed,rogues,supplies:[],fights:[...fights.values()],extraction:extraction && {...extraction}};
        world = {live:true,routed:true,nextHorde,walkers:0,predators:0,pendingWalkers:0,pendingPredators:0,local:{},inbound:{},localPredators:{},responses:{...responses},
          available:[],sites:[],recoveryUntil:{...recoveryUntil},reliefUntil:{...reliefUntil},apexUsed,overrunUsed,actors:[],retired:[]};
      },
      supply(x,y,kind) {
        frame.supplies.push({position:[x,y],kind});
      },
      player(id,team,life,health,helper,position,ammo,armour,livesLeft,restrained=false) {
        let moving=null,heading=null,stationaryMs=0;
        if(life===0 && position) {
          const anchor=anchors.get(id);
          if(!anchor || distance(anchor.position,position)>9) anchors.set(id,{time:frame.time,position});
          else stationaryMs=frame.time-anchor.time;
          const history=movement.get(id) || [];
          while(history.length && frame.time-history[0].time>9000) history.shift();
          if(history.length && frame.time-history[0].time>=6000)
            moving=distance(position,history[0].position)>=20;
          if(moving) heading=[position[0]-history[0].position[0],position[1]-history[0].position[1]];
          if(!history.length || frame.time-history[history.length-1].time>=1000)
            history.push({time:frame.time,position});
          movement.set(id,history);
        } else { movement.delete(id); anchors.delete(id); }
        // Waiting at zero health means a queued return. The initial spawn
        // also waits for the client, with its starting health already set.
        if(life===4 && health===0) returns.set(id,frame.time+20000);
        if(ammo>0 || life===2 || life===3) returns.delete(id);
        const returning=life===0 && returns.get(id)>frame.time;
        frame.players.push({id,team,life:lives[life],returning,health,helper:helper < 0 ? null : helper,position,ammo,armour,lives:livesLeft,moving,heading,stationaryMs,restrained});
      },
      distant(x,y) {
        let living=false;
        for(const p of frame.players) {
          if(p.life!=='active' && p.life!=='downed') continue;
          if(!p.position) return false;
          living=true;
          const dx=p.position[0]-x, dy=p.position[1]-y;
          if(Math.abs(dx)>130 || Math.abs(dy)>130) continue;
          if(!(Math.hypot(dx,dy)>130)) return false;
        }
        return living;
      },
      retired(id,kind) { world.retired.push({id,kind:kinds[kind]}); },
      routes(id,exits) {
        const p=frame.players.find(p=>p.id===id);
        if(p) p.exits=exits;
      },
      actor(id,kind,x,y,hp,idle,owner,route,lane,pressing,wave) {
        world.actors.push({id,kind:kinds[kind],x,y,hp,idle:!!idle,owner,route,lane,pressing,wave});
        if(!common(kinds[kind])) world.predators++;
        else world.walkers++;
      },
      site(id,x,y,owner,route,lane,apexSafe=true) {
        const site={id,x,y,owner,route,lane,apexSafe,hidden:true,safeDistance:true,reachable:true};
        if(apexFailures.has(id)) site.apexFailures=apexFailures.get(id);
        world.sites.push(site);
      },
      crossingDue() {
        return !rogues && frame.time>=nextRoam && frame.phase<3 && extraction?.remainingMs!==0;
      },
      stage(id,x,y,owner,route,lane) {
        if(!this.crossingDue()) return;
        world.roam ??= crossingPlan();
        world.roam.sites.push({id,x,y,owner,route,lane,hidden:true,safeDistance:true,reachable:true});
      },
      plan(sample) {
        const state = snapshot(frame);
        const active = state.players.filter(p=>p.position && p.life==='active');
        const anchors=new Map(active.map(p=>[p.id,p]));
        for(const a of world.actors) {
          const walker=common(a.kind);
          if(!walker) {
            let best=96;
            for(const p of active) {
              const d=distance(p.position,[a.x,a.y]);
              if(d<best) { a.owner=p.id; a.route=best=d; }
            }
            a.pressing=!a.idle;
          }
          const p=anchors.get(a.owner);
          if(!p || (walker && !Number.isFinite(a.route))) continue;
          const r=state.regions[p.region], center=anchors.get(r.fire?.anchor);
          if(walker && center && distance(center.position,p.position)>48) continue;
          if(walker && a.idle) {
            if(a.route<=42 && a.lane>=0) world.available.push(a.id);
            continue;
          }
          const counts=!walker ? world.localPredators : a.pressing ? world.local :
            a.wave && a.route<=84 ? world.inbound : null;
          if(counts) counts[p.region]=(counts[p.region] || 0)+1;
        }
        for(const site of world.sites)
          site.region = anchors.get(site.owner)?.region;
        world.calls=calls.map(c=>state.exit && distance(c.position,state.exit)<=80?'Exit':region(c.position));
        // The native supplier is synchronous and valid for this plan only.
        // A crossing can stop after the first district with a viable pack.
        if(sample && this.crossingDue()) world.roam ??= crossingPlan();
        const collect=sample && ((ids,wanted)=>{
          const first=world.sites.length;
          sample(ids.reduce((mask,id)=>mask|(1<<id),0),wanted);
          for(let i=first;i<world.sites.length;i++) {
            const site=world.sites[i];
            site.region=anchors.get(site.owner)?.region;
          }
        });
        const decisions = evaluate(state,world,collect);
        if(world.roam && !world.roam.sites.length) delete world.roam;
        for(const {id} of world.retired) traveling.delete(id);
        orders = [];
        for(const d of decisions) {
          const hunt = d.commands.find(c => c.type === 'HUNT');
          for(const c of d.commands) {
            if(c.type === 'SPAWN') for(const id of c.sites) {
              const site = d.march ? world.roam.sites.find(s=>s.id===id) :
                world.sites.find(s => s.id === id && s.region === d.region);
              orders.push({d,kind:kinds.indexOf(c.kind),id,lane:site.lane,wave:common(c.kind) && /HORDE|OVERRUN/.test(d.event),owner:c.kind==='Stalker' && hunt ? hunt.initialTarget : site.owner});
            }
            if(c.walkers) for(const id of c.walkers) {
              const a=world.actors.find(a=>a.id===id);
              orders.push({d,kind:-1,id,lane:a.lane,wave:/HORDE|OVERRUN/.test(d.event),owner:a.owner});
            }
          }
        }
        report = {dryRun:false,caps,state,world,decisions,accepted:[],alerts:[]};
        return orders.length;
      },
      rebuilding() { return report.state.match.beat==='Regroup'; },
      intercepting() {
        const m=report.state.match;
        return m.beat==='Finale' && (m.mode==='Solo' || m.mode==='Squad');
      },
      order(i) { return orders[i]; },
      accept(i,slot) {
        const {d,kind,id,owner,lane} = orders[i];
        traveling.delete(slot);
        report.accepted.push({region:d.region,event:d.event,kind:kinds[kind] || 'Redirect',id,owner,slot,lane});
        if(kind === 4) {
          apexUsed = true;
          if(d.event==='APEX') return; // Preserve wave progress and recovery on a solo arrival.
        }
        if(d.march) {
          if(!d.acceptedWalkers) {
            visits[d.region]=frame.time;
            nextRoam=frame.time+65000+nextRoll()%25001;
          }
          d.acceptedWalkers=(d.acceptedWalkers||0)+1;
          return;
        }
        if(d.approach && orders[i].wave) d.approach.counts[lane]++;
        // The server may reject individual sites after planning. Carry only
        // the unfilled part of a committed wave and never extend its lifetime.
        if(world.calls.includes(d.region)) calls=calls.filter(c=>
          (report.state.exit && distance(c.position,report.state.exit)<=80?'Exit':region(c.position))!==d.region);
        d.acceptedWalkers = (d.acceptedWalkers || 0) + Number(kind <= 0 || kind===5);
        const wave = {...d.response,remaining:d.region==='Exit' ? 0 : d.response.remaining-d.acceptedWalkers};
        responses[d.region] = wave;
        recoveryUntil[d.region] = frame.time + (wave.remaining ? 3000 : d.recoveryMs);
        if((kind <= 0 || kind===5) && d.event === 'OVERRUN') overrunUsed = true;
        if((kind <= 0 || kind===5) && d.startsHorde) {
          nextHorde = frame.time + 75000;
          reliefUntil[d.region] = frame.time + 32000;
        }
      },
      finish() {
        // The engine rechecks visibility and clearance at full Apex height.
        // Try other nodes first, but allow reuse if cover or occupancy changes.
        if(!apexUsed) for(const o of orders) if(o.kind===4)
          apexFailures.set(o.id,(apexFailures.get(o.id)||0)+1);
        if(!rogues && report.state.phase!=='Results') {
          const listeners=report.state.players.filter(p=>p.position && (p.life==='active' || p.life==='downed'));
          function warn(pos,heard) {
            for(const p of listeners) {
              if(heard?.has(p.id) || distance(pos,p.position)>96) continue;
              heard?.add(p.id);
              if(frame.time-(lastCue.get(p.id)??-Infinity)<30000) continue;
              lastCue.set(p.id,frame.time);
              report.alerts.push(p.id);
            }
          }
          // A distant crossing can reach another squad later. Follow the
          // accepted engine slots only until death, reassignment or expiry.
          if(traveling.size) {
            const live=new Map(world.actors.map(a=>[a.id,a]));
            for(const [slot,pack] of traveling) {
              const a=live.get(slot);
              if(!a || frame.time>=pack.until) traveling.delete(slot);
              else warn([a.x,a.y],pack.heard);
            }
          }
          for(const d of report.decisions) {
            if(!d.acceptedWalkers || !(d.startsHorde || d.event==='EXIT HORDE')) continue;
            const pack=d.march && {until:d.march.until,heard:new Set()};
            if(pack) warn(d.march.via,pack.heard);
            for(const a of report.accepted) {
              if(a.region!==d.region || a.event!==d.event || !(common(a.kind) || a.kind==='Redirect')) continue;
              if(pack) { traveling.set(a.slot,pack); continue; }
              const source=(a.kind==='Redirect' ? world.actors : world.sites).find(s=>s.id===a.id);
              if(source) warn([source.x,source.y],pack?.heard);
            }
          }
        }
        publish(report);
      }
    };
  }
  const api = {caps, roundClock, defenseRadius, rosterSize, capacity, snapshot, evaluate, observe, region, runPlan};
  if(typeof module === 'object' && module.exports) module.exports = api;
  else window.BlackwoodDirector = api;
})();
