// Blackwood solo policy. The embedded server validates and commits each order.
(function () {
  'use strict';
  const caps = Object.freeze({walkers: 96, predators: 3, apexPerRound: 1});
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

  function snapshot({time, phase, exit, players, events, seed, extraction}) {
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
    return {timeMs: time, phase: phases[phase], exit: revealed, players: roster, regions, extraction, seed, rolls: rolls(seed)};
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
    // Keep the cost of a single server update bounded even during an overrun.
    // Large waves continue across subsequent scans until filled or expired.
    let spawnBudget = 16, redirectBudget = 16;
    const reserveExit = world.live && now >= 570000;
    let reserved = reserveExit ? Math.max(0,25-(world.local.Exit || 0)) : 0;
    let specialReserve = reserveExit && !world.localPredators?.Exit ? 1 : 0;
    let hordeDue = world.live && now >= world.nextHorde;
    let surge = !overrunUsed && state.rolls.overrun <= 10 && state.phase !== 'Gather';
    const active = Object.entries(state.regions).filter(([,r]) => r.active.length)
      .sort(([,a],[,b]) => b.nearExit-a.nearExit || b.shots15s-a.shots15s || b.squads.length-a.squads.length || b.active.length-a.active.length);
    if(!active.length) return [hold('No active players with fresh positions')];
    return active.map(([key,r]) => {
      const commands = [];
      const decision = (event, reason) => ({region:key, event, reason, commands});
      const atExit = key === 'Exit';
      const nearby = world.local[key] || 0;
      const prior = world.responses?.[key];
      const noise = pressure(r);
      const rising = prior && noise.level > prior.level;
      if(recoveryUntil[key] > now && !rising) return decision('HOLD','Regional recovery');
      const continuing = !atExit && prior && prior.event !== 'HUNT' && prior.until > now && prior.remaining > 0 &&
        nearby < prior.goal && (!rising || noise.goal < prior.goal);
      const periodic = !continuing && hordeDue && !atExit && noise.level < 3 && r.active.length >= 2 && nearby < 15;
      const target = r.active.length === 1 && state.players.find(p => p.id === r.active[0]);
      const isolated = state.phase === 'Make the run' && target &&
        state.players.every(p => p.id === r.active[0] || p.life !== 'active' ||
          (p.position && distance(p.position, target.position) > 48));
      let {level,event,goal} = noise;
      if(atExit) {
        event = 'EXIT HORDE';
        goal = Math.min(40,25+2*(r.active.length-1)+3*(r.squads.length-1)+2*level);
      } else if(continuing) {
        ({level,event,goal} = prior);
      } else if(periodic) {
        event = 'HORDE';
        goal = Math.min(25,15+2*(r.active.length-1)+2*(r.squads.length-1));
      } else if(surge && level >= 3 && level < 5) {
        event = 'OVERRUN';
        goal = Math.min(60,40+3*(r.active.length-1));
      } else if(!level && isolated) {
        event = 'HUNT';
      } else if(!level && (!world.live || now < 6000)) return decision('HOLD','Quiet region');
      const blocked = [];
      function spawn(kind, count) {
        if(!count) return;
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
        for(const site of sites) {
          if(site.region !== key || site.id == null || usedSites.has(site.id) ||
             site.hidden !== true || site.safeDistance !== true || site.reachable !== true) continue;
          usedSites.add(site.id);
          selected.push(site.id);
          if(selected.length === allowed) break;
        }
        if(selected.length < allowed) blocked.push('Insufficient safe sites');
        if(!selected.length) return;
        commands.push({type:'SPAWN', kind, sites:selected});
        spawnBudget -= selected.length;
        if(kind === 'Walker') free -= selected.length;
        else {
          special -= selected.length;
          if(atExit) specialReserve = 0;
        }
      }
      const predatorsHere = world.localPredators?.[key] || 0;
      const apex = atExit && !apexUsed && state.rolls.apex <= 20;
      if(apex) spawn('Apex',1);
      else if(atExit && predatorsHere < Math.min(3,r.squads.length)) spawn('Brute',1);
      else if(!atExit && !predatorsHere && (level >= 4 || event === 'OVERRUN')) spawn('Screamer',1);
      else if(event === 'HUNT') {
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
      const added = redirected.length + commands.reduce((n,c) => n+(c.kind === 'Walker' ? c.sites.length : 0),0);
      if(event === 'OVERRUN' && added) surge = false;
      if(atExit) reserved = Math.max(0,reserved-added);
      if(added && (periodic || level >= 3)) hordeDue = false;
      const reason = blocked.join(', ') || (!commands.length ? 'Local group sufficient' : atExit ? 'Exit approach' :
        continuing ? 'Wave in progress' : periodic ? 'Periodic horde' : level ? 'Gunfire' :
        event === 'HUNT' ? 'Isolated survivor' : 'Occupied district');
      const result = decision(commands.length ? event : 'HOLD',reason);
      result.goal = goal;
      if(commands.length) {
        result.response = {level,event,goal,remaining:need,until:continuing ? prior.until : now+18000};
        result.recoveryMs = atExit ? 8000 : level >= 3 ? 6000 : level ? 9000 : 15000;
        result.startsHorde = !continuing && (periodic || (!atExit && level >= 3));
      }
      return result;
    });
  }

  function observe(publish, newSeed = () => crypto.getRandomValues(new Uint32Array(1))[0]) {
    let events, frame, seed, extraction, nextHorde, world, recoveryUntil, responses, apexUsed, overrunUsed, orders, report;
    const kinds = ['Walker','Stalker','Screamer','Brute','Apex'];
    return {
      reset() {
        recoveryUntil = {};
        responses = {};
        extraction = null;
        nextHorde = 45000;
        apexUsed = overrunUsed = false;
        events = [];
        frame = null;
        seed = newSeed();
        publish(null);
      },
      open(alive,teams) {
        extraction ??= {alive,teams,seats:capacity(alive,teams),boarding:0};
        return extraction.seats;
      },
      defend(boarding, remainingMs, paused) {
        if(extraction) Object.assign(extraction,{boarding,remainingMs,paused:!!paused});
      },
      activity(time,x,y,down) {
        events.push({time,position:[x,y],down:!!down});
      },
      begin(time,phase,exit) {
        events = events.filter(e => e.time > time-15000);
        frame = {time,phase,exit,players:[],events,seed,extraction:extraction && {...extraction}};
        world = {live:true,nextHorde,walkers:0,predators:0,pendingWalkers:0,pendingPredators:0,local:{},localPredators:{},responses:{...responses},
          available:[],sites:[],recoveryUntil:{...recoveryUntil},apexUsed,overrunUsed,actors:[],retired:[]};
      },
      player(id,team,life,health,helper,position) {
        frame.players.push({id,team,life:lives[life],health,helper:helper < 0 ? null : helper,position});
      },
      distant(x,y) {
        const living = frame.players.filter(p=>p.life==='active' || p.life==='downed');
        return living.length > 0 && living.every(p=>p.position && distance(p.position,[x,y]) > 130);
      },
      retired(id,kind) { world.retired.push({id,kind:kinds[kind]}); },
      actor(id, kind, x, y, hp, idle) {
        world.actors.push({id,kind:kinds[kind],x,y,hp,idle});
        if(kind) world.predators++;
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
          if(a.kind === 'Walker' && a.idle) { world.available.push(a.id); continue; }
          let closest = null, best = 96;
          for(const p of active) {
            const d = distance(p.position,[a.x,a.y]);
            if(d < best) { closest=p; best=d; }
          }
          const counts = a.kind === 'Walker' ? world.local : world.localPredators;
          if(closest) counts[closest.region] = (counts[closest.region] || 0)+1;
        }
        for(const site of world.sites)
          site.region = active.find(p=>p.id===site.owner)?.region;
        const decisions = evaluate(state,world);
        orders = [];
        for(const d of decisions) {
          const hunt = d.commands.find(c => c.type === 'HUNT');
          for(const c of d.commands) {
            if(c.type === 'SPAWN') for(const id of c.sites) {
              const site = world.sites.find(s => s.id === id && s.region === d.region);
              orders.push({d,kind:kinds.indexOf(c.kind),id,owner:hunt?.initialTarget ?? site.owner});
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
      order(i) { return orders[i]; },
      accept(i,slot) {
        const {d,kind,id,owner} = orders[i];
        // The server may reject individual sites after planning. Carry only
        // the unfilled part of a committed wave and never extend its lifetime.
        d.acceptedWalkers = (d.acceptedWalkers || 0) + Number(kind <= 0);
        const wave = {...d.response,remaining:d.response.remaining-d.acceptedWalkers};
        responses[d.region] = wave;
        recoveryUntil[d.region] = frame.time + (wave.remaining ? 3000 : d.recoveryMs);
        if(kind === 4) apexUsed = true;
        if(kind <= 0 && d.event === 'OVERRUN') overrunUsed = true;
        if(kind <= 0 && d.startsHorde) nextHorde = frame.time + 75000;
        report.accepted.push({region:d.region,event:d.event,kind:kinds[kind] || 'Redirect',id,owner,slot});
      },
      finish() { publish(report); }
    };
  }
  const api = {caps, capacity, snapshot, evaluate, observe, region};
  if(typeof module === 'object' && module.exports) module.exports = api;
  else window.BlackwoodDirector = api;
})();
