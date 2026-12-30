'use strict';

const test = require('node:test');
const assert = require('node:assert/strict');
const {Match, STEP, DURATION} = require('../../services/match/game.cjs');
const input = overrides => ({type:'input',forward:0,right:0,yaw:0,pitch:0,...overrides});

test('both survivors share the room loot roll, including its respawns',async t=>{
  let now=1760003000000;
  t.mock.method(Date,'now',()=>now);
  for(const mode of ['squads','rogues']) {
    const a=await Match.create(mode);
    const ids=a.snapshot(0).items;
    assert.equal(new Set(ids).size,106);
    assert.deepEqual(a.snapshot(1).items,ids);
    const taken=new Set();
    let returned=false;
    while(a.time<18000 && !returned) {
      a.tick();
      const visible=new Set(a.world.items);
      for(const id of visible) assert.ok(ids.includes(id),'a discarded alternative spawned');
      for(const id of ids) {
        if(!visible.has(id)) taken.add(id);
        else if(taken.has(id)) returned=true;
      }
    }
    assert.ok(returned,'a collected map item respawned');
    assert.deepEqual(a.snapshot(0).items,a.snapshot(1).items);
    now+=137; // A second room started within the same second.
    const b=await Match.create(mode);
    assert.equal(b.world.items.length,106);
    assert.notDeepEqual(b.world.items,ids);
  }
});

test('Squads gives both humans independent loadouts on the full Blackwood map',async t=>{
  // Start at Cedar Heights. The guest approaches the north door of the
  // house to the west, then checks both possible pistol positions.
  t.mock.method(Date,'now',()=>1760003000000);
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
  assert.deepEqual([start.players[0].x,start.players[0].y],[144,144]);
  let atDoor=false;
  // A CPU may arrive first. Allow time for the selected gun to respawn.
  for(let n=0;n<16000/STEP && m.world.players[1].first<0;n++) {
    const p=m.world.players[1];
    if(Math.abs(p.x-104)<2) atDoor=true;
    const x=104, y=atDoor?161:142;
    const yaw=Math.atan2(x-p.x,p.y-y)*180/Math.PI;
    const forward=Number(Math.hypot(p.x-x,p.y-y)>0.8);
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
