'use strict';
const assert=require('node:assert/strict');
const test=require('node:test');
const Net=require('../../apps/player/netcode.js');

const packet=(frames,more={})=>({type:'controls',life:7,seen:0,stamp:frames.at(-1)[1],frames,...more});
const row=(seq,at,forward=0,mask=0)=>[seq,at,forward,0,1000,0,mask,-1,0,-1];

test('client and authority preserve short presses and releases across frame and tick phases',()=>{
  for(const fps of [30,60,120])for(const duration of [20,35,50,80]) {
    const log=new Net.InputLog(),server=new Net.Timeline();
    let time=0,nextFrame=0,nextSend=0,held=0,presses=0,releases=0,moving=0;
    let last=0,frames=0;
    const tick=()=>{
      let slices=0;
      server.step(time,7,(_,input)=>{
        slices++;
        const forward=input[2];
        if(forward!==last)forward ? presses++ : releases++;
        if(forward)moving++;
        last=forward;
      });
      assert.equal(slices,10);
      log.retire(server.checkpoint().ack);
      time+=50;
    };
    function pump(until) {
      while(Math.min(nextFrame,nextSend,time+50)<until) {
        if(time+50<=Math.min(nextFrame,nextSend))tick();
        else if(nextFrame<nextSend){nextFrame=++frames*1000/fps;}
        else {
          log.capture(nextSend,held,0,10,0,0);
          assert.ok(log.flush(nextSend,{time},7,msg=>{
            assert.ok(Buffer.byteLength(JSON.stringify(msg))<=512);
            return server.receive(msg,time,7,nextSend-time);
          }));
          nextSend+=20;
        }
      }
    }
    for(let n=0;n<1000;n++) {
      const start=100.25+n*251;
      pump(start);
      held=1;
      log.capture(start,held,0,10,0,0);
      pump(start+duration);
      held=0;
      log.capture(start+duration,held,0,10,0,0);
    }
    pump(251200);
    assert.deepEqual([presses,releases],[1000,1000],fps+' fps / '+duration+' ms');
    assert.equal(server.rejected,0);
    assert.ok(moving>0);
  }
});

test('one tick can contain a seven-slice tap and a flick after a shot',()=>{
  const controls=new Net.Timeline();
  const down=row(1,100,1,Net.FIRE|Net.JUMP),up=row(2,107);
  up[4]=9000;
  assert.ok(controls.receive(packet([down,up]),0,7,35));
  assert.equal(controls.checkpoint().ack,0);
  const axes=[],jumps=[];
  const input=controls.step(0,7,(i,r,action)=>{
    axes.push(r[2]);
    if(action&Net.JUMP)jumps.push(i);
  });
  assert.deepEqual(axes,[1,1,1,1,1,1,1,0,0,0]);
  assert.deepEqual(jumps,[0]);
  assert.equal(input.trigger,1);
  assert.equal(input.yaw,10);
  assert.equal(controls.checkpoint().held[4],9000);
  assert.equal(controls.checkpoint().ack,2);
  assert.ok(controls.receive(packet([down,up]),50,7,35));
  assert.equal(controls.step(50,7,()=>{}).buttons,0);
});

test('stale life, silence and cancellation neutralize controls without replay',()=>{
  const controls=new Net.Timeline();
  const forward=row(1,200,1,Net.FIRE);
  assert.ok(controls.receive(packet([forward]),0,7));
  assert.equal(controls.step(0,7,()=>{}).buttons,Net.FIRE);
  assert.equal(controls.step(200,7,(_,r)=>assert.equal(r[2],0)).buttons,0);
  assert.ok(controls.receive(packet([row(2,240,1,Net.FIRE)]),200,8));
  assert.equal(controls.step(200,8,()=>{}).buttons,0);
  assert.equal(controls.rejected,1);
  assert.ok(controls.receive(packet([row(3,250,1,Net.FIRE)]),250,7));
  assert.ok(controls.receive(packet([row(6,251)],{reset:true}),250,7));
  assert.equal(controls.step(250,7,()=>{}).buttons,0);
  assert.equal(controls.checkpoint().ack,6);
});

test('commands cannot supply outcomes, extra simulation or unbounded history',()=>{
  const controls=new Net.Timeline();
  for(const bad of [packet([row(1,1)],{frames:[null]}),packet([row(1,1)],{hp:900}),
      packet([row(1,1,2)]),packet([row(1,1,1)],{reset:true}),packet([row(1,1)],{seen:50}),
      packet([row(1,1),row(2,0)]),packet([row(1,1,0,512)]),packet([row(2,1)]),
      packet(Array.from({length:6},(_,i)=>row(1+i,i)))])assert.equal(controls.receive(bad,0,7),false);
  let steps=0;
  for(let i=0;i<12;i++)assert.ok(controls.receive(packet([row(i+1,100+i,1)]),0,7));
  controls.step(0,7,()=>steps++);
  assert.equal(steps,10);
  assert.equal(controls.checkpoint().ack,10);
});

test('a stale stream stays neutral until a fresh reset and cannot replay queued fire',()=>{
  const timeline=new Net.Timeline();
  assert.ok(timeline.receive(packet([row(1,202,1,Net.FIRE)]),0,7));
  timeline.step(0,7,()=>{});
  timeline.step(200,7,()=>{});
  assert.ok(timeline.checkpoint().resync);
  assert.ok(timeline.receive(packet([row(2,240,1,Net.FIRE)]),200,7));
  assert.equal(timeline.step(200,7,()=>{}).buttons,0);
  assert.ok(timeline.receive(packet([row(3,250)],{reset:true,seen:250}),250,7));
  timeline.step(250,7,()=>{});
  assert.equal(timeline.checkpoint().resync,false);
  assert.equal(timeline.checkpoint().ack,3);
});

test('two clicks in the same slice retain the earlier aim and explicitly retire the extra trigger',()=>{
  const server=new Net.Timeline();
  const flick=row(3,200,0,Net.FIRE);
  flick[4]=4500;
  assert.ok(server.receive(packet([row(1,200,0,Net.FIRE),row(2,200),flick]),0,7));
  const cmd=server.step(0,7,()=>{});
  assert.equal(cmd.trigger,1);
  assert.equal(cmd.yaw,10);
  assert.deepEqual(cmd.rejectedTriggers,[3]);
  assert.equal(server.checkpoint().ack,3);
});

test('a rejected reset retries even while newer heartbeats are in flight',()=>{
  const log=new Net.InputLog();
  for(let i=0;i<4;i++) {
    log.capture(i*20,0,0,0,0,0);
    log.flush(i*20,{time:50},1,Net.validPacket);
  }
  assert.equal(log.needsReset({ack:2,resync:true}),true);
  log.reset();
  log.capture(80,0,0,0,0,0);
  assert.ok(log.flush(80,{time:100},1,Net.validPacket));
  assert.equal(log.needsReset({ack:3,resync:true}),false);
  assert.equal(log.needsReset({ack:5,resync:true}),true);
});
