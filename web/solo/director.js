// Blackwood solo policy. The embedded server validates and commits each order.
(function () {
  'use strict';
  const caps = Object.freeze({walkers: 32, predators: 1, apexPerRound: 1});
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
    const revealed = phase === 0 ? null : exit;
    // Group the exit approach across district boundaries, including a lone defender.
    const siege = phase === 2 && extraction && revealed;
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
      if(p.region==='Exit' || (revealed && !siege && distance(p.position, revealed) <= 48)) area.nearExit++;
    }
    for(const e of events) {
      if(e.time > time-15000 && e.time <= time)
        regions[e.position ? areaOf(e.position) : e.region][e.down ? 'downs15s' : 'shots15s']++;
    }
    return {timeMs: time, phase: phases[phase], exit: revealed, players: roster, regions, extraction, seed, rolls: rolls(seed)};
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
    const idle = [...available], usedSites = new Set();
    // Leave room for the first exit wave as the run ends. Orders for the
    // approach consume that reserve first, without evicting visible actors.
    let reserved = world.live && state.timeMs >= 570000 ? Math.max(0,12-(world.local.Exit || 0)) : 0;
    let hordeDue = world.live && state.timeMs >= world.nextHorde;
    let surge = !overrunUsed && state.rolls.overrun <= 10 && state.phase !== 'Gather';
    const active = Object.entries(state.regions).filter(([,r]) => r.active.length)
      .sort(([,a],[,b]) => b.nearExit-a.nearExit || b.shots15s-a.shots15s || b.squads.length-a.squads.length || b.active.length-a.active.length);
    if(!active.length) return [hold('No active players with fresh positions')];
    return active.map(([key,r]) => {
      const commands = [];
      const decision = (event, reason) => ({region:key, event, reason, commands});
      const siege = key === 'Exit';
      if(!siege && (r.reviving || r.downed || r.downs15s)) return decision('HOLD','Down or revive protection');
      if(recoveryUntil[key] > state.timeMs) return decision('HOLD','Regional recovery');
      const atExit = siege || (!state.extraction && state.phase === 'Attempt to exit' && r.nearExit >= 2);
      const loud = r.shots15s >= 6;
      const horde = hordeDue && !atExit && r.active.length >= 2 && (world.local[key] || 0) < 10;
      const apex = atExit && state.rolls.apex <= 20;
      const target = r.active.length === 1 && state.players.find(p => p.id === r.active[0]);
      const isolated = state.phase === 'Make the run' && target &&
        state.players.every(p => p.id === r.active[0] || p.life !== 'active' ||
          (p.position && distance(p.position, target.position) > 48));
      const quiet = !horde && !atExit && !loud && !isolated;
      if(quiet && (!world.live || state.timeMs < 6000)) return decision('HOLD','Quiet region');
      const blocked = [];
      function spawn(kind, count) {
        if(!count) return;
        const budget = kind === 'Walker' ? Math.max(0,free-(siege ? 0 : reserved)) : special;
        const allowed = Math.min(budget, count);
        if(allowed < count) blocked.push(kind !== 'Walker' ? 'Predator cap' :
          budget < free ? 'Exit reserve' : 'Walker cap');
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
        if(kind === 'Walker') free -= selected.length;
        else special -= selected.length;
      }
      if(apex && apexUsed) blocked.push('Apex already used');
      else if(apex) spawn('Apex',1);
      if(quiet) {
        spawn('Walker', Math.max(0, 4-(world.local[key] || 0)));
        return commands.length ? {...decision('PATROL','Occupied district'), recoveryMs:15000}
                               : decision('HOLD',blocked.join(', ') || 'Patrol sufficient');
      }
      if(world.live && !apex && state.phase !== 'Gather' && (loud || atExit))
        spawn(atExit ? 'Brute' : 'Screamer', 1);
      if(!horde && !atExit && !loud) {
        spawn('Stalker',1);
        if(commands.length) {
          commands.push({type:'HUNT', initialTarget:target.id, lastKnownPosition:[...target.position],
                         expiresMs:state.timeMs+30000});
        }
        return commands.length ? {...decision('HUNT','Isolated survivor'), recoveryMs:45000}
                               : decision('HOLD',blocked.join(', '));
      }
      const overrun = !siege && surge && loud;
      const standard = siege ? Math.min(18, 8 + 2*r.active.length + 2*(r.squads.length-1)) : atExit || horde ? 12 : state.phase === 'Gather' ? 8 : 10;
      const goal = overrun ? Math.max(16,standard) : standard;
      const need = Math.max(0, goal-(world.local[key] ?? 0));
      // A distant idle Walker cannot cross the map before its search expires.
      const redirected = [];
      for(let i = 0; i < idle.length && redirected.length < need;) {
        const actor = world.actors?.find(a => a.id === idle[i]);
        if(actor && !r.active.some(id => distance(state.players.find(p=>p.id===id).position,[actor.x,actor.y]) <= 95)) {
          i++;
          continue;
        }
        redirected.push(idle.splice(i,1)[0]);
      }
      if(redirected.length) commands.push({type:atExit ? 'CONVERGE' : 'INVESTIGATE', walkers:redirected});
      spawn('Walker', need-redirected.length);
      // Do not consume the rare surge if the cap only permits a standard response.
      const added = redirected.length + commands.reduce((n,c) => n+(c.kind === 'Walker' ? c.sites.length : 0),0);
      const escalated = overrun && added > Math.max(0, standard-(world.local[key] ?? 0));
      if(escalated) surge = false;
      if(siege) reserved = Math.max(0,reserved-added);
      if(horde && added) hordeDue = false;
      const event = !commands.length ? 'HOLD' : siege ? 'EXIT HORDE' : escalated ? 'OVERRUN' : horde && added ? 'HORDE' : atExit ? 'CONVERGE' : 'INVESTIGATE';
      const result = decision(event, blocked.join(', ') || (atExit ? 'Exit approach' : horde ? 'Periodic horde' : need ? 'Gunfire' : 'Local group sufficient'));
      if(commands.length) result.recoveryMs = siege ? 8000 : event === 'OVERRUN' ? 90000 : event === 'HORDE' ? 45000 : 30000;
      return result;
    });
  }

  function observe(publish) {
    let events, frame, seed, extraction, nextHorde, world, recoveryUntil, apexUsed, overrunUsed, orders, report;
    const kinds = ['Walker','Stalker','Screamer','Brute','Apex'];
    return {
      reset() {
        recoveryUntil = {};
        extraction = null;
        nextHorde = 45000;
        apexUsed = overrunUsed = false;
        events = [];
        frame = null;
        seed = crypto.getRandomValues(new Uint32Array(1))[0];
        publish(null);
      },
      open(alive,teams) {
        extraction ??= {alive,teams,seats:capacity(alive,teams),boarding:0};
        return extraction.seats;
      },
      defend(time) { extraction.boarding ||= time; },
      activity(time,x,y,down) {
        events.push({time,position:[x,y],down:!!down});
      },
      begin(time,phase,exit) {
        events = events.filter(e => e.time > time-15000);
        frame = {time,phase,exit,players:[],events,seed,extraction:extraction && {...extraction}};
        world = {live:true,nextHorde,walkers:0,predators:0,pendingWalkers:0,pendingPredators:0,local:{},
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
          if(a.kind !== 'Walker') continue;
          if(a.idle) { world.available.push(a.id); continue; }
          let closest = null, best = 96;
          for(const p of active) {
            const d = distance(p.position,[a.x,a.y]);
            if(d < best) { closest=p; best=d; }
          }
          if(closest) world.local[closest.region] = (world.local[closest.region] || 0)+1;
        }
        for(const site of world.sites)
          site.region = active.find(p=>p.id===site.owner)?.region;
        const decisions = evaluate(state,world);
        orders = [];
        for(const d of decisions) {
          const hunt = d.commands.find(c => c.type === 'HUNT');
          for(const c of d.commands) {
            if(c.type === 'SPAWN') for(const id of c.sites) {
              const site = world.sites.find(s => s.id === id);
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
      accept(i) {
        const {d,kind,id,owner} = orders[i];
        recoveryUntil[d.region] = frame.time + d.recoveryMs;
        if(kind === 4) apexUsed = true;
        if(d.event === 'OVERRUN') overrunUsed = true;
        if((d.event === 'HORDE' || d.event === 'OVERRUN') && kind <= 0) nextHorde = frame.time + 75000;
        report.accepted.push({region:d.region,event:d.event,kind:kinds[kind] || 'Redirect',id,owner});
      },
      finish() { publish(report); }
    };
  }
  const api = {caps, capacity, snapshot, evaluate, observe, region};
  if(typeof module === 'object' && module.exports) module.exports = api;
  else window.BlackwoodDirector = api;
})();
