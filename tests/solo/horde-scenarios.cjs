// node tests/solo/horde-scenarios.cjs
const assert=require('node:assert/strict');
const {observe,caps}=require('../../apps/player/director.js');
const {create}=require('../../apps/player/telemetry.js');
let frame;
const d=observe(r=>frame=r,()=>1);
function scan(time,{x=144,exits=15,actors=[],sites=80,commit=0,teams=1}={}) {
  d.begin(time,0,null);
  for(let id=0;id<teams;id++) {
    d.player(id,id,0,100,-1,[x,144,0]);
    d.routes(id,exits);
  }
  for(const [id,route,lane,pressing,idle,wave] of actors)
    d.actor(id,0,x+10,144,54,idle,0,route,lane,pressing,wave);
  for(let i=0;i<sites*4;i++) {
    const lane=i%4, a=lane*Math.PI/2;
    d.site(i,x+Math.cos(a)*42,144+Math.sin(a)*42,0,42+Math.floor(i/4),lane);
  }
  const orders=d.plan();
  for(let i=0;i<Math.min(orders,commit);i++) d.accept(i,i);
  d.finish();
  return frame.decisions[0];
}
function firing(seconds,teams=1) {
  d.reset();
  // A slow but continuous exchange can escalate without hitting the volume triggers.
  for(let t=0;t<=seconds;t++) d.activity(10000+t*1000,144,144,false,t%teams);
  return scan(10000+seconds*1000,{teams});
}
for(const [seconds,event,lo,hi,teams] of [
  [5,'INVESTIGATE',8,12,1],[10,'HORDE',18,25,1],[20,'LARGE HORDE',30,45,1],
  [20,'LARGE HORDE',45,65,2],[30,'OVERRUN',70,100,2]]) {
  const wave=firing(seconds,teams);
  assert.equal(wave.event,event);
  assert(wave.goal>=4*lo && wave.goal<=4*hi);
}
assert.equal(scan(43000,{teams:2,commit:16}).event,'OVERRUN');
assert.equal(scan(46000,{teams:2}).event,'HORDE');
assert.equal(scan(49000,{teams:2}).event,'PATROL');
firing(20);
scan(30000,{commit:5});
assert.equal(scan(33000,{x:280}).event,'PATROL');
d.reset();
for(const t of [0,2000,4000,9000,11000]) d.activity(10000+t,144,144,false,0);
assert.equal(scan(21000).event,'PATROL');

// Two passes, including an engine rejection. Count only accepted lanes.
firing(10);
let result=scan(20000,{exits:4,commit:52});
assert.equal(result.approach.escape,2);
assert.equal(result.approach.primary,0);
assert.equal(result.approach.counts.reduce((a,b)=>a+b),52);
assert(d.order(0).wave);
d.activity(22500,144,144,false,0);
result=scan(23000,{commit:64});
assert.deepEqual(result.approach.counts,[48,20,0,12]);
assert.equal(frame.accepted.length,28);
assert.equal(frame.accepted.some(a=>a.lane===2),false);
firing(10);
assert.equal(scan(20000,{exits:0}).reason,'No verified escape route');

// All actors are ten units away in Euclidean space. Only one is attacking,
// one is inbound and only one of the two nearby idle bodies is reachable.
const actors=[[0,12,0,true,false,true],[1,60,0,false,false,true],
  [2,96,1,false,false,false],[3,42,0,false,true,false],[4,43,1,false,true,false]];
result=scan(20000,{actors,exits:4,commit:80});
assert.equal(result.pressing,1);
assert.equal(result.inbound,1);
assert.deepEqual(frame.world.available,[3]);
assert.deepEqual(frame.accepted.filter(a=>a.kind==='Redirect').map(a=>a.id),[3]);
assert.equal(frame.accepted.length,65);
firing(10);
const full=Array.from({length:caps.walkers},(_,i)=>[i,36,i%4,false,true,false]);
scan(20000,{actors:full,exits:4,commit:80});
assert.equal(frame.accepted.length,64);
assert(frame.accepted.every(a=>a.kind==='Redirect' && a.lane!==2));

// A clean withdrawal after an exchange, with two infected pressing one player.
const t=create();
const sample=(timeMs,x,near,accepted=[])=>t.report({
  state:{timeMs,phase:'Gather',regions:{NW:{shots15s:10}},players:[0,1].map(id=>({
    id,team:id,life:'active',position:[id?x:180,144],region:'NW',health:100}))},
  world:{walkers:2,predators:0,actors:near?[0,1].map(id=>({id,owner:1,x:x+10,y:144,pressing:true})):[]},
  decisions:[{region:'NW',response:{until:30000}}],accepted,caps
});
sample(0,144,false,[0,1].map(slot=>({region:'NW',event:'HORDE',kind:'Walker',slot})));
t.event(500,'damage',0,1,5,1);
sample(1000,144,true);
t.cpu(1020,1,'escape horde',7,3,10,27,4);
t.event(1200,'roundFired',1,-1,1,1);
sample(2000,155,true);
sample(3000,166,true);
for(let i=4;i<=7;i++) sample(i*1000,184,false);
sample(8000,184,false,[0,1].map(slot=>({region:'NW',event:'PATROL',kind:'Walker',slot})));
sample(9000,184,true);
t.event(9200,'roundFired',1,-1,1,1);
const log=t.summary().text;
for(const phrase of ['first approach 1.0s','peak within 15 2','displaced 1/1','CPU retreats 1','furthest retreat 40',
  'possible PvP breaks 1','pursuit 2.0s','rounds fired 1','escaped unhurt 1']) assert(log.includes(phrase),phrase);
// A hit before the first position sample rules out a clean escape.
// A queued return in the same slot must never look like a huge retreat.
const injured=create();
const track=(timeMs,x,life,pressing)=>injured.report({
  state:{timeMs,phase:'Gather',regions:{NW:{shots15s:31}},
    players:[{id:1,team:1,life,position:[x,144],health:80,region:'NW'}]},
  world:{walkers:1,predators:0,actors:[{id:0,owner:1,x:x+10,y:144,pressing}]},
  decisions:[{region:'NW',response:{until:30000}}],
  accepted:timeMs?[]:[{region:'NW',event:'HORDE',kind:'Walker',slot:0}],caps
});
track(0,144,'active',false);
injured.event(500,'damage',-1,1,14,-1);
track(1000,144,'active',true);
track(2000,184,'active',true);
track(6000,184,'active',false);
track(7000,184,'waiting',false);
track(8000,800,'active',true);
const hurt=injured.summary().text;
assert(hurt.includes('escaped unhurt 0') && hurt.includes('CPU retreats 0') &&
       hurt.includes('first approach 0.5s') && hurt.includes('furthest retreat 40'));
console.log('PASS duration, quiet, relocation, real-route inputs, lane shares, redirects, ceiling and displacement telemetry');
