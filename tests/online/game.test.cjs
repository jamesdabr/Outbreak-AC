'use strict';

const test = require('node:test');
const assert = require('node:assert/strict');
const {Ground, Match, STEP, DURATION, HOLD} = require('../../services/match/game.cjs');
const ground = new Ground(require(process.env.OUTBREAK_ARENA));
const input = overrides => ({type:'input',forward:0,right:0,yaw:0,pitch:0,
  fire:false,reload:false,aid:false,...overrides});

test('the real Blackwood road is traversable and both players can defend the gate', () => {
  const m = new Match(ground);
  for(let i=0; i<30000/STEP && !m.result; i++) {
    for(const [slot,p] of m.players.entries()) {
      m.input(slot,input({forward:Number(p.y>m.gate.y+.5),fire:true}));
    }
    m.tick();
    for(const p of m.players) assert.ok(ground.clear(p.x,p.y,1));
  }
  assert.equal(m.result,'extracted');
  assert.equal(m.progress,HOLD);
  for(const p of m.players) {
    assert.ok(p.hp && p.kills && p.shots>30);
    assert.ok(p.ammo>=0 && p.ammo<=30);
  }
});

test('inputs expire, stay in bounds and cannot claim position, damage or ammo', () => {
  const m = new Match(ground);
  for(const data of [{hp:100},{ammo:99},{x:0},{hits:5},{forward:2},{pitch:95},{yaw:NaN},{fire:1}]) {
    assert.equal(m.input(0,input(data)),false);
  }
  const me=m.players[0], start=me.y;
  m.input(0,input({forward:1,fire:true}));
  for(let i=0;i<20;i++) m.tick();
  assert.ok(me.y<start && start-me.y<7 && me.kills>0);
  assert.equal(me.moving,false);
  const ammo=me.ammo;
  m.input(0,input({reload:true,fire:true}));
  m.tick();
  assert.equal(me.ammo,ammo);
  assert.ok(me.reload>m.time);
  while(me.reload) m.tick();
  assert.equal(me.ammo,30);
  assert.ok(!ground.clear(ground.left,ground.top,1));
  assert.ok(!ground.line({x:512,y:519},{x:530,y:519}));
});

test('a downed partner needs three seconds of aid and prevents extraction', () => {
  const m=new Match(ground);
  m.walkers=[];
  const [a,b]=m.players;
  Object.assign(a,m.gate);
  Object.assign(b,m.gate,{hp:0});
  for(let i=0;i<3000/STEP-1;i++) { m.input(0,input({aid:true})); m.tick(); }
  assert.equal(m.progress,0);
  assert.equal(b.hp,0);
  m.tick();
  assert.equal(b.hp,40);
  assert.equal(m.progress,STEP);
  b.y+=10;
  m.tick();
  assert.equal(m.progress,0);
  m.leave(1);
  m.tick();
  assert.equal(m.progress,STEP);
  assert.equal(m.input(1,input()),false);
});

test('no input leads to an overrun, and the server enforces the clock', () => {
  const m=new Match(ground);
  for(let i=0;i<600 && !m.result;i++) m.tick();
  assert.equal(m.result,'overrun');
  const late=new Match(ground);
  late.time=DURATION-STEP;
  late.tick();
  assert.equal(late.result,'timeout');
  assert.equal(late.snapshot().left,0);
});
