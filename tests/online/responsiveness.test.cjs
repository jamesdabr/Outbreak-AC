'use strict';
const test=require('node:test');
const assert=require('node:assert/strict');
const Net=require('../../apps/player/netcode.js');
const {Track,Weapon}=require('../../apps/player/presentation.js');
const {Match,STEP}=require('../../services/match/game.cjs');

test('a timer wakeup on a 5 ms boundary never sends a future sample',()=>{
  const log=new Net.InputLog();
  log.capture(100,0,0,100,-92,0);
  log.flush(99.98,{time:50},1,()=>assert.fail('sampled before the event'));
  assert.ok(log.flush(100,{time:50},1,m=>Net.validPacket(m)));
  for(let i=0;i<5;i++)log.capture(120,1,-1,-359.99,89.99,511,3,-1,31);
  assert.ok(log.flush(121,{time:720000,echo:2147483647},2147483647,m=>{
    assert.ok(Buffer.byteLength(JSON.stringify(m))<=512);
    return Net.validPacket(m);
  }));
});

test('presentation interpolates through north, bounds extrapolation and resets on reuse',()=>{
  const track=new Track(),pose=new Float32Array(5);
  track.add(100,2,2,0,355,1);
  track.add(150,3,2,0,5,1);
  track.draw(125,pose,0);
  assert.deepEqual(Array.from(pose),[0,2.5,2,0,360]);
  track.draw(500,pose,0);
  assert.ok(Math.abs(pose[1]-4.6)<1e-5);
  track.add(200,1,2,0,10,2);
  track.draw(170,pose,0);
  assert.equal(pose[1],1);
  track.add(250,129,2,0,80,2);
  track.draw(210,pose,0);
  assert.equal(pose[1],129);
});

test('a shot cues once across late acknowledgement, held fire, last round and rejection',()=>{
  const cues=[],gun=new Weapon((...args)=>cues.push(args));
  const self={gun:6,sequence:4,life:0};
  const me={ready:true,ammo:3,delay:100,wait:0,through:100,ack:5,held:Net.neutral(),decisions:[]};
  gun.update(self,me);
  gun.press(7,102,false);
  assert.equal(gun.ammo,2);
  assert.equal(gun.impulse(102,100),1);
  gun.update(self,{...me,through:110});
  assert.equal(gun.ammo,2);
  gun.pending.length=0; // focus lost between the trigger and acknowledgement
  gun.update(self,{...me,through:120,ack:7,wait:50,ammo:2,decisions:[[100,4,7,1,6,1]]});
  assert.equal(cues.length,1);
  gun.tryShot(129);
  assert.equal(cues.length,1);
  gun.tryShot(130);
  gun.tryShot(131);
  assert.equal(cues.length,2);
  gun.update(self,{...me,through:140,ack:7,ammo:1,decisions:[[200,4,7,2,6,2]]});
  gun.tryShot(170);
  assert.equal(gun.ammo,0);
  gun.tryShot(200);
  assert.equal(cues.length,3);
  gun.update(self,{...me,through:210,ack:9,ammo:1,decisions:[]});
  gun.press(10,220,false);
  gun.update(self,{...me,through:230,ack:10,ammo:1,decisions:[[250,4,10,0]]});
  assert.equal(gun.ammo,1);
  assert.equal(gun.impulse(220,210),0);
  gun.update(self,{...me,ready:false,through:240});
  gun.press(11,250,false);
  assert.equal(cues.length,4);
});

function controls(game,id) {
  let sequence=0;
  return (forward=0,yaw=0,buttons=0,slot=-1,right=0)=>{
    const time=game.time,at=time/Net.MS+1000;
    const msg={type:'controls',life:game.world.players[id].sequence,seen:time,stamp:at,
      frames:[[++sequence,at,forward,right,Math.round(yaw*100),0,buttons,slot,0,-1]]};
    assert.ok(game.input(id,msg));
    return sequence;
  };
}

for(const mode of ['squads','rogues'])test(mode+' supports ordered input, private checkpoints and 2–16 human seats',async()=>{
  for(const humans of [2,4,8,16]) {
    const game=await Match.create(mode,{version:2,humans});
    const id=humans-1,owner=game.snapshot(id),self=owner.players[id];
    assert.equal(owner.players.length,mode==='squads'?16:32);
    assert.equal(owner.players.filter(p=>p.connected).length,humans);
    assert.equal(owner.players.filter(p=>p.team===self.team).length,mode==='squads'?4:1);
    assert.equal(new Set(game.world.players.slice(0,humans).map(p=>p.x+','+p.y)).size,humans);
    assert.equal(owner.me.motion.length,21);
    assert.equal(owner.me.revision,2);
    assert.equal(owner.personal,undefined);
    assert.ok(owner.players.every(p=>!p.motion && !p.bodies && p.ammo===undefined));
    assert.ok(owner.players.some(p=>p.x===undefined));
    assert.ok(game.input(id,{type:'controls',life:self.sequence,seen:50,stamp:107,
      frames:[[1,100,1,0,0,0,1,-1,0,-1],[2,107,0,0,6000,0,0,-1,0,-1]]},35));
    game.tick();
    const after=game.snapshot(id);
    assert.equal(after.me.ack,2);
    assert.equal(after.me.through,110);
    assert.equal(after.me.held[4],6000);
    assert.equal(after.players[id].yaw,0,'click uses original aim');
    assert.ok(after.me.motion[1]<owner.me.motion[1]);
    assert.deepEqual(after.me.decisions,[[50,self.sequence,1,1,0,1]]);
    assert.deepEqual(game.snapshot(0).me.decisions,[]);
    assert.deepEqual(after.impacts,[]);
    game.sent();
    assert.deepEqual(game.snapshot(id).me.decisions,[]);
    game.tick(true);
    assert.equal(game.world.infected.length,0);
    game.tick();
    assert.ok(game.snapshot(id).me.motion);
    game.leave(id);
    game.tick();
    assert.equal(game.snapshot(0).players[id].connected,false);
  }
});

test('real pistol miss consumes ammo, kicks once and rejects a reload shot',async t=>{
  t.mock.method(Date,'now',()=>1760003000000);
  const game=await Match.create('squads',{version:2});
  const send=controls(game,1);
  let atDoor=false;
  for(let n=0;n<16000/STEP && game.world.players[1].first<0;n++) {
    const p=game.world.players[1];
    if(Math.abs(p.x-104)<2)atDoor=true;
    const x=104,y=atDoor?161:142;
    send(+(Math.hypot(p.x-x,p.y-y)>.8),Math.atan2(x-p.x,p.y-y)*180/Math.PI,Net.USE);
    game.tick();
    game.sent();
  }
  assert.equal(game.world.players[1].first,1);
  const trigger=send(0,0,Net.FIRE,0);
  game.tick();
  const shot=game.snapshot(1);
  assert.equal(shot.me.ammo,19);
  assert.ok(shot.me.motion[18]>0);
  assert.equal(shot.me.accepted[2],trigger);
  assert.equal(shot.me.decisions.length,1);
  assert.equal(shot.impacts.filter(e=>e[10]===1).length,0);
  assert.equal(game.snapshot(0).shots.filter(e=>e[1]===1).length,1);
  game.sent();
  send(0,0,Net.RELOAD);
  game.tick();
  assert.ok(game.snapshot(1).me.recoil>0);
  const rejected=send(0,0,Net.FIRE);
  game.tick();
  const reload=game.snapshot(1).me;
  assert.equal(reload.ready,false);
  assert.deepEqual(reload.decisions.map(e=>e.slice(2)),[[rejected,0]]);
  assert.equal(reload.ammo,19);
  for(let i=0;i<40;i++) {send();game.tick();}
  assert.equal(game.snapshot(1).me.ammo,20);
});
