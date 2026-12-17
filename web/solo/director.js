// Read-only Blackwood observer and dry-run policy. No engine command sink.
(function () {
  'use strict';
  const caps = Object.freeze({walkers: 12, predators: 1, apexPerRound: 1});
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

  function snapshot({time, phase, exit, players, events, seed}) {
    const regions = Object.fromEntries(sectors.map(key => [key, {
      active: [], squads: [], downed: 0, reviving: 0, shots15s: 0, downs15s: 0, nearExit: 0
    }]));
    const revealed = phase === 0 ? null : exit;
    const roster = players.map(p => ({...p, region: p.position ? region(p.position) : null}));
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
      if(revealed && distance(p.position, revealed) <= 48) area.nearExit++;
    }
    for(const e of events) {
      if(e.time > time-15000 && e.time <= time)
        regions[e.region][e.down ? 'downs15s' : 'shots15s']++;
    }
    return {timeMs: time, phase: phases[phase], exit: revealed, players: roster, regions, seed, rolls: rolls(seed)};
  }

  // The caller supplies confirmed population, reservations and spawn checks.
  // Only a simulator may apply the proposed deltas to its own next snapshot.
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
    let surge = !overrunUsed && state.rolls.overrun <= 10 && state.phase !== 'Gather';
    const active = Object.entries(state.regions).filter(([,r]) => r.active.length)
      .sort(([,a],[,b]) => b.nearExit-a.nearExit || b.shots15s-a.shots15s);
    if(!active.length) return [hold('No active players with fresh positions')];
    return active.map(([key,r]) => {
      const commands = [];
      const decision = (event, reason) => ({region:key, event, reason, commands});
      if(r.reviving || r.downed || r.downs15s) return decision('HOLD','Down or revive protection');
      if(recoveryUntil[key] > state.timeMs) return decision('HOLD','Regional recovery');
      const atExit = state.phase === 'Attempt to exit' && r.nearExit >= 2;
      const loud = r.shots15s >= 12;
      const apex = atExit && state.rolls.apex <= 20;
      const target = r.active.length === 1 && state.players.find(p => p.id === r.active[0]);
      const isolated = state.phase === 'Make the run' && target &&
        state.players.every(p => p.id === r.active[0] || p.life !== 'active' ||
          (p.position && distance(p.position, target.position) > 48));
      if(!atExit && !loud && !isolated) return decision('HOLD','Quiet region');
      const blocked = [];
      function spawn(kind, count) {
        if(!count) return;
        const budget = kind === 'Walker' ? free : special;
        const allowed = Math.min(budget, count);
        if(allowed < count) blocked.push(kind === 'Walker' ? 'Walker cap' : 'Predator cap');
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
      if(!atExit && !loud) {
        spawn('Stalker',1);
        if(commands.length) {
          commands.push({type:'HUNT', initialTarget:target.id, lastKnownPosition:[...target.position],
                         expiresMs:state.timeMs+30000});
        }
        return commands.length ? {...decision('HUNT','Isolated survivor'), recoveryMs:45000}
                               : decision('HOLD',blocked.join(', '));
      }
      const overrun = surge && loud;
      const standard = state.phase === 'Gather' ? 4 : 6;
      const goal = overrun ? 10 : standard;
      const need = Math.max(0, goal-(world.local[key] ?? 0));
      const redirected = idle.splice(0, need);
      if(redirected.length) commands.push({type:atExit ? 'CONVERGE' : 'INVESTIGATE', walkers:redirected});
      spawn('Walker', need-redirected.length);
      // Do not consume the rare surge if the cap only permits a standard response.
      const added = redirected.length + commands.reduce((n,c) => n+(c.kind === 'Walker' ? c.sites.length : 0),0);
      const escalated = overrun && added > Math.max(0, standard-(world.local[key] ?? 0));
      if(escalated) surge = false;
      const event = !commands.length ? 'HOLD' : escalated ? 'OVERRUN' : atExit ? 'CONVERGE' : 'INVESTIGATE';
      const result = decision(event, blocked.join(', ') || (atExit ? 'Exit approach' : need ? 'Gunfire' : 'Local group sufficient'));
      if(commands.length) result.recoveryMs = event === 'OVERRUN' ? 90000 : 45000;
      return result;
    });
  }

  function observe(publish) {
    let events, frame, seed;
    return {
      reset() {
        events = [];
        frame = null;
        seed = crypto.getRandomValues(new Uint32Array(1))[0];
        publish(null);
      },
      activity(time,x,y,down) {
        events.push({time,region:region([x,y]),down:!!down});
      },
      begin(time,phase,exit) {
        events = events.filter(e => e.time > time-15000);
        frame = {time,phase,exit,players:[],events,seed};
      },
      player(id,team,life,health,helper,position) {
        frame.players.push({id,team,life:lives[life],health,helper:helper < 0 ? null : helper,position});
      },
      finish() {
        const state = snapshot(frame);
        // Normal solo has no infected actors, reservations or event executor.
        // No spawn point can pass validation until engine queries are wired.
        const world = {walkers:0,predators:0,pendingWalkers:0,pendingPredators:0,local:{},
          available:[],sites:null,recoveryUntil:{},apexUsed:false,overrunUsed:false};
        publish({dryRun:true,caps,state,world,decisions:evaluate(state,world)});
      }
    };
  }
  const api = {caps, snapshot, evaluate, observe, region};
  if(typeof module === 'object' && module.exports) module.exports = api;
  else window.BlackwoodDirector = api;
})();
