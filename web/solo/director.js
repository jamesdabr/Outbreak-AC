// Blackwood solo policy. The embedded server validates and commits each order.
(function () {
  'use strict';
  const caps = Object.freeze({walkers: 384, predators: 3, apexPerRound: 1});
  const common = kind => kind==='Walker' || kind==='Crawler';
  const limits = {Stalker:[1,2,2],Screamer:[1,2,2],Brute:[0,1,2],Apex:[0,0,1]};
  const phases = ['Gather', 'Make the run', 'Attempt to exit', 'Results'];
  const lives = ['active', 'downed', 'eliminated', 'extracted', 'waiting'];
  const sectors = ['NW','N','NE','W','Central','E','SW','S','SE'];
  const cell = n => Math.min(2, Math.max(0, Math.floor(n*3/1024)));
  const region = ([x,y]) => sectors[cell(y)*3 + cell(x)];
  const distance = (a,b) => Math.hypot(a[0]-b[0], a[1]-b[1]);

  // Separate reproducible rolls. Evaluation frequency cannot change eligibility.
  function rolls(seed) {
    let state = seed >>> 0;
    function next() {
      state = (Math.imul(state, 1664525) + 1013904223) >>> 0;
      return Math.floor(100 * state / 4294967296) + 1;
    }
    return {overrun: next(), apex: next()};
  }

  // The server fixes this offer at the start of the last phase. Count
  // recoverable survivors too, so rescuing someone never costs a seat.
  function capacity(alive, teams) {
    if(teams <= 1) return alive;
    return Math.min(alive, Math.max(2, Math.ceil(alive * (teams === 2 ? 2/3 : teams === 3 ? 0.6 : 0.5))));
  }

  // Soft population targets for a full Blackwood roster. A temporary
  // knockdown or a return queue does not count as a permanent loss.
  function matchPace(time,phase,roster,extraction) {
    const live=roster.filter(p=>['active','downed','waiting'].includes(p.life));
    const left=live.length, teams=new Set(live.map(p=>p.team)).size;
    const stage=phase===2 ? (extraction?.remainingMs ?? 60000) : 60000;
    const mode=phase!==2 || !left ? null : teams>1 ? 'Contested' : left>1 ? 'Squad' : 'Solo';
    const step=stage<=20000 ? 2 : stage<=40000 ? 1 : 0;
    const match={left,teams,mode,step,beat:'Steady'};
    if(phase===2) match.beat=stage===0 ? 'Boarding' : 'Finale';
    else if(phase<2 && roster.length===16 && left) {
      const [low,high]=time<=180000 ? [13,16] : time<=300000 ? [10,14] :
        time<=480000 ? [8,12] : [6,10];
      match.beat=left===1 ? 'Last survivor' : teams===1 ? 'Last squad' :
        left<low || (time<300000 && teams<3) ? 'Regroup' : left>high ? 'Build' : 'Steady';
    }
    return match;
  }

  // Rank only the hidden, reachable sites offered by the server. Distribute
  // consecutive orders around the approach, favoring gaps ahead of a runner.
  function exitSites(sites,players,exit,match) {
    const lanes=[[],[],[],[]];
    for(const s of sites) {
      const p=players.get(s.owner);
      const dx=s.x-exit[0], dy=s.y-exit[1];
      const lane=Math.abs(dx)>Math.abs(dy) ? (dx>0?0:2) : (dy>0?1:3);
      const offset=p?.position ? [s.x-p.position[0],s.y-p.position[1]] : [dx,dy];
      const range=Math.hypot(...offset);
      const h=p?.heading;
      const alignment=h ? (offset[0]*h[0]+offset[1]*h[1])/Math.max(1,range*Math.hypot(...h)) : 0;
      const score=range-(match.mode==='Solo'?28:10)*alignment;
      lanes[lane].push({site:s,score});
    }
    for(const lane of lanes) lane.sort((a,b)=>a.score-b.score);
    const order=lanes.filter(l=>l.length).sort((a,b)=>a[0].score-b[0].score);
    const ranked=[];
    for(let i=0;ranked.length<sites.length;i++)
      for(const lane of order) if(lane[i]) ranked.push(lane[i].site);
    return ranked;
  }

  function snapshot({time, phase, exit, players, events, seed, extraction, supplies=[], fights=[]}) {
    const emptyArea = () => ({
      active: [], squads: [], downed: 0, reviving: 0, shots15s: 0, downs15s: 0, nearExit: 0
    });
    const regions = Object.fromEntries(sectors.map(key => [key, emptyArea()]));
    const revealed = phase < 2 ? null : exit;
    // Group the exit approach across district boundaries, including a lone defender.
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
      if(p.region==='Exit') area.nearExit++;
    }
    for(const e of events) {
      if(e.time > time-15000 && e.time <= time)
        regions[e.position ? areaOf(e.position) : e.region][e.down ? 'downs15s' : 'shots15s']++;
    }
    // Count each live pickup only once per group. This is proximity, not a
    // guarantee of a traversable route or a reservation for any one squad.
    const standing = roster.filter(p => p.life === 'active' && p.region);
    for(const [key,area] of Object.entries(regions)) {
      if(!area.active.length) continue;
      const group = standing.filter(p => p.region === key);
      // Old captures without inventory data keep their original noise policy.
      if(!group.every(p => Number.isFinite(p.ammo))) continue;
      const count = fn => group.filter(fn).length;
      const stock = [0,0,0];
      for(const s of supplies)
        if(group.some(p => distance(s.position,p.position)<=80)) stock[s.kind]++;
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
    return {timeMs: time, phase: phases[phase], exit: revealed, players: roster, regions, extraction, match:matchPace(time,phase,roster,extraction), seed, rolls: rolls(seed)};
  }

  // Noise belongs to a district, so opposing teams contribute to the same
  // response. The goal counts Walkers already nearby, including reinforcements.
  function pressure(r) {
    const shots = r.shots15s, count = r.active.length;
    if(shots > 100) return {level:5, event:'OVERRUN', goal:Math.min(60, 40+3*(count-1))};
    if(shots > 60) return {level:4, event:'LARGE HORDE', goal:Math.min(40, 30+2*(count-1))};
    if(shots > 30) return {level:3, event:'HORDE', goal:Math.min(25, 19+count)};
    if(shots > 15) return {level:2, event:'REINFORCE', goal:Math.min(18, 13+count)};
    if(shots > 5) return {level:1, event:'INVESTIGATE', goal:Math.min(14, 9+count)};
    return {level:0, event:'PATROL', goal:Math.min(10, 5+count)};
  }

  // Adjust the next local target, never actors already in play. Gunfire
  // remains dangerous even during a lull. No down/revive check gates spawns.
  function pacing(r,atExit,afterWave,running) {
    const g = r.resources;
    if(!g) return null;
    const beat = (beat,reason,goalDelta=0) => ({...g,beat,reason,goalDelta});
    if(atExit) return beat('Finale','Exit defense');
    if(r.shots15s>30) return beat('Peak','Sustained fire');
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

  // The caller supplies confirmed population, reservations and spawn checks.
  // A live frame uses the same budget as the standalone scenarios.
  function evaluate(state, world) {
    const {walkers, predators, pendingWalkers, pendingPredators, apexUsed, overrunUsed,
           available, recoveryUntil, sites} = world;
    const hold = reason => ({event: 'HOLD', reason, commands: []});
    if(state.phase === 'Results' || state.timeMs >= 900000) return [hold('Round over')];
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
    let spawnBudget = 16, redirectBudget = 16;
    const reserveExit = world.live && now >= 570000;
    let reserved = reserveExit ? Math.max(0,25-(world.local.Exit || 0)) : 0;
    let specialReserve = reserveExit && !world.localPredators?.Exit ? 1 : 0;
    let hordeDue = world.live && now >= world.nextHorde;
    let surge = !overrunUsed && state.rolls.overrun <= 10 && state.phase !== 'Gather';
    const active = Object.entries(state.regions).filter(([,r]) => r.active.length)
      .map(([key,r]) => [key,r,pacing(r,key==='Exit',world.reliefUntil?.[key]>now,state.phase==='Make the run')])
      .sort(([,a,pa],[,b,pb]) => b.nearExit-a.nearExit || b.shots15s-a.shots15s ||
        (pb?.goalDelta||0)-(pa?.goalDelta||0) || b.squads.length-a.squads.length || b.active.length-a.active.length);
    if(!active.length) return [hold('No active players with fresh positions')];
    return active.map(([key,r,pace]) => {
      const commands = [];
      const decision = (event, reason) => ({region:key, event, reason, commands,...(pace ? {pace} : {})});
      const atExit = key === 'Exit';
      const finale=atExit && match?.mode ? match : null;
      if(finale?.beat==='Boarding') return decision('HOLD','Boarding open');
      const nearby = world.local[key] || 0;
      const prior = world.responses?.[key];
      const noise = pressure(r);
      const called = world.calls?.includes(key);
      if(called && noise.level<3) Object.assign(noise,{level:3,event:'HORDE',goal:19+r.active.length});
      const rising = prior && noise.level > prior.level;
      if(recoveryUntil[key] > now && !rising && !called) return decision('HOLD','Regional recovery');
      const continuing = !atExit && prior && prior.event !== 'HUNT' && prior.until > now && prior.remaining > 0 &&
        nearby < prior.goal && (!rising || noise.goal < prior.goal);
      if(pace && !atExit && !continuing && noise.level<3) {
        if(regroup && !pace.rearming) Object.assign(pace,{beat:'Relief',reason:'Early losses',goalDelta:Math.min(-2,pace.goalDelta)});
        else if(match?.beat==='Build' && pace.goalDelta>=0)
          Object.assign(pace,{beat:'Build',reason:'High survivor count',goalDelta:Math.max(1,pace.goalDelta)});
        else if(unopposed && pace.goalDelta>=0)
          Object.assign(pace,{beat:'Build',reason:match.beat,goalDelta:2});
      }
      const build = !pace || pace.goalDelta>=0;
      const periodic = !continuing && hordeDue && build && !atExit && noise.level < 3 && r.active.length >= 2 && nearby < 15;
      const target = r.active.length === 1 && state.players.find(p => p.id === r.active[0]);
      const isolated = state.phase === 'Make the run' && target && !target.restrained &&
        state.players.every(p => p.id === r.active[0] || p.life !== 'active' ||
          (p.position && distance(p.position, target.position) > 48));
      let {level,event,goal} = noise;
      if(atExit) {
        event = 'EXIT HORDE';
        goal = Math.min(40,25+2*(r.active.length-1)+3*(r.squads.length-1)+2*level);
        if(finale) {
          const contested=finale.mode==='Contested';
          goal=contested ? Math.min(goal,r.squads.length>1 ? 30 : 32) :
            Math.min(40,goal+finale.step*(finale.mode==='Solo'?5:4));
          if(pace) pace.reason=finale.mode+' · '+['Approach','Pressure','Last push'][finale.step];
        }
      } else if(continuing) {
        ({level,event,goal} = prior);
      } else if(periodic) {
        event = 'HORDE';
        goal = Math.min(25,15+2*(r.active.length-1)+2*(r.squads.length-1));
      } else if(surge && level >= 3 && level < 5) {
        event = 'OVERRUN';
        goal = Math.min(60,40+3*(r.active.length-1));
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
      let ranked;
      if(finale && sites) {
        const safe=sites.filter(s=>s.region===key && s.hidden===true && s.safeDistance===true && s.reachable===true);
        ranked=exitSites(safe,new Map(state.players.map(p=>[p.id,p])),state.exit,finale);
      }
      function spawn(kind, count) {
        if(!count) return;
        if(limits[kind] && (used[kind]||0)>=limits[kind][phase]) { blocked.push(kind+' phase limit'); return; }
        const slots = kind === 'Walker' ? free : special;
        const reserve = kind === 'Walker' ? reserved : specialReserve;
        const budget = atExit ? slots : Math.max(0,slots-reserve);
        const allowed = Math.min(budget, count, spawnBudget);
        if(allowed < count) {
          if(spawnBudget < Math.min(budget,count)) blocked.push('Scan budget');
          else if(budget < slots) blocked.push('Exit reserve');
          else blocked.push(kind === 'Walker' ? 'Walker cap' : 'Predator cap');
        }
        if(!allowed) return;
        if(!sites) { blocked.push('Spawn checks unavailable'); return; }
        const selected = [];
        for(const site of ranked || sites) {
          if(site.region !== key || site.id == null || usedSites.has(site.id) ||
             site.hidden !== true || site.safeDistance !== true || site.reachable !== true) continue;
          usedSites.add(site.id);
          selected.push(site.id);
          if(selected.length === allowed) break;
        }
        if(selected.length < allowed) blocked.push('Insufficient safe sites');
        if(!selected.length) return;
        if(kind==='Walker' && world.live) {
          population+=selected.length;
          const quota=Math.round(population*[.05,.10,.15][phase]);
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
          if(atExit) specialReserve = 0;
        }
      }
      const predatorsHere = world.localPredators?.[key] || 0;
      const apex = atExit && !apexUsed && state.rolls.apex <= 20;
      const group = state.players.filter(p=>r.active.includes(p.id));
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
      // Reuse the nearest idle bodies first. A far-away one may time out
      // before it can reach anyone, so its global slot is still occupied.
      const need = Math.min(Math.max(0,goal-nearby), continuing ? prior.remaining : goal);
      const candidates = [];
      for(const id of idle) {
        const actor = actors.get(id);
        let nearest = actor ? Infinity : 0;
        if(actor) for(const cn of r.active) nearest = Math.min(nearest,distance(positions.get(cn),[actor.x,actor.y]));
        if(nearest <= 95) candidates.push({id,nearest});
      }
      const redirected = candidates.sort((a,b)=>a.nearest-b.nearest)
        .slice(0,Math.min(need,redirectBudget)).map(a=>a.id);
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
      result.goal = goal;
      if(commands.length) {
        result.response = {level,event,goal,remaining:need,until:continuing ? prior.until : now+18000};
        result.recoveryMs = atExit ? (finale?.mode==='Contested' ? 10000 : 8000-1000*(finale?.step||0)) : level >= 3 ? 6000 : level ? 9000 : 15000;
        result.startsHorde = !continuing && (periodic || (!atExit && level >= 3));
      }
      return result;
    });
  }

  // Favor a cache that two surviving groups can reach. During regroup,
  // give the nearest group a shorter trip instead. Never consult
  // the selected exit. The siren is in the building beside the first cache.
  function runPlan(hubs, state, seed) {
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
    const hub=scores.indexOf(Math.min(...scores));
    const recon=(hub+1+(seed>>>0)%3)%4;
    return hub+4*recon;
  }

  function observe(publish, newSeed = () => crypto.getRandomValues(new Uint32Array(1))[0]) {
    let events, frame, seed, extraction, nextHorde, world, recoveryUntil, responses, apexUsed, overrunUsed, orders, report;
    let fights, movement, reliefUntil, calls, anchors, returns;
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
        events = [];
        frame = null;
        seed = newSeed();
        publish(null);
      },
      runPlan(hubs) { return runPlan(hubs,report?.state,seed); },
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
      activity(time,x,y,down) {
        events.push({time,position:[x,y],down:!!down});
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
        events = events.filter(e => e.time > time-15000);
        for(const [key,f] of fights) if(f.time<=time-15000) fights.delete(key);
        calls=calls.filter(c=>time-c.time<=6000);
        frame = {time,phase,exit,players:[],events,seed,supplies:[],fights:[...fights.values()],extraction:extraction && {...extraction}};
        world = {live:true,nextHorde,walkers:0,predators:0,pendingWalkers:0,pendingPredators:0,local:{},localPredators:{},responses:{...responses},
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
        const living = frame.players.filter(p=>p.life==='active' || p.life==='downed');
        return living.length > 0 && living.every(p=>p.position && distance(p.position,[x,y]) > 130);
      },
      retired(id,kind) { world.retired.push({id,kind:kinds[kind]}); },
      actor(id, kind, x, y, hp, idle) {
        world.actors.push({id,kind:kinds[kind],x,y,hp,idle});
        if(!common(kinds[kind])) world.predators++;
        else world.walkers++;
      },
      site(id, x, y, owner) {
        world.sites.push({id,x,y,owner,hidden:true,safeDistance:true,reachable:true});
      },
      plan() {
        const state = snapshot(frame);
        const active = state.players.filter(p=>p.position && p.life==='active');
        // Charge each Walker to at most one nearby group. A distant pursuit
        // still consumes a global slot until the engine can safely retire it.
        for(const a of world.actors) {
          if(common(a.kind) && a.idle) { world.available.push(a.id); continue; }
          let closest = null, best = 96;
          for(const p of active) {
            const d = distance(p.position,[a.x,a.y]);
            if(d < best) { closest=p; best=d; }
          }
          const counts = common(a.kind) ? world.local : world.localPredators;
          if(closest) counts[closest.region] = (counts[closest.region] || 0)+1;
        }
        for(const site of world.sites)
          site.region = active.find(p=>p.id===site.owner)?.region;
        world.calls=calls.map(c=>state.exit && distance(c.position,state.exit)<=80?'Exit':region(c.position));
        const decisions = evaluate(state,world);
        orders = [];
        for(const d of decisions) {
          const hunt = d.commands.find(c => c.type === 'HUNT');
          for(const c of d.commands) {
            if(c.type === 'SPAWN') for(const id of c.sites) {
              const site = world.sites.find(s => s.id === id && s.region === d.region);
              orders.push({d,kind:kinds.indexOf(c.kind),id,owner:c.kind==='Stalker' && hunt ? hunt.initialTarget : site.owner});
            }
            if(c.walkers) for(const id of c.walkers)
              orders.push({d,kind:-1,id,owner:state.regions[d.region].active.reduce((best,cn) => {
                const actor = world.actors.find(a => a.id === id);
                const dist = n => distance(state.players.find(p => p.id === n).position,[actor.x,actor.y]);
                return dist(cn) < dist(best) ? cn : best;
              })});
          }
        }
        report = {dryRun:false,caps,state,world,decisions,accepted:[]};
        return orders.length;
      },
      rebuilding() { return report.state.match.beat==='Regroup'; },
      intercepting() {
        const m=report.state.match;
        return m.beat==='Finale' && (m.mode==='Solo' || m.mode==='Squad');
      },
      order(i) { return orders[i]; },
      accept(i,slot) {
        const {d,kind,id,owner} = orders[i];
        // The server may reject individual sites after planning. Carry only
        // the unfilled part of a committed wave and never extend its lifetime.
        if(world.calls.includes(d.region)) calls=calls.filter(c=>
          (report.state.exit && distance(c.position,report.state.exit)<=80?'Exit':region(c.position))!==d.region);
        d.acceptedWalkers = (d.acceptedWalkers || 0) + Number(kind <= 0 || kind===5);
        const wave = {...d.response,remaining:d.response.remaining-d.acceptedWalkers};
        responses[d.region] = wave;
        recoveryUntil[d.region] = frame.time + (wave.remaining ? 3000 : d.recoveryMs);
        if(kind === 4) apexUsed = true;
        if((kind <= 0 || kind===5) && d.event === 'OVERRUN') overrunUsed = true;
        if((kind <= 0 || kind===5) && d.startsHorde) {
          nextHorde = frame.time + 75000;
          reliefUntil[d.region] = frame.time + 32000;
        }
        report.accepted.push({region:d.region,event:d.event,kind:kinds[kind] || 'Redirect',id,owner,slot});
      },
      finish() { publish(report); }
    };
  }
  const api = {caps, capacity, snapshot, evaluate, observe, region, runPlan};
  if(typeof module === 'object' && module.exports) module.exports = api;
  else window.BlackwoodDirector = api;
})();
