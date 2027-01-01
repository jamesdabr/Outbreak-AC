// Run with node tests/solo/roaming-scenarios.cjs
const assert=require('node:assert/strict');
const {observe,evaluate,caps}=require('../../apps/player/director.js');
const {create}=require('../../apps/player/telemetry.js');
const exit=[704,504,0];
let report,d;
function reset(seed=1,rogues=false) {
  d=observe(r=>report=r,()=>seed,rogues);
  d.reset();
}
function scan(time,{commit=true,second=false,local=false,exits=15,actors=[],count=32,requests,loadout=[0,0,1]}={}) {
  d.begin(time,Math.min(3,Math.floor(time/240000)),exit);
  d.player(0,0,0,100,-1,[240,504,0],...loadout);
  d.routes(0,exits);
  if(second) {
    d.player(1,1,0,100,-1,[510,536,0],60,0,1);
    d.routes(1,15);
  }
  d.supply(252,508,0);
  for(const a of actors) d.actor(a.id,0,a.x,504,54,false,-1,999,-1,false,false);
  let supplied=0;
  function supply(mask,wanted) {
    requests?.push([mask,wanted]);
    if(wanted<0) {
      for(let i=0;i<count;i++) {
        if(mask&1) d.stage(100+i,102+6*(i%5),480+6*Math.floor(i/5),0,144,2);
        if(second && (mask&2)) d.stage(200+i,648-6*(i%5),520+6*Math.floor(i/5),1,144,0);
      }
    } else if(local && (mask&1)) {
      // A patrol can request a longer prefix after placing a special.
      const limit=wanted ? Math.min(wanted,100) : 100;
      while(supplied<limit) d.site(500+supplied++,196,504,0,48,2);
    }
  }
  if(!requests) { supply(3,-1); supply(3,0); }
  const size=d.plan(requests && supply);
  assert(size<=64);
  if(commit) for(let i=0;i<size;i++) d.accept(i,i);
  d.finish();
  return report.decisions.find(a=>a.march);
}

// Compare committed decisions, including route, escape lane and warning
// recipients. The other district's distant ring should never be requested
// once the first crossing succeeds.
function crossingWithCombat(loud,requests) {
  reset();
  scan(1000,{second:true});
  if(loud) for(let i=0;i<40;i++) d.activity(299000+i,240,504,false,0);
  const crossing=scan(300000,{second:true,local:true,requests,loadout:[60,0,2]});
  assert(crossing && report.accepted.some(a=>a.event!=='ROAMING HORDE'));
  return {decisions:report.decisions,accepted:report.accepted,alerts:report.alerts};
}
for(const loud of [false,true]) {
  const requests=[];
  assert.deepEqual(crossingWithCombat(loud,requests),crossingWithCombat(loud));
  assert.deepEqual(requests.filter(([,n])=>n<0),[[1,-1]]);
  const local=requests.filter(([mask,n])=>(mask&1) && n>=0).map(([,n])=>n);
  if(loud) assert.deepEqual(local,[0]);
  else assert(local[0]===1 && local[1]>local[0]);
}

reset();
assert.equal(scan(59000),undefined);
assert.equal(scan(90000,{exits:0}),undefined);
assert.equal(scan(93000,{count:7}),undefined);
const rejected=scan(96000,{commit:false});
assert(rejected);
assert.deepEqual(report.alerts,[]);
const lone=scan(99000);
assert.equal(lone.acceptedWalkers,20);
assert.equal(lone.reason,'Scavenging route');
assert.deepEqual(lone.march.via,[252,508]);
assert(lone.march.end[0]>252);
assert.equal(report.state.exit,null);
assert.deepEqual(report.alerts,[0]);
assert(report.accepted.every(a=>a.lane!==lone.march.escape));
assert.equal(scan(100000,{actors:[{id:0,x:220}]}),undefined);
assert.deepEqual(report.alerts,[]);
// The same pack warning reaches a second district just once.
scan(101000,{second:true,actors:[{id:0,x:450}]});
assert.deepEqual(report.alerts,[1]);
scan(136000,{second:true,actors:[{id:0,x:451}]});
assert.deepEqual(report.alerts,[]);
const next=scan(190000,{second:true});
assert.equal(next.region,'Central');
assert.deepEqual(next.march.end,[240,504]);
assert.equal(report.world.nextHorde,45000);
assert.deepEqual(report.world.recoveryUntil,{});
assert.deepEqual(report.world.responses,{});

// Loud local combat and the crossing share the scan budget but use
// different sites, cooldowns and telemetry entries in the same district.
reset();
for(let i=0;i<40;i++) d.activity(99000+i,240,504,false,0);
const simultaneous=scan(100000,{local:true});
assert(simultaneous && report.accepted.some(a=>a.event==='HORDE'));
assert.equal(report.accepted.length,64);
assert.equal(new Set(report.accepted.map(a=>a.id)).size,64);
assert.deepEqual(report.alerts,[0]);
const review=create();
review.report(report);
assert.match(review.summary().text,/ROAMING HORDE/);
assert.equal(scan(103000,{local:true}),undefined);
assert.deepEqual(report.alerts,[]);
assert.equal(report.world.responses.W.event,'HORDE');

reset();
const run=scan(360000,{second:true});
assert.equal(run.acceptedWalkers,24);
assert.equal(report.state.exit,null);
assert.notEqual(run.reason,'Exit interception');
const state=report.state,world=report.world;
assert.deepEqual(evaluate(state,world).find(d=>d.march).march,run.march);
for(const [timeMs,walkers] of [[360000,caps.walkers],[450000,caps.walkers-24]])
  assert(!evaluate({...state,timeMs},{...world,walkers}).some(d=>d.march));
const hidden={...world,roam:{...world.roam,sites:world.roam.sites.map(s=>({...s,hidden:false}))}};
assert(!evaluate(state,hidden).some(d=>d.march));
const finale=new Set();
for(const seed of [0,1,2,3]) {
  reset(seed);
  const route=scan(605000);
  assert.equal(route.acceptedWalkers,28);
  finale.add(route.reason);
  if(route.reason==='Exit interception') {
    assert(route.march.via[0]>240 && route.march.via[0]<exit[0]);
    assert.equal(route.march.via[1],504);
  }
}
assert(finale.has('Exit interception') && finale.size>1);
reset();
d.open(4,1);
d.defend(700000,0,false);
assert.equal(scan(710000),undefined);
assert.equal(scan(720000),undefined);
reset(1,true);
assert.equal(scan(360000,{second:true,local:true}),undefined);
assert.deepEqual(report.alerts,[]);
console.log('PASS quiet crossings, local music, district rotation, noise, budgets, extraction and mode isolation');
