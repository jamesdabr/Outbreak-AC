// node web/solo/director-scenarios.cjs [--json]
const assert = require('node:assert/strict');
const {caps, snapshot, evaluate, region} = require('./director.js');
const exit = [512,456,0];
const starts = [[144,144],[880,144],[144,880],[880,880]];
const roster = () => Array.from({length:16}, (_,id) => {
  const team = id%4, [x,y] = starts[team];
  return {id,team,position:[x+Math.floor(id/4)*4,y,0],health:100,life:'active',helper:null};
});
function generate({time=540000,seed=1,shots=24,crowd=false,alone=false,revive=false,second=false}={}) {
  const players = roster();
  if(crowd) for(const p of players.slice(0,4)) p.position = [512+2*p.id,480,0];
  if(alone) players[7].position = [480,480,0];
  if(revive) Object.assign(players[0],{life:'downed',helper:4,health:1});
  const events = [];
  for(const key of second ? ['NW','SE'] : [crowd ? 'Central' : 'NW'])
    for(let i=0;i<shots;i++) events.push({time:time-i*300,region:key,down:false});
  return snapshot({time,phase:Math.min(3,Math.floor(time/300000)),seed,exit,players,events});
}
function population(patch={}) {
  const sites = ['NW','SE','Central'].flatMap(key=>Array.from({length:12},(_,i)=>({
    id:key+i,region:key,hidden:true,safeDistance:true,reachable:true
  })));
  return {walkers:8,predators:0,pendingWalkers:0,pendingPredators:0,local:{NW:2},
    available:[1,2,3,4],sites,apexUsed:false,overrunUsed:false,recoveryUntil:{},...patch};
}
function run(state,world) {
  const before = JSON.stringify([state,world]);
  const decisions = evaluate(state,world);
  assert.deepEqual(decisions,evaluate(state,world));
  assert.equal(JSON.stringify([state,world]),before);
  const commands = decisions.flatMap(d=>d.commands);
  const redirected = commands.flatMap(c=>c.walkers||[]);
  const sites = commands.flatMap(c=>c.sites||[]);
  const spawned = kind => commands.filter(c=>c.kind===kind).flatMap(c=>c.sites).length;
  const walkers = spawned('Walker'), specials = spawned('Apex')+spawned('Stalker')+spawned('Screamer')+spawned('Brute');
  assert.equal(new Set(sites).size,sites.length);
  assert.equal(new Set(redirected).size,redirected.length);
  assert.ok(redirected.every(id=>world.available.includes(id)));
  assert.ok(walkers<=Math.max(0,caps.walkers-world.walkers-world.pendingWalkers));
  assert.ok(specials<=Math.max(0,caps.predators-world.predators-world.pendingPredators));
  assert.ok(spawned('Apex')+Number(world.apexUsed)<=caps.apexPerRound);
  assert.ok(decisions.filter(d=>d.event==='OVERRUN').length<=Number(!world.overrunUsed));
  return {decisions,redirected:redirected.length,walkers,specials};
}
const rows=[];
function check(name,options,patch,expected) {
  const state=generate(options), world=population(patch), result=run(state,world);
  const {decisions,redirected,walkers,specials}=result;
  const primary=decisions.find(d=>d.commands.length)||decisions[0];
  assert.deepEqual([primary.event,redirected,walkers,specials],expected,name);
  rows.push({name,state,world,...result});
  return primary;
}
const hold=['HOLD',0,0,0];
check('Quiet Gather',{time:120000,shots:0},{},hold);
check('Gunfire in Gather',{time:120000,seed:1973},{},['INVESTIGATE',4,2,0]);
check('Standard firefight',{},{},['INVESTIGATE',4,4,0]);
check('Overrun',{seed:1973},{},['OVERRUN',4,10,0]);
check('Surge spent',{seed:1973},{overrunUsed:true},['INVESTIGATE',4,4,0]);
check('Revive under fire',{revive:true},{},['INVESTIGATE',4,4,0]);
check('Cooldown',{},{recoveryUntil:{NW:550000}},hold);
check('Full but mobile',{seed:1973},{walkers:caps.walkers},['INVESTIGATE',4,0,0]);
check('All slots reserved',{},{walkers:caps.walkers-2,pendingWalkers:2,available:[]},hold);
check('One free slot',{},{walkers:caps.walkers-1,available:[]},['INVESTIGATE',0,1,0]);
check('Unsafe sites',{},{available:[],sites:population().sites.map((s,i)=>({
  ...s,[['hidden','safeDistance','reachable'][i%3]]:false
}))},hold);
check('No engine checks',{},{available:[],sites:null},hold);
const hunt=check('Isolated survivor',{alone:true,shots:0},{},['HUNT',0,0,1]);
assert.equal(hunt.commands[1].initialTarget,7);
assert.deepEqual(hunt.commands[1].lastKnownPosition,[480,480,0]);
check('Two hotspots',{second:true},{},['INVESTIGATE',4,14,0]);
const late={crowd:true,time:660000,seed:8,shots:0};
check('Exit approach',late,{},['CONVERGE',4,8,1]);
check('Apex previously killed',late,{apexUsed:true},['CONVERGE',4,8,0]);
check('Predator already active',late,{predators:1},['CONVERGE',4,8,0]);
check('Predator pending',late,{pendingPredators:1},['CONVERGE',4,8,0]);
check('Both rolls eligible',{...late,seed:1972,shots:24},{},['OVERRUN',4,11,1]);
check('Results',{time:900000},{},hold);

assert.equal(generate({time:299999}).exit,null);
assert.deepEqual(generate({time:300000}).exit,exit);
assert.equal(generate({time:599999}).phase,'Make the run');
assert.equal(generate({time:600000}).phase,'Attempt to exit');
const players=roster();
for(const p of players) p.life = p.id%2 ? 'extracted' : 'eliminated';
const ended=snapshot({time:700000,phase:2,players,events:[],seed:8,exit});
assert.equal(evaluate(ended,population())[0].commands.length,0);
const a=roster();
a[7].position=[341,480,0];a[8].position=[342,480,0];
assert.notEqual(region(a[7].position),region(a[8].position));
const adjacent=snapshot({time:320000,phase:1,players:a,events:[],seed:1,exit});
assert.ok(evaluate(adjacent,population()).every(d=>d.event==='HOLD'));
const recent=snapshot({time:500000,phase:1,players:roster(),events:[
  {time:485000,region:'NW',down:false},{time:485001,region:'NW',down:true}],seed:1,exit});
assert.equal(recent.regions.NW.shots15s,0);
assert.equal(recent.regions.NW.downs15s,1);
assert.equal(evaluate(recent,population())[0].reason,'Quiet region');

// Replay an accepted event followed by a second decision in the same region.
const during=generate({time:540000,seed:1973});
const first=run(during,population()).decisions[0];
const next=population({walkers:12,available:[],local:{NW:10},overrunUsed:true,
  recoveryUntil:{NW:during.timeMs+first.recoveryMs}});
assert.equal(run(generate({time:550000,seed:1973}),next).decisions[0].reason,'Regional recovery');
assert.equal(run(generate({time:630000,seed:1973}),next).decisions[0].reason,'Local group sufficient');
assert.equal(run(during,population({walkers:caps.walkers+1})).decisions[0].event,'HOLD');
assert.deepEqual(evaluate(during,population({pendingPredators:undefined})),
  [{event:'HOLD',reason:'Missing population or event history',commands:[]}]);
assert.equal(run(during,population({available:[1,1]})).decisions[0].event,'HOLD');

// Live rules add quiet patrols and share the single special slot.
const live = population({live:true, walkers:0, available:[], local:{}});
const opening = time => run(generate({time,shots:0}), live);
assert.equal(opening(5999).walkers,0);
assert.equal(opening(6000).walkers,8); // Two occupied sectors have valid sites.
assert.equal(opening(6000).specials,0);
assert.equal(run(generate({time:420000}),live).decisions[0].commands[0].kind,'Screamer');
assert.equal(run(generate({...late,seed:1}),live).decisions[0].commands[0].kind,'Brute');
assert.equal(run(generate(late),live).decisions[0].commands[0].kind,'Apex');
assert.equal(run(generate(late),{...live,predators:1}).specials,0);

const scheduled = {...live,nextHorde:45000};
const wave = run(generate({time:45000,shots:0}),scheduled);
assert.equal(wave.decisions.filter(d=>d.event==='HORDE').length,1);
assert.equal(wave.decisions[0].commands[0].sites.length,12);
assert.equal(run(generate({time:44999,shots:0}),scheduled).decisions[0].event,'PATROL');
assert.equal(run(generate({time:45000,shots:1,revive:true}),scheduled).decisions[0].event,'HORDE');
const rescue = generate({time:45000,shots:1,revive:true});
rescue.regions.NW.reviving=0;
rescue.regions.NW.downs15s=1;
assert.equal(run(rescue,scheduled).decisions[0].event,'HORDE');
assert.equal(run(rescue,{...scheduled,recoveryUntil:{NW:50000}}).decisions[0].reason,'Regional recovery');
assert.equal(run(recent,live).decisions[0].event,'PATROL');
assert.equal(run(generate({time:44000,shots:6}),scheduled).decisions[0].event,'INVESTIGATE');
// Only a committed wave starts the global timer. Rejected orders can retry.
globalThis.crypto ??= require("node:crypto").webcrypto;
let report;
const director = require('./director.js').observe(r=>report=r);
director.reset();
function tick(time,accept=false) {
  director.begin(time,0,null);
  director.player(0,0,0,100,-1,[144,144,0]);
  director.player(1,0,0,100,-1,[148,144,0]);
  for(let i=0;i<12;i++) director.site(i,180+i,144,0);
  const orders=director.plan();
  if(accept) for(let i=0;i<orders;i++) director.accept(i);
  director.finish();
  return report.decisions[0].event;
}
assert.equal(tick(45000),'HORDE');
assert.equal(tick(46000,true),'HORDE');
assert.equal(report.accepted.length,12);
assert.equal(tick(47000),'HOLD');
assert.equal(tick(120999),'PATROL');
assert.equal(tick(121000),'HORDE');

// Blackwood locks the offer once and treats the exit as one combat area,
// even with survivors on opposite sides of a district boundary.
const reserve = {...live,walkers:20,available:[],local:{}};
assert.ok(run(generate({time:569999,shots:0}),reserve).walkers>0);
assert.equal(run(generate({time:570000,shots:0}),reserve).walkers,0);
const {capacity} = require('./director.js');
assert.deepEqual([capacity(16,4),capacity(9,3),capacity(6,2),capacity(4,1),capacity(1,1)], [8,6,4,4,1]);
for(let alive=1;alive<=16;alive++) for(let teams=1;teams<=Math.min(alive,4);teams++) {
  assert.ok(capacity(alive,teams)>=1 && capacity(alive,teams)<=alive);
}
director.reset();
assert.equal(director.open(16,4),8);
assert.equal(director.open(4,1),8);
director.defend(630000);
director.begin(600000,2,[320,504,0]);
director.player(0,0,0,100,-1,[330,504,0]);
director.player(1,1,0,100,-1,[350,504,0]);
director.player(2,2,1,0,-1,[343,504,0]);
assert.equal(director.distant(475,504),false);
assert.equal(director.distant(481,504),true);
director.actor(0,0,355,504,54,false);
director.actor(1,0,600,504,54,false);
director.actor(2,0,367,504,54,true);
director.actor(3,0,880,504,54,true);
director.retired(4,0);
for(let i=0;i<20;i++) director.site(i,400+i,504,0);
const waveSize=director.plan();
for(let i=0;i<waveSize;i++) director.accept(i);
director.finish();
assert.equal(report.state.extraction.boarding,630000);
assert.equal(report.world.retired[0].id,4);
assert.equal(report.world.local.Exit,1);
assert.equal(report.decisions[0].event,'EXIT HORDE');
assert.equal(report.accepted.filter(a=>a.kind==='Walker').length,12);
assert.deepEqual(report.accepted.filter(a=>a.kind==='Redirect').map(a=>a.id),[2]);
director.begin(608000,2,[320,504,0]);
director.player(0,0,3,100,-1,null);
director.player(1,1,0,100,-1,[345,504,0]);
director.player(2,2,1,0,-1,null);
assert.equal(director.distant(800,800),false);
for(let i=0;i<12;i++) director.site(i,400+i,504,1);
director.plan();
director.finish();
assert.equal(report.decisions[0].event,'EXIT HORDE');
assert.equal(report.decisions[0].commands.find(c=>c.kind==='Walker').sites.length,10);
director.reset();
director.begin(0,0,null);
director.plan();
director.finish();
assert.equal(report.state.extraction,null);

let trials=0;
for(let walkers=0;walkers<=caps.walkers;walkers++) for(let pending=0;pending<=caps.walkers-walkers;pending++)
  for(const seed of [1,1973,8,1972]) for(const predators of [0,1]) for(const safe of [true,false]) {
    const state=generate({time:660000,seed,crowd:true,second:true});
    const world=population({walkers,predators,pendingWalkers:pending,local:{},
      available:Array.from({length:Math.floor(walkers/2)},(_,i)=>i)});
    if(!safe) world.sites=[];
    const out=run(state,world);
    if(!safe) assert.equal(out.walkers+out.specials,0);
    trials++;
  }
if(process.argv.includes('--json')) console.log(JSON.stringify(rows,null,2));
else {
  console.table(rows.map(({name,decisions,redirected,walkers,specials})=>{
    const d=decisions.find(d=>d.commands.length)||decisions[0];
    return {name,event:d.event,redirected,walkers,specials,reason:d.reason};
  }));
  console.log(rows.length+' scenarios and '+trials+' population combinations passed');
}
