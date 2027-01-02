// Simulate the closing defense with live threats and no additional orders.
// Use both arms of the special-infected contrast on every roster and seed.
'use strict';
const fs=require('node:fs'), path=require('node:path'), assert=require('node:assert/strict');
const {observe,roundClock,capacity}=require('../../../apps/player/director.js');
const [folder,key,only]=process.argv.slice(2);
const create=require(path.resolve(folder,'gameplay.cjs'));
const seed=+key, rolls=Math.imul(seed+1,2654435761)>>>0;
const files=['checkpoint.cgz','checkpoint.routes'].map(f=>fs.readFileSync(path.join(folder,f)));
const scenes={
  logged:{teams:3,n:20}, staggered:{teams:3,n:40,occupied:true,late:true},
  'two-squads':{teams:2,n:20}, 'late-pressure':{teams:2,n:40,occupied:true,late:true},
  'last-push':{teams:2,size:2,n:20,occupied:true},
};
const variants=['standard','predator','apex','both','both10','both15'];
const species=['Walker','Stalker','Screamer','Brute','Apex','Crawler'];
const add=(o,k,n=1)=>{o[k]=(o[k]??0)+n;};

async function run(name,variant) {
  const {teams,size=4,n,occupied=false,late=false}=scenes[name];
  const start=roundClock.end-120000, pct=variant==='both10'?10:variant==='both15'?15:0;
  const pred=1+seed%3;
  const r={case:name,variant,seed,players:teams*size,teams,walkers:n,percent:pct,predator:species[pred],
    apexAt:null,apexOffers:0,boardAlive:0,sites:[],roster:[],hp:{},downs:{},deaths:{},attempts:{},killed:{},calls:{},redirects:{},
    firstHit:null,firstEntry:null,entry:{},losses:[],wipes:[],shots:0,revives:0,assigned:0,
    pvpShots:0,pvpHits:0,holds:0,acid:0,contested:0,occupied:0,peakLoss:0,board:null,
    boardStanding:0,extracted:[],teamsOut:{},samples:0,far:0,timeline:[],ms:0,ticks:0,over50:0};
  let clock=0,random=rolls,ready=false,last=start;
  Date.now=()=>1760000000000+seed*1000000+clock;
  const team=[],inside=new Set(),lost=[];
  const director=observe(()=>{},()=>rolls);
  function time(t) {
    if(r.board!==null) return;
    const dt=t-last;
    assert(dt>=0);
    if(inside.size) r.occupied+=dt;
    if(new Set([...inside].map(i=>team[i])).size>1) r.contested+=dt;
    last=t;
  }
  function event(t,k,a,b,v,d) {
    if(!ready) return;
    const dt=t-start;
    if(k==='presence' || k==='board') time(t);
    if(k==='presence') {
      if(v) { inside.add(a); r.firstEntry??=dt; r.entry[a]??=dt; }
      else inside.delete(a);
    }
    if(k==='board') { r.board=dt; r.boardStanding=inside.size; r.boardAlive=r.players-r.losses.length; }
    if(k==='extract') { r.extracted.push([dt,a,team[a]]); add(r.teamsOut,team[a]); }
    if(k==='formation' && a!==b && d>=0) { ++r.samples; if(d>42) ++r.far; }
    if(k==='cpuAim') ++r.pvpShots;
    if(k==='roundFired') ++r.shots;
    if(k==='wipe') r.wipes.push([dt,v]);
    if(k==='rescue' && !v) ++r.assigned;
    if(k==='revive') ++r.revives;
    if(k==='restrained') ++r.holds;
    if(k==='acid') ++r.acid;
    if(k==='attempt' && a<0) add(r.attempts,species[d]);
    if(k==='rally') { add(r.calls,species[d]); add(r.redirects,species[d],v); }
    if(k==='zombieKill') add(r.killed,species[d]);
    if(k!=='damage' && k!=='down' && k!=='death') return;
    const cause=d===-11?'wipe':d===-10?'bleed':a<0?species[-d-1]:a===b?'self':
      team[a]===team[b]?'friendly':'rival';
    assert(cause);
    if(k==='damage') {
      add(r.hp,cause,v);
      if(a<0) r.firstHit??=dt;
      if(cause==='rival') ++r.pvpHits;
    }
    if(k==='down') add(r.downs,cause);
    if(k==='death') {
      add(r.deaths,cause);
      r.losses.push([dt,b,cause]); lost.push(dt);
      while(lost[0]<dt-5000) lost.shift();
      r.peakLoss=Math.max(r.peakLoss,lost.length);
    }
  }
  const allowApex=variant==='apex'||variant.startsWith('both');
  let index;
  const game=await create({print(){},requests:[],onPact(){},onSoloEvent:event,origins:[],roster:r.roster,sites:r.sites,
    director:{...director,crossingDue:()=>false,
      plan(sample) {
        // Only a genuine Apex order may add another body. In particular
        // retain the Director's defender, hidden route and headroom tests.
        const orders=director.plan(allowApex && r.apexAt===null ? sample : null);
        if(allowApex) for(let i=0;i<orders;++i) if(director.order(i).kind===4) {
          ++r.apexOffers;
          index=i;
          return 1;
        }
        return 0;
      },
      order:()=>director.order(index),
      accept(_,slot) {
        assert.equal(r.apexAt,null);
        director.accept(index,slot);
        r.apexAt=clock+50-start;
      }
    }});
  game.FS.mkdirTree('/outbreak/packages/maps');
  game.FS.writeFile('/outbreak/packages/maps/blackwood_checkpoint.cgz',files[0]);
  game.FS.writeFile('/outbreak/checkpoint.routes',files[1]);
  assert.equal(game._match_init(0,2),1);
  game._pacing_bots();
  clock=game._match_tick();
  clock=game._finale_start(teams,size,seed%4,+occupied,+late,rolls);
  assert.equal(clock,start,name+' positions');
  assert.equal(r.roster.length,r.players);
  for(const [i,s] of r.roster) team[i]=s;
  function shuffle(list) {
    for(let i=list.length-1;i>0;--i) {
      random=(Math.imul(1664525,random)+1013904223)>>>0;
      const j=Math.floor((i+1)*random/4294967296);
      [list[i],list[j]]=[list[j],list[i]];
    }
    return list;
  }
  for(const [i,node] of shuffle(game.origins).slice(0,n).entries())
    assert.equal(game._pacing_walker(i,node),1,'Walker placement');
  const slots=shuffle(Array.from({length:n},(_,i)=>i));
  for(const i of slots.slice(0,n*pct/100)) assert.equal(game._trial_run(i,6000),1);
  if(variant==='predator'||variant.startsWith('both')) assert(game._finale_special(pred)>=0,name+' predator');
  game._match_snapshot(0);
  assert.equal(game.world.infected.length,n+r.sites.length);
  ready=true;
  while(clock<roundClock.end) {
    const before=clock,now=performance.now();
    clock=game._match_tick();
    const ms=performance.now()-now;
    r.ms+=ms; ++r.ticks; if(ms>50) ++r.over50;
    if(clock!==roundClock.end) assert.equal(clock,before+50);
    if((clock-start)%5000 && clock!==roundClock.end) continue;
    game._match_snapshot(1);
    const w=game.world,elapsed=(game.extractionTime??clock)-start;
    const standing=w.players.filter(p=>p.life===0);
    const positions=standing.map(p=>[p.id,Math.round(p.x),Math.round(p.y)]);
    r.timeline.push([elapsed,standing.length,w.players.filter(p=>p.life===1).length,inside.size,
      w.defense,positions]);
    if(!w.result) continue;
    time(start+elapsed);
    assert.equal(w.seats,capacity(r.players,teams));
    assert.equal(r.extracted.length,w.winners);
    assert(!w.winners || r.board!==null);
    assert.equal(standing.length+w.players.filter(p=>p.life===1).length+w.winners+r.losses.length,r.players);
    Object.assign(r,{elapsed,seats:w.seats,winners:w.winners,remaining:w.defense});
    return r;
  }
  throw Error('unresolved finale');
}
(async()=>{
  assert(!only || Object.hasOwn(scenes,only));
  for(const name of only?[only]:Object.keys(scenes)) {
    let roster;
    for(let i=0;i<variants.length;i++) {
      const r=await run(name,variants[(seed+i)%variants.length]);
      roster??=r.roster;
      assert.deepEqual(r.roster,roster);
      console.log(JSON.stringify(r));
    }
  }
})().catch(e=>{console.error(e);process.exitCode=1;});
