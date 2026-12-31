'use strict';
const test=require('node:test');
const assert=require('node:assert/strict');
const crypto=require('node:crypto');

test('confirmed Walker impact identifies the live body, owning trigger and melee contact',async t=>{
  // Use the same live Walker approach as the two swipe cases.
  const seed=2;
  let now=0;
  t.mock.method(Date,'now',()=>1760000000000+seed*1000000+now);
  t.mock.method(crypto,'randomInt',()=>Math.imul(seed+1,2654435761)>>>0);
  const {Match}=require('../../services/match/game.cjs');
  const game=await Match.create('squads',{version:2});
  let slot=-1,seq=0,contact;
  while(now<45000 && !contact) {
    now=game.time;
    const p=game.world.players[0],gap=w=>Math.hypot(w[1]-p.x,w[2]-p.y);
    const w=game.world.infected.find(w=>w[0]===slot && w[9]>0) ||
      game.world.infected.find(w=>w[5]===0 && w[9]>0 && gap(w)<13);
    if(w) {
      slot=w[0];
      const angle=Math.atan2(w[1]-p.x,p.y-w[2])*180/Math.PI;
      const stamp=now/5;
      const cmd=[++seq,stamp,1,0,Math.round(angle*100),0,+(gap(w)<3),-1,0,-1];
      assert.ok(game.input(0,{type:'controls',seen:now,life:p.sequence,stamp,frames:[cmd]}));
    }
    game.tick();
    const view=game.snapshot(0);
    contact=view.impacts.find(e=>e[10]===0);
    if(contact) {
      const victim=view.infected.find(w=>w[0]===contact[2]);
      assert.equal(contact[3],victim[10]);
      assert.ok(view.me.bodies.some((value,i)=>i%5===4 && value===1));
      assert.deepEqual(contact[11],view.me.accepted.slice(1,4));
      assert.ok(view.events.some(e=>e[1]==='confirm' && e[2]===0));
      assert.ok(contact[6]>0 && contact[6]<7);
    }
    game.sent();
    assert.deepEqual(game.snapshot(0).impacts,[]);
  }
  assert.ok(contact);
});
