// node tests/solo/director-scenarios.cjs [--json]
const assert = require('node:assert/strict');
const {caps, snapshot, evaluate, region, capacity, observe} = require('../../apps/player/director.js');
const exit = [512,456,0];
const starts = [[144,144],[880,144],[144,880],[880,880]];
const roster = () => Array.from({length:16}, (_,id) => {
  const team = id%4, [x,y] = starts[team];
  return {id,team,position:[x+Math.floor(id/4)*4,y,0],health:100,life:'active',helper:null};
});
function generate({time=420000,seed=1,shots=24,crowd=false,alone=false,revive=false,second=false}={}) {
  const players = roster();
  if(crowd) for(const p of players.slice(0,4)) p.position = [512+2*p.id,480,0];
  if(alone) players[7].position = [480,480,0];
  if(revive) Object.assign(players[0],{life:'downed',helper:4,health:1});
  const events = [];
  for(const key of second ? ['NW','SE'] : [crowd ? (time>=480000 ? 'Exit':'Central') : 'NW'])
    for(let i=0;i<shots;i++) events.push({time:time-i*100,region:key,down:false});
  return snapshot({time,phase:Math.min(3,Math.floor(time/240000)),seed,exit,players,events});
}
function population(patch={}) {
  const sites = ['NW','SE','Central','Exit'].flatMap(key=>Array.from({length:96},(_,i)=>({
    id:key+i,region:key,hidden:true,safeDistance:true,reachable:true
  })));
  return {walkers:8,predators:0,pendingWalkers:0,pendingPredators:0,local:{NW:2},
    available:[1,2,3,4],sites,apexUsed:false,overrunUsed:false,recoveryUntil:{},...patch};
}
function run(state,world,checkReplay=true) {
  const before = checkReplay && JSON.stringify([state,world]);
  const decisions = evaluate(state,world);
  if(checkReplay) {
    assert.deepEqual(decisions,evaluate(state,world));
    assert.equal(JSON.stringify([state,world]),before);
  }
  const commands = decisions.flatMap(d=>d.commands);
  const redirected = commands.flatMap(c=>c.walkers||[]);
  const sites = commands.flatMap(c=>c.sites||[]);
  const spawned = kind => commands.filter(c=>c.kind===kind).flatMap(c=>c.sites).length;
  const walkers = spawned('Walker')+spawned('Crawler'), specials = spawned('Apex')+spawned('Stalker')+spawned('Screamer')+spawned('Brute');
  assert.equal(new Set(sites).size,sites.length);
  assert.equal(new Set(redirected).size,redirected.length);
  assert.ok(redirected.every(id=>world.available.includes(id)));
  assert.ok(walkers<=Math.max(0,caps.walkers-world.walkers-world.pendingWalkers));
  assert.ok(specials<=Math.max(0,caps.predators-world.predators-world.pendingPredators));
  assert.ok(spawned('Apex')+Number(world.apexUsed)<=caps.apexPerRound);
  assert.ok(walkers+specials<=64);
  assert.ok(redirected.length<=64);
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
check('Gunfire in Gather',{time:120000,shots:6},{},['INVESTIGATE',4,42,0]);
check('Standard firefight',{},{},['REINFORCE',4,64,0]);
check('Seeded surprise',{seed:1973,shots:31},{},['OVERRUN',4,63,1]);
check('Surprise spent',{seed:1973,shots:31},{overrunUsed:true},['HORDE',4,64,0]);
check('Sustained firefight',{shots:111},{overrunUsed:true},['OVERRUN',4,63,1]);
check('Revive under fire',{revive:true},{},['REINFORCE',4,64,0]);
check('Cooldown',{},{recoveryUntil:{NW:430000}},hold);
check('Full but mobile',{},{walkers:caps.walkers},['REINFORCE',4,0,0]);
check('All slots reserved',{},{walkers:caps.walkers-2,pendingWalkers:2,available:[]},hold);
check('One free slot',{},{walkers:caps.walkers-1,available:[]},['REINFORCE',0,1,0]);
check('Unsafe sites',{},{available:[],sites:population().sites.map((s,i)=>({
  ...s,[['hidden','safeDistance','reachable'][i%3]]:false
}))},hold);
check('No engine checks',{},{available:[],sites:null},hold);
const hunt=check('Isolated survivor',{alone:true,shots:0},{},['HUNT',4,20,1]);
assert.equal(hunt.commands[1].initialTarget,7);
assert.deepEqual(hunt.commands[1].lastKnownPosition,[480,480,0]);
check('Two hotspots',{second:true},{},['REINFORCE',4,64,0]);
const late={crowd:true,time:660000,seed:1,shots:0};
assert.equal(check('Exit approach',late,{},['EXIT HORDE',4,8,1]).commands[0].kind,'Apex');
assert.equal(check('Apex previously killed',late,{apexUsed:true},['EXIT HORDE',4,8,1]).commands[0].kind,'Brute');
check('Predator already active',late,{predators:1},['EXIT HORDE',4,8,1]);
check('Predators pending',late,{pendingPredators:3},['EXIT HORDE',4,8,0]);
check('Overrun roll at exit',{...late,seed:1972,shots:31},{},['EXIT HORDE',4,8,1]);
check('Results',{time:720000},{},hold);

assert.deepEqual(caps,{walkers:1536,predators:3,apexPerRound:1});
assert.equal(generate({time:239999}).exit,null);
assert.equal(generate({time:240000}).exit,null);
assert.equal(generate({time:479999}).exit,null);
assert.deepEqual(generate({time:480000}).exit,exit);
assert.equal(generate({time:479999}).phase,'Make the run');
assert.equal(generate({time:480000}).phase,'Attempt to exit');
const players=roster();
for(const p of players) p.life = p.id%2 ? 'extracted' : 'eliminated';
const ended=snapshot({time:700000,phase:2,players,events:[],seed:8,exit});
assert.equal(evaluate(ended,population())[0].commands.length,0);
const a=roster();
a[7].position=[341,480,0];a[8].position=[342,480,0];
assert.notEqual(region(a[7].position),region(a[8].position));
const adjacent=snapshot({time:320000,phase:1,players:a,events:[],seed:1,exit});
assert.ok(evaluate(adjacent,population()).every(d=>d.event==='HOLD'));
const recent=snapshot({time:400000,phase:1,players:roster(),events:[
  {time:385000,region:'NW',down:false},{time:385001,region:'NW',down:true}],seed:1,exit});
assert.equal(recent.regions.NW.shots15s,0);
assert.equal(recent.regions.NW.downs15s,1);
assert.equal(evaluate(recent,population())[0].reason,'Quiet region');

// Replay an accepted event followed by a second decision in the same region.
const during=generate({time:420000,seed:1973});
const first=run(during,population()).decisions[0];
const next=population({walkers:84,available:[],local:{NW:84},overrunUsed:true,
  recoveryUntil:{NW:during.timeMs+first.recoveryMs}});
assert.equal(run(generate({time:425000,seed:1973}),next).decisions[0].reason,'Regional recovery');
assert.equal(run(generate({time:430000,seed:1973}),next).decisions[0].reason,'Local group sufficient');
assert.equal(run(during,population({walkers:caps.walkers+1})).decisions[0].event,'HOLD');
assert.deepEqual(evaluate(during,population({pendingPredators:undefined})),
  [{event:'HOLD',reason:'Missing population or event history',commands:[]}]);
assert.equal(run(during,population({available:[1,1]})).decisions[0].event,'HOLD');

// Exercise every noise tier through the same observer used by the embedded server.
const live = population({live:true, walkers:0, available:[], local:{}});
const opening = time => run(generate({time,shots:0}), live);
assert.equal(opening(5999).walkers,0);
assert.equal(opening(6000).walkers,64);
assert.equal(opening(6000).specials,0);
const scheduled = {...live,nextHorde:45000};
const wave = run(generate({time:45000,shots:0}),scheduled);
assert.equal(wave.decisions.filter(d=>d.event==='HORDE').length,1);
assert.equal(wave.decisions[0].goal,84);
assert.equal(run(generate({time:44999,shots:0}),scheduled).decisions[0].event,'PATROL');
assert.equal(run(generate({time:45000,shots:1,revive:true}),scheduled).decisions[0].event,'HORDE');
const rescue = generate({time:45000,shots:1,revive:true});
rescue.regions.NW.reviving=0;
rescue.regions.NW.downs15s=1;
assert.equal(run(rescue,scheduled).decisions[0].event,'HORDE');
assert.equal(run(rescue,{...scheduled,recoveryUntil:{NW:50000}}).decisions[0].reason,'Regional recovery');
assert.equal(run(recent,live).decisions[0].event,'PATROL');
assert.equal(run(generate({time:44000,shots:6}),scheduled).decisions[0].event,'INVESTIGATE');
let report;
const director = observe(r=>report=r,()=>8);
function tick(time,{accept=false,shots=0,walkers=0,predators=0,sites=96}={}) {
  for(let i=0;i<shots;i++) director.activity(time,144+i%2*4,144,false);
  director.begin(time,0,null);
  director.player(0,0,0,100,-1,[144,144,0]);
  director.player(1,1,0,100,-1,[148,144,0]);
  for(let i=0;i<walkers;i++) director.actor(i,0,165,144,54,false,1,17,0,true,false);
  for(let i=0;i<predators;i++) director.actor(caps.walkers+i,2,165,144,110,false);
  director.routes(0,15); director.routes(1,15);
  for(let i=0;i<sites;i++) director.site(i,180+i%42,144+Math.floor(i/42),0,36+i%42,0);
  const orders=director.plan();
  if(accept) for(let i=0;i<orders;i++) director.accept(i);
  director.finish();
  return report.decisions[0].event;
}
for(const [shots,event,goal] of [[0,'PATROL',7],[5,'PATROL',7],[6,'INVESTIGATE',11],[15,'INVESTIGATE',11],
  [16,'REINFORCE',19],[30,'REINFORCE',19],[31,'HORDE',21],[60,'HORDE',21],
  [61,'LARGE HORDE',32],[100,'LARGE HORDE',32],[101,'OVERRUN',73],[111,'OVERRUN',73]]) {
  director.reset();
  assert.equal(tick(6000,{shots,accept:true}),event);
  assert.equal(report.decisions[0].goal,4*goal);
  assert.equal(report.accepted.some(a=>a.kind==='Screamer'),shots>60);
  assert.ok(report.accepted.length<=64);
}
// A stronger tier bypasses an active cooldown. Within one tier, consecutive
// scans finish the wave, then replace actual losses only after recovery.
director.reset();
assert.equal(tick(6000,{accept:true}),'PATROL');
assert.equal(tick(7000,{shots:6,walkers:28,accept:true}),'INVESTIGATE');
assert.equal(tick(8000,{shots:10,walkers:44,accept:true}),'REINFORCE');
assert.equal(tick(9000,{shots:15,walkers:60,accept:true}),'HORDE');
assert.equal(tick(10000,{shots:30,walkers:84,accept:true}),'LARGE HORDE');
assert.equal(tick(11000,{shots:50,walkers:128,predators:1,accept:true}),'OVERRUN');
assert.equal(report.accepted.length,64);
assert.equal(tick(12000,{walkers:192,predators:1}),'HOLD');
assert.equal(tick(14000,{walkers:192,predators:1,accept:true}),'OVERRUN');
assert.equal(report.accepted.length,64);
director.reset();
// The first scan includes a Screamer. Later scans fill the same 292-body
// response, counting accepted common infected only.
for(const [time,walkers,expected] of [[6000,0,64],[9000,63,64],[12000,127,64],[15000,191,64],[18000,255,37]]) {
  const shots=[6000,12000,15000].includes(time) ? 111 : 0;
  assert.equal(tick(time,{shots,walkers,predators:walkers ? 1 : 0,accept:true}),'OVERRUN');
  assert.equal(report.decisions[0].goal,292);
  assert.equal(report.accepted.length,expected);
}
assert.equal(tick(21000,{walkers:292,predators:1}),'HOLD');
assert.equal(tick(24000,{shots:111,walkers:292,predators:0,accept:true}),'OVERRUN');
assert.deepEqual(report.accepted.map(a=>a.kind),['Screamer']);
// Only committed orders advance timers. Partial periodic waves can be
// completed even after the global horde timer has moved on.
director.reset();
assert.equal(tick(45000),'HORDE');
assert.equal(tick(46000,{accept:true,sites:4}),'HORDE');
assert.equal(report.accepted.length,4);
assert.equal(tick(47000),'HOLD');
assert.equal(tick(49000,{accept:true,walkers:4}),'HORDE');
assert.equal(report.accepted.length,64);
assert.equal(tick(52000,{accept:true,walkers:68}),'HORDE');
assert.equal(report.accepted.length,8);
assert.equal(tick(120999),'PATROL');
assert.equal(tick(121000),'HORDE');

const reserve = {...live,walkers:caps.walkers-24,available:[],local:{}};
assert.ok(run(generate({time:449999,shots:0}),reserve).walkers>0);
assert.equal(run(generate({time:450000,shots:0}),reserve).walkers,0);
assert.equal(run(generate({time:450000,shots:61}),{...reserve,predators:2}).specials,0);
assert.equal(run(generate({time:449999,shots:61}),{...reserve,predators:2}).specials,0);
assert.equal(run(generate({time:120000,shots:61}),{...reserve,predators:1,pendingPredators:1}).specials,0);
assert.equal(run(generate({time:500000,shots:61}),{...reserve,predators:2,apexUsed:true}).specials,1);
assert.deepEqual([capacity(16,4),capacity(9,3),capacity(6,2),capacity(4,1),capacity(1,1)], [8,6,4,4,1]);
for(let alive=1;alive<=16;alive++) for(let teams=1;teams<=Math.min(alive,4);teams++) {
  assert.ok(capacity(alive,teams)>=1 && capacity(alive,teams)<=alive);
}
director.reset();
assert.equal(director.open(16,4),8);
assert.equal(director.open(4,1),8);
// A rejected Apex does not consume the round's only opportunity, even
// if a different survivor enters the area on the next scan.
director.begin(480000,2,[320,504,0]);
director.player(8,2,0,100,-1,[321,504,0]);
director.routes(8,15);
director.site(42,400,504,8,79,0);
director.plan();
assert.equal(director.order(0).kind,4);
director.finish();
assert.equal(report.accepted.length,0);
director.defend(540000,60000,false);
director.begin(480000,2,[320,504,0]);
director.player(0,0,0,100,-1,[330,504,0]);
director.player(1,1,0,100,-1,[350,504,0]);
director.player(2,2,1,0,-1,[343,504,0]);
assert.equal(director.distant(475,504),false);
assert.equal(director.distant(481,504),true);
director.routes(0,15);
director.actor(0,0,355,504,54,false,1,5,0,true,false);
director.actor(1,0,600,504,54,false,-1,999,-1,false,false);
director.actor(2,0,367,504,54,true,1,17,0,false,false);
director.actor(3,0,880,504,54,true,-1,999,-1,false,false);
director.retired(4,0);
for(let i=0;i<20;i++) director.site(i,400+i,504,1,50+i,0);
const waveSize=director.plan();
for(let i=0;i<waveSize;i++) director.accept(i);
director.finish();
assert.equal(report.state.extraction.boarding,540000);
assert.equal(report.world.retired[0].id,4);
assert.equal(report.accepted.filter(a=>a.kind==='Apex').length,1);
assert.equal(report.world.local.Exit,1);
assert.equal(report.decisions[0].event,'EXIT HORDE');
assert.equal(report.accepted.filter(a=>['Walker','Crawler'].includes(a.kind)).length,5);
assert.deepEqual(report.accepted.filter(a=>a.kind==='Redirect').map(a=>a.id),[2]);
director.defend(0,52000,true);
director.begin(488000,2,[320,504,0]);
director.player(0,0,3,100,-1,null);
director.player(1,1,0,100,-1,[345,504,0]);
director.player(2,2,1,0,-1,null);
assert.equal(director.distant(800,800),false);
director.routes(1,15);
for(let i=0;i<12;i++) director.site(i,400+i,504,1,55+i,0);
director.plan();
director.finish();
assert.equal(report.decisions[0].event,'HOLD');
assert.equal(report.decisions[0].reason,'No standing defender on site');
assert.equal(report.world.apexUsed,true);
assert.deepEqual(report.decisions[0].commands,[]);
assert.equal(report.state.extraction.paused,true);
assert.equal(report.state.extraction.boarding,0);
assert.equal(report.state.extraction.remainingMs,52000);
director.defend(560000,52000,false);
director.begin(508000,2,[320,504,0]);
director.plan();
director.finish();
assert.equal(report.state.extraction.paused,false);
assert.equal(report.state.extraction.boarding,560000);
director.reset();
director.begin(0,0,null);
director.plan();
director.finish();
assert.equal(report.state.extraction,null);
assert.equal(report.world.apexUsed,false);

// At capacity, redirect the nearest idle Walker and leave distant actors alone.
director.reset();
director.begin(15000,0,null);
director.player(0,0,0,100,-1,[144,144,0]);
for(let i=0;i<5;i++) director.actor(i,0,155,144,54,false,0,11,0,true,false);
director.actor(5,0,223,144,54,true,0,79,0,false,false);
director.actor(6,0,151,144,54,true,0,7,0,false,false);
for(let i=7;i<caps.walkers;i++) director.actor(i,0,900,900,54,true,-1,999,-1,false,false);
assert.equal(director.plan(),1);
assert.equal(director.order(0).kind,-1);
assert.equal(director.order(0).id,6);
director.finish();

// Replay actual inventory, a rolling movement window and accepted wave history
// through the same callbacks as the browser. No synthetic difficulty setting.
const pacing = observe(r=>report=r,()=>1);
function scene(time,{ammo=30,hp=100,lives=-2,armor=0,size=2,loot=false,x=144,fire=0,
                    phase=0,teams=1,accept=false,rescue=false}={}) {
  for(let n=0;n<fire;n++) pacing.activity(time,x,144,false);
  pacing.begin(time,phase,phase===2?[144,144,0]:null);
  for(let i=0;i<size;i++) pacing.player(i,i%teams,0,hp,-1,[x+i*3,144,0],ammo,armor,lives);
  if(rescue) pacing.player(9,0,1,1,0,[x,144,0],0,0,1);
  if(loot) for(let kind=0;kind<3;kind++) pacing.supply(x+10,144,kind);
  pacing.supply(x+100,144,0); // Outside every survivor's local search.
  pacing.routes(0,15);
  for(let i=0;i<96;i++) pacing.site(i,x+55+i%24,144+Math.floor(i/24),0,55+i%24,0);
  const orders=pacing.plan();
  if(accept) for(let i=0;i<orders;i++) pacing.accept(i,i);
  pacing.finish();
  const d=report.decisions[0];
  assert.deepEqual(evaluate(report.state,report.world)[0].commands,d.commands);
  return d;
}
pacing.reset();
pacing.begin(0,0,null);
pacing.player(0,0,4,100,-1,null,0,0,-2);
pacing.player(1,1,4,0,-1,null,0,0,-2);
pacing.plan();
pacing.finish();
scene(1000,{ammo:0});
assert.equal(report.state.players[0].returning,false);
assert.equal(report.state.players[1].returning,true);
scene(2000,{ammo:14});
assert.equal(report.state.players[1].returning,false);
pacing.reset();
const scarce=scene(6000,{ammo:0,rescue:true});
assert.equal(scarce.pace.beat,'Scavenge');
assert.equal(scarce.pace.armed,0);
assert.equal(scarce.goal,16);
assert.equal(scarce.commands.flatMap(c=>c.sites).length,16);
const access=scene(7000,{loot:true,ammo:9});
assert.equal(access.pace.caches,3);
assert.equal(access.pace.lowAmmo,2);
assert.equal(access.goal,24);
assert.equal(scene(8000,{hp:35}).pace.beat,'Relief');
assert.equal(scene(9000,{lives:1}).pace.shortHanded,1);
assert.equal(scene(10000,{lives:1,size:3}).pace.beat,'Steady');
assert.equal(scene(12000,{loot:true}).pace.reason,'Holding supplies');
assert.equal(scene(13000,{loot:true}).goal,36);
const moving=scene(14000,{x:180,armor:25,size:3});
assert.equal(moving.pace.moving,2);
assert.equal(moving.pace.goalDelta,4);
pacing.reset();
scene(200000,{accept:true});
scene(240000,{phase:1,teams:2});
assert.equal(scene(247000,{x:180,phase:1,teams:2}).pace.reason,'Shared district on the run');
pacing.reset();
for(let i=0;i<100;i++) pacing.pvp(30001+i,144,144,1);
pacing.pvp(30100,880,880,99);
const firefight=scene(45000);
assert.equal(firefight.pace.pvp,100);
assert.equal(firefight.pace.tracked,0);
assert.equal(firefight.event,'PATROL');
assert.equal(firefight.goal,20);
assert.equal(scene(45100).event,'HORDE'); // Unaccepted orders start no timers.
const peak=scene(46000,{accept:true});
assert.equal(peak.pace.beat,'Peak');
assert.equal(peak.goal,72);
assert.equal(scene(48999).reason,'Regional recovery');
const partial=scene(50000);
assert.equal(partial.pace.reason,'Completing wave');
assert.equal(partial.commands.flatMap(c=>c.sites).length,8);
scene(51000,{accept:true});
const relief=scene(66000);
assert.equal(relief.pace.reason,'Recent horde');
assert.equal(relief.goal,16);
assert.equal(scene(78000).goal,28);
pacing.reset();
pacing.pvp(45000,144,144,50);
assert.equal(scene(45000,{fire:31,ammo:0,rescue:true}).event,'HORDE');
pacing.reset();
const finale=scene(480000,{phase:2,ammo:0,hp:20});
assert.equal(finale.pace.beat,'Finale');
assert.equal(finale.pace.goalDelta,0);
assert.equal(finale.goal,8);

let trials=0;
for(const seed of [1,1973,8,1972]) for(const safe of [true,false]) {
  const state=generate({time:660000,seed,crowd:true,second:true,shots:111});
  const base=population({local:{}});
  if(!safe) base.sites=[];
  // Sweep every remaining capacity with empty, partial and full reservations.
  // Only the unreserved population can supply redirects. Use --exhaustive
  // to check every possible split of active and pending slots.
  for(let occupied=0;occupied<=caps.walkers;occupied++) {
    const reservations=process.argv.includes('--exhaustive') ?
      Array.from({length:occupied+1},(_,i)=>i) : new Set([0,Math.floor(occupied/2),occupied]);
    for(const pending of reservations) {
      const walkers=occupied-pending;
      const available=Array.from({length:Math.floor(walkers/2)},(_,i)=>i);
      for(let predators=0;predators<=caps.predators;predators++) {
        const world={...base,walkers,predators,pendingWalkers:pending,available};
        const out=run(state,world,false);
        if(!safe) assert.equal(out.walkers+out.specials,0);
        trials++;
      }
    }
  }
}
if(process.argv.includes('--json')) console.log(JSON.stringify(rows,null,2));
else {
  console.table(rows.map(({name,decisions,redirected,walkers,specials})=>{
    const d=decisions.find(d=>d.commands.length)||decisions[0];
    return {name,event:d.event,redirected,walkers,specials,reason:d.reason};
  }));
  console.log(rows.length+' scenarios, live resource and pacing replays, and '+trials+' population combinations passed');
}
