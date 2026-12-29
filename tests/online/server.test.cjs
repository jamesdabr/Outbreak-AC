'use strict';

const test = require('node:test');
const assert = require('node:assert/strict');
const {once} = require('node:events');
const {WebSocket} = require('../../web/transport/vendor/ws-8.21.0');
const {createServer, PATH} = require('../../services/match/server.cjs');

async function service(t, limit) {
  const {server,stop}=createServer(limit);
  t.after(stop);
  server.listen(0,'127.0.0.1');
  await once(server,'listening');
  const host='127.0.0.1:'+server.address().port;
  const origin='http://'+host, url='ws://'+host+PATH;
  async function connect(type, extra={}) {
    const socket=new WebSocket(url,{origin});
    const queue=[];
    socket.on('message',data=>queue.push(JSON.parse(data.toString())));
    await once(socket,'open');
    const send=msg=>socket.send(JSON.stringify(msg));
    send({type,...extra});
    async function next(type) {
      if(!queue.length) await once(socket,'message',{signal:AbortSignal.timeout(3000)});
      const msg=queue.shift();
      assert.equal(msg.type,type,JSON.stringify(msg));
      return msg;
    }
    return {socket,send,next,queue};
  }
  return {origin,url,connect};
}

test('service readiness and WebSocket origin policy',async t=>{
  const {origin,url}=await service(t);
  const response=await fetch(origin+PATH+'/status',{method:'HEAD'});
  assert.equal(response.status,200);
  assert.equal(response.headers.get('X-Outbreak-Match'),'1');
  assert.equal((await fetch(origin+'/healthz')).status,200);
  assert.equal((await fetch(origin+'/')).status,404);
  for(const bad of ['http://other.invalid',undefined]) {
    const ws=new WebSocket(url,{origin:bad});
    const [error]=await once(ws,'error');
    assert.match(error.message,/403/);
  }
});

test('invite isolation, capacity, ready barrier, shared combat and creator departure',async t=>{
  const {connect}=await service(t,2);
  const a=await connect('create',{name:'Alice'});
  const {invite}=await a.next('waiting');
  assert.match(invite,/^[\w-]{24}$/);
  const q=await connect('quick');
  assert.equal((await q.next('waiting')).invite,null);
  const busy=await connect('create');
  assert.match((await busy.next('error')).reason,/busy/);
  const b=await connect('join',{code:invite,name:'Bob'});
  assert.deepEqual(await a.next('load'),{type:'load',slot:0,mode:'squads',names:['Alice','Bob']});
  assert.equal((await b.next('load')).slot,1);
  const late=await connect('join',{code:invite});
  assert.match((await late.next('error')).reason,/no longer/);
  a.send({type:'ready'});
  await new Promise(resolve=>setTimeout(resolve,100));
  assert.equal(a.queue.length,0);
  b.send({type:'ready'});
  const initial=await b.next('state');
  assert.deepEqual((await a.next('state')).players[1],initial.players[1]);
  assert.equal(initial.players.length,16);
  assert.equal(initial.time,50);
  b.send({type:'input',forward:1,right:0,yaw:0,pitch:0,fire:true,reload:false,aid:false});
  let frame;
  do {
    frame=await b.next('state');
    assert.deepEqual((await a.next('state')).players[1],frame.players[1]);
    assert.ok(frame.time<2000);
  } while(!frame.players[1].shot);
  assert.ok(frame.players[1].y<initial.players[1].y);
  assert.equal(q.queue.length,0);
  a.socket.close();
  do {
    frame=await b.next('state');
    assert.ok(frame.time<4000);
  } while(frame.players[0].connected);
  assert.equal(frame.result,false);
  assert.ok(frame.players[1].hp);
  b.socket.close();
  q.socket.close();
});

test('Quick Play pairs strangers, rejects client scores, and releases empty rooms',async t=>{
  const {connect}=await service(t,1);
  const a=await connect('quick');
  await a.next('waiting');
  const b=await connect('quick');
  assert.equal((await a.next('load')).slot,0);
  assert.equal((await b.next('load')).slot,1);
  b.socket.close();
  assert.match((await a.next('end')).reason,/left/);
  const c=await connect('quick');
  await c.next('waiting');
  const d=await connect('quick');
  await c.next('load');
  await d.next('load');
  c.send({type:'ready'});
  d.send({type:'ready'});
  await d.next('state');
  d.send({type:'input',hp:9999,kills:99});
  assert.match((await d.next('error')).reason,/Invalid match input/);
  c.socket.close();
});

test('Quick Play separates modes, a private invite follows the creator',async t=>{
  const {connect}=await service(t,3);
  const squad=await connect('quick');
  await squad.next('waiting');
  const rogue=await connect('quick',{mode:'rogues'});
  await rogue.next('waiting');
  const guest=await connect('quick',{mode:'rogues'});
  for(const p of [rogue,guest]) assert.equal((await p.next('load')).mode,'rogues');
  assert.equal(squad.queue.length,0);
  const host=await connect('create',{mode:'rogues'});
  const b=await connect('join',{code:(await host.next('waiting')).invite,mode:'squads'});
  assert.equal((await b.next('load')).mode,'rogues');
  for(const p of [squad,rogue,guest,host,b]) p.socket.close();
});
