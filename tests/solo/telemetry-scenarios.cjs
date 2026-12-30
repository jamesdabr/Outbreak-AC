// node tests/solo/telemetry-scenarios.cjs
const assert = require('node:assert/strict');
const {create} = require('../../apps/player/telemetry.js');
const {caps} = require('../../apps/player/director.js');
const t=create();
const report=(timeMs,accepted=[],retired=[])=>t.report({
  state:{timeMs,phase:'Gather',regions:{NW:{shots15s:72}},
    players:[0,1,4].map(id=>({id,team:id%4,life:'active',health:100,region:'NW'}))},
  world:{walkers:caps.walkers,predators:3,retired},
  decisions:[{region:'NW',response:{until:18000}}],
  accepted,caps
});

t.loadout(0,0,-2,5,1,19,40,2);
t.event(0,'strategy',0,-1,3,320000);
report(0,[{region:'NW',event:'HORDE',kind:'Walker',id:982,slot:0}]);
report(1000,[{region:'NW',event:'HORDE',kind:'Redirect',id:2,slot:2}]);
t.event(1010,'attempt',-1,0,1,0);
t.event(1100,'damage',-1,0,14,-1);
t.event(1200,'stall',-3,1,2300,0);
t.event(1220,'zombieHit',0,-1,54,0);
t.event(1220,'zombieKill',0,-1,54,0);
report(2000,[],[{id:2,kind:'Walker'}]);
// Reused slots cannot inflate an earlier horde's hits.
t.event(2200,'damage',-1,0,14,-1);
t.event(2350,'damage',-3,1,14,-1);
t.event(2400,'attempt',-caps.walkers-3,1,1,4);
t.event(3300,'damage',-caps.walkers-3,1,40,-5);
t.event(3300,'damage',-caps.walkers-3,0,40,-5);
t.event(3350,'damage',0,1,25,1);
t.event(3400,'damage',1,0,28,6);
t.event(3410,'damage',4,0,4,7);
t.event(3415,'damage',0,0,3,7);
t.event(3420,'down',1,0,3,6);
t.event(8420,'revive',4,0,40,3);
t.event(8500,'death',1,0,2,0);
t.event(8500,'queued',0,0,20000,-2);
t.event(28500,'redeploy',0,0,-2,0);
t.event(39000,'death',-1,1,2,-10);
t.event(39000,'wipe',-1,-1,1,0);
t.event(39000,'out',1,1,0,0);
t.event(40000,'presence',0,0,1,60000);
t.event(50000,'presence',0,0,0,50000);
t.event(55000,'presence',0,0,1,50000);
t.event(105000,'board',-1,-1,1,0);
t.event(106000,'extract',0,0,1,3);
[0,10,30,null,3000,3060].forEach(t.frame);
const result=t.summary();
for(const text of [
  'HP lost · infected 122 | opponents 53 | friendly 4 | self 3',
  'Downs 1 | deaths 2 (1 finish) | revives 1 | redeployments 1',
  'Walker cap 2.0s','30.0 ms mean, 60 ms max, 1/3 over 50 ms',
  'Walker · 1 spawned, 1 killed, 1 attempt, 3 hits, 42 HP dealt, 0 downs, 1 stall',
  'Apex · 0 spawned, 0 killed, 1 attempt, 2 hits, 80 HP dealt',
  '1 wave, 1/2 assignments hit','1/2 made contact, 1 attempt, 1 hit, 14 HP dealt',
  'Red objective · departure 5:20','Blue wiped','defense 60.0s in 2 visits',
  'PvP 1 encounter, 25 dealt / 28 taken'
]) assert.ok(result.text.includes(text),text);
for(const text of ['pistol 19/40','Downed by CPU 01','Revived by CPU 04','Redeployed · unlimited returns','Finished by CPU 01 (knife)','Extracted · seat 1/3'])
  assert.ok(result.histories[0].text.includes(text),text);
assert.match(result.histories[1].text,/Bled out after down by infected #0/);
assert.deepEqual(t.summary(),result);
for(let i=0;i<5000;i++) t.event(107000+i,'presence',0,0,i%2,0);
assert.match(t.summary().histories[0].text,/earlier entries omitted/);
assert.ok(t.summary().histories[0].text.length<6000);

const bots=create();
assert.equal(bots.summary().cpu,'');
bots.cpu(1000,1,'route',0,0,-1,60,-1);
bots.cpu(3000,1,'withdraw',4,3,11,40,23);
bots.event(3500,'cpuShot',1,-1,0,0);
bots.event(3510,'cpuAim',1,0,42,1);
bots.event(3520,'cpuAim',1,0,32,0);
assert.match(bots.summary().cpu,/Aimed at You · 2 attempts · 1 returning fire · mean range 37/);
bots.cpu(4000,1,'withdraw',5,4,9,39,25);
bots.event(4500,'down',-1,1,3,-1);
bots.event(5500,'death',-1,1,2,-1);
bots.cpu(35500,1,'revive',0,0,-1,-1,5);
bots.cpu(36500,1,'revive',0,0,-1,-1,5);
const review=bots.summary().cpu;
assert.match(review,/CPU 01 · 1 shot · 1 revive attempt/);
assert.match(review,/route 2.0s \| withdraw 1.5s \| revive 1.0s/);
assert.match(review,/down · last decision 0:04 withdraw · 5 near, 4 chasing, closest 9, ammo 39, leader 25/);
assert.equal(bots.summary().cpu,review);
assert.match(review,/Retreats 1 · clear 0 · caught 1 · unresolved 0/);
bots.cpu(36600,1,'escape crowd',6,2,10,4,44);
bots.cpu(36700,1,'escape close',4,2,5,3,47);
bots.cpu(36800,1,'route',0,0,-1,3,44);
bots.cpu(39000,1,'avoid',1,1,17,3,40);
bots.cpu(40000,1,'route',0,0,-1,3,39);
bots.cpu(43000,1,'route',0,0,-1,3,30);
assert.match(bots.summary().cpu,/Retreats 2 · clear 1 · caught 1 · unresolved 0/);
for(let i=0;i<1000;i++) bots.cpu(44000+i,1,i%2?'cover':'avoid',2,1,13,21,5);
assert.ok(bots.summary().cpu.length<1600);
const squads=create();
squads.event(1500,'formation',4,0,2,70);
squads.event(3500,'formation',4,0,2,24);
squads.event(5500,'formation',4,4,0,0);
squads.event(5600,'rescue',4,0,0,0);
squads.event(5700,'rescue',4,0,1,0);
squads.event(5750,'hub',4,0,2,0);
squads.event(5800,'stance',0,1,4,12);
squads.report({state:{timeMs:6000,phase:'Gather',regions:{},players:[]},
  decisions:[{pace:{beat:'Build'}}],world:{walkers:0,predators:0},caps,accepted:[]});
const result2=squads.summary();
assert.match(result2.cpu,/Roles support, lead · last leader CPU 04 · over 42 units 1\/2 follower samples · max gap 70/);
assert.match(result2.cpu,/Rescue assignments 1 · interrupted 1 · cover 0/);
assert.match(result2.text,/Red reached Pine Trail · CPU 04/);
assert.match(result2.text,/Red sees Blue · seats at 12 units/);
assert.match(result2.text,/Gather · Build 1/);
// Survival bonuses land exactly at the two phase transitions.
{
  const game=create();
  for(const [timeMs,expected] of [[0,0],[239999,30],[240000,90],[479999,120],[480000,380],[480001,380]]) {
    game.report({state:{timeMs,phase:timeMs<240000?'Gather':timeMs<480000?'Make the run':'Attempt to exit',
      regions:{},players:[{id:0,team:0,life:'active',lives:timeMs<480000?-2:1}]},
      world:{walkers:0,predators:0},caps,accepted:[],decisions:[]});
    assert.equal(game.scores().rows[0].points.Survival,expected);
  }
}
// Repeated visits cannot farm defense.
{
  const game=create();
  const snapshot=(timeMs,life='active')=>game.report({
    state:{timeMs,phase:life==='extracted'?'Results':'Gather',regions:{},players:[{id:0,team:0,life,lives:timeMs>=480000?1:-2}]},
    world:{walkers:0,predators:0},caps,accepted:[],decisions:[]
  });
  snapshot(0);
  for(let i=1;i<=45;i++) game.event(i*1000,'zombieKill',0,-i,10,0);
  game.event(50000,'zombieKill',0,-caps.walkers-1,10,1);
  game.event(60000,'headshot',0,-caps.walkers-2,1,3);
  game.event(60000,'zombieKill',0,-caps.walkers-2,10,3);
  game.event(485000,'presence',0,0,1,60000);
  game.event(500000,'presence',0,0,0,45000);
  game.event(530000,'presence',0,0,1,45000);
  game.event(620000,'board',-1,-1,1,0);
  game.event(712000,'extract',0,0,1,1);
  snapshot(712000,'extracted');
  const result=game.scores();
  assert.equal(result.rows[0].total,2310);
  assert.equal(result.rows[0].headshots,1);
  assert.equal(result.mvp,'You');
  assert.equal(result.squads[0].total,2310);
  assert.deepEqual(game.scores(),result);
  assert.match(game.summary().text,/You · 2310 pts/);
}
{
  const game=create();
  const snapshot=(timeMs,escaped=[])=>game.report({
    state:{timeMs,phase:'Gather',regions:{},players:[0,1,4,8,12].map(id=>({
      id,team:id%4,life:escaped.includes(id)?'extracted':'active',lives:3}))},
    world:{walkers:0,predators:0},caps,accepted:[],decisions:[]
  });
  snapshot(0);
  const me=()=>game.scores().rows.find(r=>r.id===0);
  game.event(1,'zombieHit',0,-caps.walkers-1,5,1);
  game.event(2,'zombieHit',0,-caps.walkers-1,5,1);
  game.event(3,'zombieKill',4,-caps.walkers-1,5,1);
  game.event(4,'zombieKill',4,-caps.walkers-1,5,1);
  assert.equal(me().points.Infected,15);
  for(const time of [100,200]) {
    game.event(time,'down',-1,4,3,-1);
    game.event(time+1,'revive',0,4,40,3);
  }
  assert.equal(me().points.Teamwork,100);
  game.event(300,'down',0,1,3,1);
  game.event(301,'death',0,1,2,1);
  game.event(302,'down',0,4,3,1);
  game.event(303,'death',0,4,2,1);
  assert.equal(me().points.PvP,125);
  game.event(400,'down',1,0,3,1);
  game.event(60500,'revive',4,0,40,3);
  snapshot(61000);
  assert.equal(me().points.Survival,0);
  assert.equal(game.scores().mvp,'');
  assert.equal(game.scores().squads.length,0);
  snapshot(62000,[0,4,8,12]);
  assert.equal(me().points.Teamwork,700);
  assert.equal(game.scores().squads.length,1);
  assert.equal(game.scores().squads[0].name,'Red');
}
// A high-scoring player who missed extraction cannot take MVP. Ties share it.
{
  const game=create();
  for(let i=0;i<8;i++) game.event(i,'zombieKill',0,-caps.walkers-1,10,4);
  game.report({state:{timeMs:720000,phase:'Results',regions:{},players:[0,1,2].map(id=>({
    id,team:id,life:id?'extracted':'eliminated',lives:1}))},
    world:{walkers:0,predators:0},caps,accepted:[],decisions:[]});
  const result=game.scores();
  assert.equal(result.rows[0].id,0);
  assert.equal(result.mvp,'CPU 01 / CPU 02');
  assert.deepEqual(result.squads.map(s=>s.name),['Blue','Green']);
}
{
  const game=create();
  const report=(timeMs,escaped)=>game.report({
    state:{timeMs,phase:'Gather',regions:{},players:[0,4,8].map(id=>({
      id,team:escaped && !id?4:0,life:escaped?'extracted':'active',lives:escaped?1:3}))},
    world:{walkers:0,predators:0},caps,accepted:[],decisions:[]
  });
  report(0,false);
  game.event(100,'down',0,4,3,6);
  game.event(200,'betrayal',0,12,1,0);
  game.event(300,'rogue',0,8,2,0);
  game.event(400,'death',0,4,2,-10);
  report(1000,true);
  const result=game.scores(), me=result.rows.find(r=>!r.id);
  assert.equal(me.points.PvP,0);
  assert.equal(me.points.Teamwork,0);
  assert.equal(me.points.Extraction,1000);
  assert.equal(result.squads.find(s=>s.name==='Red').escapes,2);
  assert.match(game.summary().text,/You declared Rogue/);
}
// The 14:34 Blackwood round. Server declarations must stay distinct from
// death evidence, including when the downer is client zero.
{
  const game=create();
  game.report({state:{timeMs:290000,phase:'Gather',regions:{},
    players:[0,1,4,8,12].map(id=>({id,team:id%4,life:'active',lives:3}))},
    world:{walkers:0,predators:0},caps,accepted:[],decisions:[]});
  game.event(292000,'down',0,12,3,5);
  game.event(298000,'revive',4,12,40,3);
  game.event(301000,'down',0,12,3,5);
  game.event(308000,'down',0,8,3,6);
  game.event(309000,'down',0,4,3,6);
  game.event(315000,'death',-44,12,2,-1);
  game.event(315000,'betrayal',0,12,1,0);
  game.event(321000,'death',-28,8,2,-1);
  const before=game.summary();
  assert.match(before.histories[0].text,/Friendly down cleared · CPU 12 revived/);
  assert.match(before.text,/5:15 You received final warning/);
  assert.match(before.text,/5:21 Friendly down by You · CPU 08 died by infected finish/);
  assert.doesNotMatch(before.text,/declared Rogue/);
  game.event(321000,'rogue',0,8,2,0);
  game.event(322000,'death',0,4,2,-11);
  const after=game.summary();
  assert.match(after.text,/5:21 You declared Rogue/);
  assert.match(after.text,/CPU 04 died by squad wipe/);
  assert.equal(game.scores().rows.find(r=>!r.id).points.PvP,0);
}
{
  const game=create();
  game.event(8500,'cpuArmed',4,-1,8400,1);
  game.event(38000,'redeploy',4,4,2,0);
  assert.match(game.summary().cpu,/start pistol in 8.4s .*return 1 none recorded/);
  game.event(44200,'cpuArmed',4,-1,6200,6);
  game.event(80000,'redeploy',4,4,1,0);
  assert.match(game.summary().cpu,/start pistol in 8.4s .*return 1 rifle in 6.2s .*return 2 none recorded/);
}
console.log('Solo telemetry and scoring scenarios passed.');
