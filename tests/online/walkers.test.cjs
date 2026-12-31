'use strict';

const test = require('node:test');
const assert = require('node:assert/strict');
const {observe} = require('../../apps/player/director.js');
const create = require(process.env.OUTBREAK_ENGINE || '../../services/match/engine.cjs');

// Use the same seeded room for both choices. Let the Director spawn the
// horde and approach the first nearby Walker with normal human controls.
for(const dodge of [false,true]) test(dodge ? 'sidestepping evades a Walker swipe' :
  'running into a Walker stops at its body and takes one timed swipe',async t=>{
  // In dense Cedar Heights the squad shoots the first Walker in seed 1
  // before it can swing. Seed 3 produces the same live approach for both runs.
  const seed=3;
  let now=0, slot=-1, swing=0, yaw=0;
  const hits=[];
  t.mock.method(Date,'now',()=>1760000000000+seed*1000000+now);
  const game=await create({
    print(){},onPact(){},requests:[-1,-1],
    director:observe(()=>{},()=>Math.imul(seed+1,2654435761)>>>0,false),
    onSoloEvent(time,kind,actor,target,value){
      if(slot<0 || actor!==-slot-1 || target!==0) return;
      if(kind==='attempt') swing=time;
      if(kind==='damage') hits.push([time,value]);
    }
  });
  assert.equal(game._match_init(0),1);
  while(now<30000 && (!swing || now<swing+400)){
    now=game._match_tick();
    game._match_snapshot();
    const {players,infected}=game.world;
    const p=players[0];
    const gap=w=>Math.hypot(p.x-w[1],p.y-w[2]);
    if(slot<0){
      const w=infected.find(w=>w[5]===0 && w[9]>0 && gap(w)<13);
      if(!w) continue;
      slot=w[0];
    }
    const w=infected.find(w=>w[0]===slot);
    assert.ok(w && w[9]>0);
    // Track the approach while the Walker steers around its neighbors.
    // Lock the same heading for both choices once the swing begins.
    if(!swing) yaw=Math.atan2(w[1]-p.x,p.y-w[2])*180/Math.PI;
    // Survivor and Walker radii are 1.1 and 1.0. Allow for float rounding.
    assert.ok(gap(w)>=2.1-.01,'survivor crossed into the Walker body');
    const strafe=dodge && swing>0;
    game._match_input(0,strafe?0:1,strafe?1:0,yaw,0,0,-1,0);
  }
  assert.ok(swing,'Walker started a swipe');
  assert.equal(now-swing,400);
  assert.deepEqual(hits,dodge ? [] : [[swing+400,14]]);
  assert.equal(game.world.players[0].hp,dodge ? 100 : 86);
  if(!dodge){
    const p=game.world.players[0],w=game.world.infected.find(w=>w[0]===slot);
    assert.ok(Math.hypot(p.x-w[1],p.y-w[2])<2.15,'head-on run stopped at contact');
  }
});
