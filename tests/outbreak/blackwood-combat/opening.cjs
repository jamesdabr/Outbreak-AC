// Fixed 2v2 supplies a controlled PvP comparison. In the live opening,
// subsequent Director orders can diverge due to ordinary game feedback.
'use strict';
const fs=require('node:fs'), path=require('node:path'), assert=require('node:assert/strict');
const {observe}=require('../../../apps/player/director.js');
const [folder,key,only]=process.argv.slice(2);
const create=require(path.resolve(folder,'gameplay.cjs'));
const seed=+key, rolls=Math.imul(seed+1,2654435761)>>>0;
const files=['checkpoint.cgz','checkpoint.routes'].map(f=>fs.readFileSync(path.join(folder,f)));
async function trial(name,percent) {
  const fixed=name==='crossfire';
  const r={case:name,seed,percent,assigned:0,walkers:0,wave:0,firstHit:null,episodes:0,hp:0,pvp:0,
    events:0,shots:0,downs:0,deaths:0,wipes:0,acquired:[],far:0,samples:0,ticks:0,ms:0,over50:0};
  let clock=0,start=0,game,random=rolls;
  Date.now=()=>1760000000000+seed*1000000+clock;
  const draw=()=>((random=(Math.imul(1664525,random)+1013904223)>>>0)/4294967296);
  function run(slot) {
    assert.equal(game._trial_run(slot,6000),1);
    ++r.assigned;
  }
  const director=observe(()=>{},()=>rolls);
  const last=[],teams=[];
  function event(t,k,a,b,v,d) {
    if(k==='cpuArmed' && !fixed) r.acquired[a]??=t;
    if(!teams.length) return;
    if(k==='roundFired') ++r.shots;
    if(k==='damage' && a<0) {
      r.hp+=v;
      r.firstHit??=t-start;
      if(t-(last[b]??-Infinity)>=15000) ++r.episodes;
      last[b]=t;
      ++r.events;
    }
    if(k==='damage' && a>=0 && teams[a]!==teams[b]) r.pvp+=v;
    if(k==='down') ++r.downs;
    if(k==='death') ++r.deaths;
    if(k==='wipe') ++r.wipes;
    if(k==='formation' && a!==b && d>=0) { ++r.samples; if(d>42) ++r.far; }
  }
  game=await create({print(){},requests:[],onPact(){},onSoloEvent:event,director:{...director,
    plan(sample){const n=director.plan(sample);return fixed?0:n;},
    accept(i,slot) {
      const order=director.order(i);
      director.accept(i,slot);
      if(order.kind!==0) return;
      ++r.walkers;
      if(order.wave) ++r.wave;
      // The same independent draw for each accepted Walker ordinal. Existing
      // wave gait outranks this trial, so the assigned fraction is an upper bound.
      if(draw()*100<percent) run(slot);
    }
  }});
  game.FS.mkdirTree('/outbreak/packages/maps');
  game.FS.writeFile('/outbreak/packages/maps/blackwood_checkpoint.cgz',files[0]);
  game.FS.writeFile('/outbreak/checkpoint.routes',files[1]);
  assert.equal(game._match_init(0,2),1);
  game._opening_bots();
  clock=game._match_tick();
  if(fixed) {
    start=clock=game._pvp_setup(2,2,1,rolls);
    assert(start>0);
    for(const [id,x,y] of [[1,498,574],[5,498,580],[2,526,574],[6,526,580]])
      assert.equal(game._pvp_actor(id,x,y,x<510?90:270,0,6,0),1,'actor '+id);
    const slots=[];
    for(let i=0;i<20;++i) {
      const x=494+(i%10)*4, y=i<10?551:602;
      assert.equal(game._downed_walker(i,x,y),1,'crowd '+i);
      slots.push([draw(),i]);
    }
    r.walkers=20;
    for(const [,i] of slots.sort((a,b)=>a[0]-b[0]).slice(0,percent/5)) run(i);
  }
  game._match_snapshot(1);
  for(const p of game.world.players) if(!p.life) teams[p.id]=p.team;
  assert.equal(teams.filter(Number.isInteger).length,fixed?4:16);
  const end=fixed?start+20000:60000;
  while(clock<end) {
    const now=performance.now();
    clock=game._match_tick();
    const dt=performance.now()-now;
    r.ms+=dt; ++r.ticks;
    if(dt>50) ++r.over50;
  }
  game._match_snapshot(1);
  r.standing=game.world.players.filter(p=>p.life===0).length;
  r.armed=game.world.players.filter(p=>p.life===0 && p.gun!==0).length;
  console.log(JSON.stringify(r));
}
(async()=>{
  const names=['crossfire','opening'];
  assert(!only || names.includes(only));
  for(const name of only?[only]:names)
    for(const j of [0,1,2]) await trial(name,[0,10,15][(j+seed)%3]);
})().catch(e=>{console.error(e);process.exitCode=1;});
