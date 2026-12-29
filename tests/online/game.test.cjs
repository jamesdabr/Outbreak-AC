'use strict';

const test = require('node:test');
const assert = require('node:assert/strict');
const {Match, STEP, DURATION} = require('../../services/match/game.cjs');
const input = overrides => ({type:'input',forward:0,right:0,yaw:0,pitch:0,...overrides});

test('Squads gives both humans independent loadouts on the full Blackwood map',async()=>{
  const m=await Match.create('squads');
  const start=m.snapshot(1);
  assert.equal(start.players.length,16);
  assert.equal(start.players.filter(p=>p.team===start.players[0].team).length,4);
  assert.equal(start.players[1].team,start.players[0].team);
  assert.equal(start.items.length,106);
  assert.equal(start.me.name,'Knife');
  assert.equal(start.me.lives,-2);
  assert.equal(start.time+start.left,900000);
  assert.equal(start.me.known,0);
  assert.equal(start.sites.length,3);
  assert.equal(start.personal,undefined);
  assert.equal(m.input(1,input({hp:999})),false);
  assert.equal(m.input(1,input({yaw:NaN})),false);
  assert.equal(m.input(1,input({slot:42})),false);
  // Walk the guest to the starting district's inner pistol. Never submit
  // coordinates, a pickup ID or damage from the client.
  const home=start.players[0];
  const x=home.x+(home.x<512?12:-12), y=home.y+(home.y<512?18:-18);
  // A CPU can reach the same pistol first. Stay within reach for its
  // normal map respawn, just as a human holding E would.
  for(let n=0;n<16000/STEP && m.world.players[1].first<0;n++) {
    const p=m.world.players[1];
    const yaw=Math.atan2(x-p.x,p.y-y)*180/Math.PI;
    const forward=Number(Math.hypot(p.x-x,p.y-y)>2);
    assert.ok(m.input(1,input({forward,yaw,use:true})));
    m.tick();
  }
  assert.equal(m.world.players[1].first,1);
  assert.equal(m.world.players[0].first,-1);
  assert.ok(m.input(1,input({slot:0,fire:true})));
  m.tick();
  assert.equal(m.snapshot(1).me.ammo,19);
  assert.equal(m.snapshot(0).me.name,'Knife');
  m.input(1,input({reload:true}));
  for(let n=0;n<40;n++) m.tick();
  assert.equal(m.snapshot(1).me.ammo,20);
  m.input(1,input({drop:true}));
  m.tick();
  assert.equal(m.snapshot(1).me.name,'Knife');
  assert.ok(m.snapshot(0).props.some(p=>p[3]===1));
});

test('Rogues starts independently, with 30 CPUs and no hidden opponent coordinates',async()=>{
  const m=await Match.create('rogues');
  const a=m.snapshot(0), b=m.snapshot(1);
  assert.equal(a.players.length,32);
  assert.notEqual(a.players[0].team,a.players[1].team);
  assert.ok(b.players[1].x>0);
  assert.ok(a.players.some(p=>p.x===undefined));
  assert.ok(a.players.every(p=>!p.moving || p.id>=2));
  m.leave(0);
  for(let i=0;i<20;i++) m.tick();
  assert.equal(m.snapshot(1).players[0].connected,false);
  assert.equal(m.snapshot(1).players[0].life,2);
  assert.equal(m.snapshot(1).time,21*STEP);
  assert.equal(m.result,false);
});

test('the production clock, infected Director and extraction phase run to results',async()=>{
  const m=await Match.create('squads');
  const phases=new Set();
  let infected=0, exit=false;
  for(let n=0;n<=DURATION/STEP && !m.result;n++) {
    phases.add(m.world.phase);
    infected=Math.max(infected,m.world.infected.length);
    if(m.world.phase==='Attempt to exit') exit ||= [1,2,4].includes(m.world.personal[0].known);
    m.sent();
    m.tick();
  }
  assert.ok(infected>16);
  assert.deepEqual([...phases],['Gather','Make the run','Attempt to exit']);
  assert.ok(exit);
  assert.equal(m.result,true);
  assert.equal(m.world.phase,'Round over');
  assert.ok(m.snapshot(1).me.score);
});
