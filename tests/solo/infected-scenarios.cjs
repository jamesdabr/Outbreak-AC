// node tests/solo/infected-scenarios.cjs
const assert=require('node:assert/strict');
const {observe,caps}=require('../../apps/player/director.js');
const telemetry=require('../../apps/player/telemetry.js').create();
let frame;
const director=observe(result=>frame=result,()=>1);
function scan(now,phase,players,{actors=[],commit=false}={}) {
  director.begin(now,phase,phase===2?[144,144,0]:null);
  players.forEach(([x,y,team,protectedNow],id)=>
    director.player(id,team,0,100,-1,[x,y,0],90,20,3,protectedNow));
  actors.forEach(([slot,kind])=>director.actor(slot,kind,160,144,35,false,0,16,0,true,false));
  director.routes(0,15);
  for(let i=0;i<20;i++) director.site(100+i,100+i*5,164,0,42+i,i%3);
  const count=director.plan();
  if(commit) for(let i=0;i<count;i++) director.accept(i,i);
  director.finish();
  return frame;
}
const group=[[144,144,0],[150,144,0],[155,144,0],[157,144,0]];
const orders=()=>frame.decisions[0].commands;
const has=kind=>orders().some(c=>c.kind===kind);
director.reset();
scan(6000,0,group);
assert(!has('Brute'));
scan(50000,0,group);
assert(has('Screamer'));
assert.equal(frame.decisions[0].tactic,'Displace stationary survivors');
director.reset();
scan(310000,1,group);
assert(has('Brute'));
assert.equal(frame.decisions[0].tactic,'Break formation');
scan(315000,1,group,{actors:[[caps.walkers,3]]});
assert(!has('Brute'));
director.reset();
scan(50000,0,[[130,144,0]]);
scan(57000,0,[[160,144,0]]);
assert(has('Stalker'));
assert.equal(orders().find(c=>c.type==='HUNT').initialTarget,0);
scan(58000,0,[[165,144,0,true]]);
assert(!has('Stalker'));
director.reset();
director.scream(18000,144,144);
scan(18500,0,group,{commit:true});
assert.equal(frame.decisions[0].tactic,'Screamer call');
assert.equal(frame.decisions[0].event,'HORDE');
assert.equal(frame.accepted.filter(a=>a.kind==='Crawler').length,1);
scan(19000,0,group,{actors:[[0,5],[caps.walkers,2]]});
assert.equal(frame.world.walkers,1);
assert.equal(frame.world.predators,1);
assert.deepEqual(frame.world.calls,[]);
director.reset();
scan(605000,2,group,{commit:true});
assert.equal(frame.accepted.filter(a=>a.kind==='Crawler').length,1);
assert.equal(new Set(frame.accepted.map(a=>a.lane)).size,1);
assert(frame.accepted.length<=64);
telemetry.report(frame);
telemetry.event(605010,'crawl',0,-1,30,5);
telemetry.event(605020,'restrained',-1,0,2000,5);
telemetry.event(605520,'released',-1,0,500,5);
telemetry.event(605521,'zombieHit',1,-1,10,5);
telemetry.event(605522,'zombieKill',0,-1,25,5);
telemetry.event(605525,'acid',-caps.walkers-2,1,1,2);
telemetry.event(605530,'rally',-caps.walkers-2,1,4,2);
const scores=telemetry.scores().rows;
assert.equal(scores.find(r=>!r.id).points.Infected,5);
assert.equal(scores.find(r=>r.id===1).assists,0);
assert.match(telemetry.summary().text,/1 ankle grab \(0.5s completed\)/);
assert.match(telemetry.summary().text,/1 acid entry/);
assert.match(telemetry.summary().text,/1 call redirected 4/);
// Distant actors consume global slots without filling the local target.
// Even a large population must leave room for Walkers when Crawlers hit
// their engine limit. Crawler slots count against the shared cap.
for(const [phase,limit] of [20,40,56].entries()) for(const remaining of [0,1]) {
  director.reset();
  const crawlers=limit-remaining;
  director.begin(phase*240000+6000,phase,phase===2?[144,144,0]:null);
  director.player(0,0,0,100,-1,[144,144,0],90,20,3);
  director.routes(0,15);
  for(let i=0;i<caps.walkers-16;i++) director.actor(i,i<crawlers?5:0,880,880,54,true,-1,999,-1,false,false);
  for(let i=0;i<32;i++) director.site(i,180+i,144,0,36+i,0);
  const orders=director.plan();
  for(let i=0;i<orders;i++) director.accept(i,i);
  director.finish();
  assert.equal(frame.accepted.filter(a=>a.kind==='Crawler').length,remaining);
  assert.equal(frame.accepted.filter(a=>a.kind==='Walker').length,(phase===2?6:16)-remaining);
}
console.log('Infected tactics, protection, Crawler quotas, scoring and control reports passed.');
