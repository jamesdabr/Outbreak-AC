// One fresh instance of the real room per case. No sockets or renderer.
'use strict';
const fs = require('node:fs');
const path = require('node:path');
const assert = require('node:assert/strict');
const {observe,roundClock,capacity} = require('../../../apps/player/director.js');
const [folder,layout,seedText,playersText,walkersText,replay] = process.argv.slice(2);
const seed = Number(seedText), players = Number(playersText), walkers = Number(walkersText);
const {coverage,origins,exit=[512,456]} = JSON.parse(fs.readFileSync(path.join(folder,'layouts.json')));
assert(Object.hasOwn(coverage,layout) && Number.isInteger(seed) && seed>=0);
assert([4,8,12].includes(players) && Number.isInteger(walkers) && walkers>=0 && walkers<=origins.length);
const create = require(path.resolve(folder,'density-engine.cjs'));
let clock = 0;
Date.now = () => 1760000000000 + seed*1000000 + clock;

// Nested loads use prefixes of the same shuffled origins for a given seed.
let state = Math.imul(seed+1,2654435761)>>>0;
for(let i=origins.length-1;i>0;--i) {
  state = (Math.imul(state,1664525)+1013904223)>>>0;
  const j = Math.floor((i+1)*state/4294967296);
  [origins[i],origins[j]] = [origins[j],origins[i]];
}

// No common refills, redirects or other Predators. Leave the normal Apex
// policy, placement checks, movement, combat and extraction rules in play.
function apexDirector() {
  const d = observe(r=>{
    if(!r?.state.exit) return;
    assert.deepEqual(r.state.exit.slice(0,2),exit);
    for(const a of r.accepted) {
      assert.equal(a.kind,'Apex');
      assert.equal(result.apex_ms,null);
      result.apex_ms = r.state.timeMs-start;
    }
  },()=>Math.imul(seed+1,2654435761)>>>0);
  let apex;
  return {...d,crossingDue:()=>false,
    plan(sample) {
      const n=d.plan(sample);
      apex=-1;
      for(let i=0;i<n;i++) if(d.order(i).kind===4) { assert.equal(apex,-1); apex=i; }
      return Number(apex>=0);
    },
    order:()=>d.order(apex),accept:(i,slot)=>d.accept(apex,slot)
  };
}

const start = roundClock.end-120000, entered = new Set();
const result = {layout,blocked_pct:coverage[layout],players,walkers,seed,
  first_entry_ms:null,entrants:0,apex_ms:null,board_ms:null,seats:0,escaped:0,
  standing_samples:0,visible_sum:0,chasing_sum:0,swarmed_samples:0,peak_chasing:0,peak_gate_walkers:0,
  infected_hp:0,survivor_hp:0,infected_downs:0,walker_kills:0,stalls:0};
function event(time,kind,actor,target,value,detail) {
  if(time<start) return;
  if(kind==='presence' && value) {
    result.first_entry_ms ??= time-start;
    entered.add(actor);
  }
  if(kind==='board') result.board_ms=time-start;
  if(kind==='extract') result.escaped++;
  if(kind==='damage') result[actor<0?'infected_hp':'survivor_hp']+=value;
  if(kind==='down' && actor<0) result.infected_downs++;
  if(kind==='zombieKill' && (detail===0 || detail===5)) result.walker_kills++;
  if(kind==='stall') result.stalls++;
}
function pressure(id,visible,chasing) {
  assert(id>=4 && id<4+players && chasing<=visible);
  result.standing_samples++;
  result.visible_sum+=visible;
  result.chasing_sum+=chasing;
  if(chasing>=5) result.swarmed_samples++;
  result.peak_chasing=Math.max(result.peak_chasing,chasing);
}

const frames=[];
function record(w,ms) {
  const positions=life=>w.players.filter(p=>p.life===life).map(p=>[p.id,Math.round(p.x),Math.round(p.y)]);
  frames.push({ms,standing:positions(0),down:positions(1),escaped:w.winners,
    infected:w.infected.filter(a=>a[9]>0).map(a=>[a[0],Math.round(a[1]),Math.round(a[2]),a[5]])});
}

async function run() {
  const game = await create({print(){},requests:[-1,-1],onPact(){},director:apexDirector(),
    onSoloEvent:event,onPressure:pressure});
  game.FS.mkdirTree('/outbreak/packages/maps');
  game.FS.writeFile('/outbreak/packages/maps/blackwood_checkpoint.cgz',fs.readFileSync(path.join(folder,layout+'.cgz')));
  game.FS.writeFile('/outbreak/checkpoint.routes',fs.readFileSync(path.join(folder,layout+'.routes')));
  assert.equal(game._match_init(0),1);
  clock=game._match_tick();
  clock=game._density_start(players,seed%3,Number(exit[0]===704));
  assert.equal(clock,start,'failed to stage the CPU squads');
  for(let i=0;i<walkers;i++)
    assert.equal(game._density_walker(i,...origins[i]),1,'invalid Walker origin '+origins[i]);
  game._match_snapshot();
  const initial=game.world.players.filter(p=>p.life===0);
  assert.equal(initial.length,players);
  assert.equal(new Set(initial.map(p=>p.team)).size,players/4);
  assert.equal(game.world.infected.length,walkers);
  if(replay) record(game.world,0);
  for(let tick=1;tick<=120000/50;tick++) {
    clock=game._match_tick();
    if(clock!==roundClock.end) assert.equal(clock,start+tick*50);
    if(tick%5 && clock<roundClock.end) continue;
    game._match_snapshot();
    const w=game.world;
    if(replay && (tick%10===0 || w.result)) record(w,tick*50);
    if(tick===5) for(const p of initial) {
      const next=w.players[p.id];
      assert(Math.hypot(next.x-p.x,next.y-p.y)<10,'CPU left its staged pad before the first sample');
    }
    if(!w.result) game._density_sample();
    const crowd=w.infected.filter(a=>a[9]>0 && (a[5]===0 || a[5]===5));
    assert(crowd.length<=walkers);
    const near=crowd.filter(a=>(a[1]-exit[0])**2+(a[2]-exit[1])**2<=32**2).length;
    result.peak_gate_walkers=Math.max(result.peak_gate_walkers,near);
    if(w.result) {
      result.seats=w.seats;
      result.entrants=entered.size;
      assert.equal(w.seats,capacity(players,players/4));
      assert.equal(result.escaped,w.winners);
      assert(result.standing_samples>0 && result.escaped<=result.seats && result.entrants<=players);
      assert(!result.escaped || result.board_ms!==null);
      assert(result.board_ms===null || (result.first_entry_ms!==null && result.board_ms-result.first_entry_ms>=60000));
      if(replay) fs.writeFileSync(replay,JSON.stringify({result,frames}));
      console.log(JSON.stringify(result));
      return;
    }
  }
  throw Error('No result from the match engine');
}
run().catch(error=>{console.error(error);process.exitCode=1;});
