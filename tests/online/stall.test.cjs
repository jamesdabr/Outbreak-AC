'use strict';
const test=require('node:test');
const assert=require('node:assert/strict');
const {Worker}=require('node:worker_threads');
const {once}=require('node:events');

test('a stalled worker drops queued fire and recovers on a fresh baseline',{timeout:10000},async t=>{
  // Only this test worker can be paused. The gateway exposes no debug command.
  const worker=new Worker(`
    const {parentPort}=require('node:worker_threads');
    const {Match}=require(${JSON.stringify(require.resolve('../../services/match/game.cjs'))});
    const tick=Match.prototype.tick;
    Match.prototype.tick=function(defer) {
      if(this.time===100) {
        parentPort.postMessage({type:'paused'});
        Atomics.wait(new Int32Array(new SharedArrayBuffer(4)),0,0,450);
      }
      return tick.call(this,defer);
    };
    require(${JSON.stringify(require.resolve('../../services/match/worker.cjs'))});
  `,{eval:true,workerData:{version:2,mode:'squads',humans:2}});
  t.after(()=>worker.terminate());
  let first,paused=false,reset=false,after;
  function input(seq,stamp,seen,fire) {
    const msg={type:'controls',stamp,seen,life:first.players[0].sequence,
      frames:[[seq,stamp,0,0,0,0,+fire,-1,0,-1]]};
    if(!fire)msg.reset=true;
    worker.postMessage({type:'input',id:0,sent:performance.now(),msg});
  }
  while(!after) {
    const [m]=await once(worker,'message');
    assert.notEqual(m.type,'reject');
    if(m.type==='paused') {
      paused=true;
      input(1,100,100,true);
    }
    if(m.type!=='view')continue;
    worker.postMessage({type:'written',id:m.id});
    if(m.id)continue;
    const frame=JSON.parse(m.data);
    if(!first) {
      first=frame;
      worker.postMessage({type:'start'});
    }
    if(!paused)continue;
    assert.equal(frame.players[0].shot,0);
    assert.equal(frame.me.decisions.length,0);
    if(frame.time>=650 && frame.me.resync && !reset) {
      input(2,1000,frame.time,false);
      reset=true;
    }
    if(frame.me.ack===2 && !frame.me.resync)after=frame;
  }
  assert.ok(after.net.skipped>0);
  assert.equal(after.me.rejected,1);
  assert.equal(after.me.held[6],0);
});
