// A standard opening and matched Highway Gate finals. Run via run.py pacing.
'use strict';
const fs = require('node:fs');
const path = require('node:path');
const assert = require('node:assert/strict');
const {observe,roundClock,capacity} = require('../../../apps/player/director.js');
const [folder,seeds,only] = process.argv.slice(2);
const create = require(path.resolve(folder,'gameplay.cjs'));
const terrain = fs.readFileSync(path.join(folder,'checkpoint.cgz'));
const routes = fs.readFileSync(path.join(folder,'checkpoint.routes'));
const cases = {
  opening:{teams:4,live:true},
  unopposed:{teams:1}, contest:{teams:2}, crowded:{teams:4},
  light:{teams:2,n:12}, medium:{teams:2,n:36}, heavy:{teams:2,n:72},
  single:{teams:1,n:36}, split:{teams:4,size:2,n:36}, full:{teams:4,n:36},
  apex:{teams:2,n:36,apex:true}, waves:{teams:2,n:36,live:true},
};
const kinds=['Walker','Stalker','Screamer','Brute','Apex','Crawler'];
async function run(name,seed) {
  const {teams,size=4,n=0,apex=false,live=false}=cases[name];
  const opening=name==='opening', start=opening?0:roundClock.end-120000;
  const rolls=Math.imul(seed+1,2654435761)>>>0;
  let clock=0, rng=rolls;
  Date.now=()=>1760000000000+seed*1000000+clock;
  const result={case:name,seed,teams,players:size*teams,walkers:n,firstEntry:null,board:null,
    entrants:0,spawned:{},downs:{},deaths:{},peakLoss5s:0,wipes:[],shots:0,stalls:0,revives:0,
    squads:[],survival:[],losses:[]};
  const entered=new Set(), inside=new Set(), downers=[], actions=[], styles=[], teamOf=[];
  const director=observe(row=>{
    if(!row) return;
    for(const a of row.accepted) result.spawned[a.kind]=(result.spawned[a.kind]||0)+1;
  },()=>rolls);
  // In fixed-crowd cases suppress extra orders. In the Apex contrast retain
  // only that natural order with the normal placement and acceptance checks.
  let index;
  const fixed={...director,crossingDue:()=>false,
    plan(sample){
      const count=director.plan(sample);
      index=-1;
      if(apex) for(let i=0;i<count;i++) if(director.order(i).kind===4) index=i;
      return +(index>=0);
    },
    order:()=>director.order(index),accept:(_,slot)=>director.accept(index,slot)};
  function source(a,b,d) {
    if(d===-11) return 'wipe';
    if(d===-10) return 'bleed';
    if(a<0) return kinds[-d-1]??'other';
    return teamOf[a]===teamOf[b]?'friendly':'rival';
  }
  function event(t,kind,a,b,v,d) {
    if(kind==='strategy') styles[a]=v;
    if(t<start || !teamOf.length) return;
    const ms=t-start, squad=result.squads[teamOf[b]];
    if(kind==='cpuArmed') result.squads[teamOf[a]].armed[a]??=ms;
    if(kind==='damage' && a<0) squad.firstInfectedHit??=ms;
    if(kind==='presence') {
      if(v) { entered.add(a); inside.add(a); result.firstEntry??=ms; }
      else inside.delete(a);
    }
    if(kind==='board') result.board=ms;
    if(kind==='extract') squad.escaped++;
    if(kind==='wipe') result.wipes.push([ms,v]);
    if(kind==='cpuShot') result.shots++;
    if(kind==='stall') result.stalls++;
    if(kind==='revive') result.revives++;
    if(kind==='down' || kind==='death') {
      const cause=source(a,b,d);
      if(kind==='down') {
        result.downs[cause]=(result.downs[cause]||0)+1;
        downers[b]={at:ms,cause,inside:inside.has(b),decision:actions[b]};
        squad.downs++;
      } else {
        result.deaths[cause]=(result.deaths[cause]||0)+1;
        result.losses.push({ms,id:b,cause,down:downers[b]});
        let count=0;
        for(const loss of result.losses) if(ms-loss.ms<=5000) count++;
        result.peakLoss5s=Math.max(result.peakLoss5s,count);
      }
    }
  }
  const game=await create({print(){},requests:[],onPact(){},origins:[],director:live?director:fixed,
    onSoloEvent:event,onCpuDecision(t,id,action,seen,chasing,closest,ammo) {
      if(t>=start) actions[id]={ms:t-start,action,seen,chasing,closest,ammo};
    }});
  game.FS.mkdirTree('/outbreak/packages/maps');
  game.FS.writeFile('/outbreak/packages/maps/blackwood_checkpoint.cgz',terrain);
  game.FS.writeFile('/outbreak/checkpoint.routes',routes);
  assert.equal(game._match_init(0,2),1);
  game._pacing_bots();
  clock=game._match_tick();
  if(!opening) {
    clock=game._pacing_final(teams,size,seed%4);
    assert.equal(clock,start,'invalid approach pad');
    const origins=game.origins;
    for(let i=origins.length-1;i>0;--i) {
      rng=(Math.imul(1664525,rng)+1013904223)>>>0;
      const j=Math.floor((i+1)*rng/4294967296);
      [origins[i],origins[j]]=[origins[j],origins[i]];
    }
    for(let i=0;i<n;i++) assert.equal(game._pacing_walker(i,origins[i]),1,'blocked crowd origin '+origins[i]);
  }
  game._match_snapshot(0);
  const initial=game.world.players.filter(p=>p.life===0);
  assert.equal(initial.length,teams*size);
  assert.equal(game.world.infected.length,n);
  for(const p of initial) {
    teamOf[p.id]=p.team;
    result.squads[p.team]??={team:p.team,style:styles[p.team],pad:[Math.round(p.x),Math.round(p.y)],
      armed:{},firstInfectedHit:null,downs:0,escaped:0};
  }
  assert.equal(result.squads.length,teams);
  const end=opening?90000:roundClock.end;
  while(clock<end) {
    const prev=clock;
    clock=game._match_tick();
    if(clock!==roundClock.end) assert.equal(clock,prev+50);
    if(clock!==end && (clock-start)%10000) continue;
    game._match_snapshot(1);
    const w=game.world, elapsed=(game.extractionTime??clock)-start;
    result.survival.push([elapsed,...[0,1,4,3].map(life=>w.players.filter(p=>p.life===life).length)]);
    if(!w.result && clock<end) continue;
    if(!opening) {
      assert(w.result);
      assert.equal(w.seats,capacity(teams*size,teams));
      assert.equal(w.winners,result.squads.reduce((sum,q)=>sum+q.escaped,0));
      assert(w.winners<=w.seats);
      if(result.board!==null) assert(result.firstEntry!==null && result.board-result.firstEntry>=60000);
      assert(!w.winners || result.board!==null);
      Object.assign(result,{seats:w.seats,winners:w.winners,remaining:w.defense});
    }
    result.elapsed=elapsed;
    result.entrants=entered.size;
    console.log(JSON.stringify(result));
    return;
  }
  throw Error('missing final observation');
}
(async()=>{
  assert(!only || Object.hasOwn(cases,only),'unknown case '+only);
  for(const seed of seeds.split(',').map(Number))
    for(const name of only?[only]:Object.keys(cases)) await run(name,seed);
})().catch(e=>{console.error(e);process.exitCode=1;});
