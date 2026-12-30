// node tests/solo/finale-scenarios.cjs
const assert=require('node:assert/strict');
const {observe,caps}=require('../../apps/player/director.js');
const telemetry=require('../../apps/player/telemetry.js').create();
let frame;
const d=observe(r=>frame=r,()=>1);
const exit=[512,456,0];
const roster=n=>Array.from({length:16},(_,id)=>({team:id%4,life:id<n?0:2}));
function scan(time,players,{shots=0,remaining=60000,armed=true,commit=false,actors=[],x=512,blocked=false}={}) {
  const phase=Math.floor(time/240000);
  if(phase===2) {
    d.open(players.filter(p=>p.life===0).length,4);
    d.defend(time+remaining,remaining,false);
  }
  for(let i=0;i<shots;i++) d.activity(time,x,456,false);
  d.begin(time,phase,phase===2?exit:null);
  players.forEach(({team,life},id)=>d.player(id,team,life,life===4?0:100,-1,life<2?[x,456,0]:null,
    armed && life<2 ? 90 : 0,50,life===4?2:3));
  actors.forEach(([id,kind])=>d.actor(id,kind,x,450,50,false,0,6,3,true,false));
  d.routes(0,15);
  // Intentionally group the offers by direction.
  if(!blocked) for(let i=0;i<20;i++) {
    const angle=Math.floor(i/5)*Math.PI/2;
    d.site(i,512+Math.cos(angle)*(45+i%5),456+Math.sin(angle)*(45+i%5),0,45+i%5,Math.floor(i/5));
  }
  const n=d.plan();
  if(commit) for(let i=0;i<n;i++) d.accept(i,i);
  d.finish();
  return frame.decisions[0];
}
d.reset();
const full=roster(16);
full[1].life=1;
full[2].life=4;
scan(120000,full);
assert.equal(frame.state.match.left,16);
assert(!d.rebuilding());
const depleted=roster(8);
const quiet=scan(140000,depleted);
assert(d.rebuilding());
assert.equal(quiet.pace.reason,'Early losses');
assert(quiet.goal>0 && quiet.goal<40);
assert.equal(scan(141000,depleted,{shots:40}).event,'HORDE');
d.reset();
const survivors=roster(16);
survivors[0].life=4;
scan(25000,survivors);
survivors[0].life=0;
assert.equal(scan(26000,survivors,{armed:false}).pace.reason,'Rearming after return');
assert.notEqual(scan(27000,survivors).pace.reason,'Rearming after return');
assert.notEqual(scan(28000,survivors,{armed:false}).pace.reason,'Rearming after return');
assert.equal(scan(410000,survivors,{actors:Array.from({length:60},(_,i)=>[i,0])}).pace.reason,'High survivor count');
d.reset();
scan(400000,roster(1));
assert.equal(frame.state.match.beat,'Last survivor');
assert.equal(frame.state.exit,null);
const rivals=roster(8);
let decision=scan(480000,rivals,{commit:true});
assert.equal(frame.state.match.mode,'Contested');
assert(!d.intercepting());
assert.equal(decision.goal,292);
const seats=frame.state.extraction.seats;
assert.equal(seats,4);
assert.equal(frame.accepted.length,15);
assert.equal(new Set(frame.accepted.map(a=>Math.floor(a.id/5))).size,3);
telemetry.report(frame);
const squad=roster(3);
squad.forEach(p=>p.team=0);
squad[2].life=1;
decision=scan(500000,squad,{remaining:40000,actors:[[caps.walkers,3]]});
assert.equal(frame.state.match.mode,'Squad');
assert(d.intercepting());
assert.equal(decision.goal,228);
assert(decision.commands.some(c=>c.kind==='Screamer'));
telemetry.report(frame);
const rogue=roster(2);
rogue[1].team=5;
scan(507000,rogue);
assert.equal(frame.state.match.mode,'Contested');
const last=roster(1);
scan(510000,last,{x:482});
decision=scan(519000,last,{remaining:19000,commit:true});
assert.equal(frame.state.match.mode,'Solo');
assert.equal(frame.state.match.step,2);
assert.equal(frame.state.extraction.seats,seats);
assert.equal(decision.goal,240);
assert(decision.commands.some(c=>c.kind==='Stalker'));
assert(frame.accepted[0].id<5); // east, in the runner's direction
telemetry.report(frame);
assert.equal(scan(538000,last,{remaining:0,commit:true}).reason,'Boarding open');
assert.equal(frame.accepted.length,0);
assert(!d.intercepting());
telemetry.event(538100,'trust',0,4,1,0);
telemetry.event(538200,'trust',0,8,2,0);
const text=telemetry.summary().text;
for(const phrase of ['Contested · Approach','Squad · Pressure','Solo · Last push','wary of You','avoiding You'])
  assert(text.includes(phrase),phrase);
d.reset();
scan(480000,last,{blocked:true,commit:true});
assert.equal(frame.accepted.length,0);
scan(485000,last,{actors:[[caps.walkers,3],[caps.walkers+1,2],[caps.walkers+2,1]],commit:true});
assert(frame.accepted.every(a=>['Walker','Crawler'].includes(a.kind)));
console.log('PASS squad losses, rearming, three extraction scenarios, locked seats, caps and logs');
