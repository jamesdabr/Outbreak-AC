const assert=require('node:assert/strict');
const {runPlan}=require('./director.js');
const hubs=[[512,270],[512,818],[192,504],[840,504]];
const survivor=(team,position,life='active')=>({team,position,life});
const players=[survivor(0,[505,220]),survivor(0,[505,205]),survivor(1,[560,270]),
  survivor(2,[512,816],'downed'),survivor(3,null)];
const seen=new Set();
for(let seed=0;seed<10000;seed+=13) {
  const plan=runPlan(hubs,{players},seed);
  assert.equal(plan%4,0);
  assert.equal(plan,runPlan(hubs,{players,exit:[704,504]},seed));
  const other=Math.floor(plan/4);
  assert(other>0 && other<4);
  seen.add(other);
}
assert.equal(seen.size,3);
// Two members of one squad cannot outvote two rival squads. Regroup
// allows a short trip to the nearest surviving squad's district.
const grouped=[survivor(0,[512,310]),survivor(0,[512,318]),
  survivor(1,[512,718]),survivor(2,[512,918])];
assert.equal(runPlan(hubs,{players:grouped},0)%4,1);
assert.equal(runPlan(hubs,{players:grouped,match:{beat:'Regroup'}},0)%4,0);
assert.equal(runPlan(hubs,null,0),4);
console.log('PASS shared supply placement, regroup, seeded alternatives and exit independence');
