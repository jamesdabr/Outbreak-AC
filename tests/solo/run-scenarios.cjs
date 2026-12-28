const assert=require('node:assert/strict');
const {runPlan,observe}=require('../../apps/player/director.js');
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
// Same player cluster and even the same seed must not pin either objective.
for(let seed=0;seed<128;seed++) {
  let recent=[], previous;
  for(let round=0;round<16;round++) {
    const p=runPlan(hubs,{players},seed,recent);
    assert.equal(p,runPlan(hubs,{players,exit:[704,504]},seed,recent));
    assert.notEqual(p%4,p>>2);
    if(previous!==undefined) {
      assert.notEqual(p%4,previous%4);
      assert.notEqual(p>>2,previous>>2);
    }
    if(recent.length===4) recent=[];
    recent.push(p);
    assert.equal(new Set(recent.map(n=>n%4)).size,recent.length);
    assert.equal(new Set(recent.map(n=>n>>2)).size,recent.length);
    previous=p;
  }
}
// Reloading the menu constructs a new Director. Polling in one match
// must only advance the rotation once, even with corrupt starting data.
let stored='invalid',writes=0;
Object.defineProperty(globalThis,'localStorage',{value:{
  getItem:()=>stored,setItem:(_,value)=>{stored=value; writes++;}
},configurable:true});
const plans=[];
for(let i=0;i<4;i++) {
  const director=observe(()=>{},()=>0,!!(i%2));
  director.reset();
  plans.push(director.runPlan(hubs));
  assert.equal(director.runPlan(hubs),plans[i]);
}
assert.equal(writes,4);
assert.equal(new Set(plans.map(p=>p%4)).size,4);
assert.equal(new Set(plans.map(p=>p>>2)).size,4);
delete globalThis.localStorage;
console.log('PASS four-round objective rotation, shared supplies, regroup and exit independence');
