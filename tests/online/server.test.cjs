'use strict';

const test = require('node:test');
const assert = require('node:assert/strict');
const {once} = require('node:events');
const {WebSocket} = require('../../web/transport/vendor/ws-8.21.0');
const {createServer, PATH} = require('../../services/match/server.cjs');
const Outfit = require('../../apps/player/outfit.js');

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

test('versioned rooms keep waiting capacity separate and lock a reusable 16-seat invite',async t=>{
  const {connect}=await service(t,1);
  const custom=Outfit.encode({...Outfit.base,hood:'No hood',tone:'Amber',finish:'Ice'});
  const host=await connect('create',{version:2,mode:'rogues',outfit:custom});
  const {invite,max}=await host.next('waiting');
  assert.equal(max,16);
  const incompatible=await connect('join',{code:invite});
  assert.match((await incompatible.next('error')).reason,/versions/);
  const party=[host];
  for(let i=1;i<16;i++) {
    const guest=await connect('join',{version:2,code:invite,outfit:i===1?'invalid':undefined});
    party.push(guest);
    const rosters=await Promise.all(party.map(p=>p.next('waiting')));
    assert.equal(rosters.at(-1).slot,i);
    assert.equal(rosters[0].names.length,i+1);
    assert.equal(rosters[0].ready[i],false);
    guest.send({type:'mark',ready:true});
    await Promise.all(party.map(p=>p.next('waiting')));
  }
  const extra=await connect('join',{version:2,code:invite});
  assert.match((await extra.next('error')).reason,/full/);
  host.send({type:'start'});
  host.send({type:'start'});
  const locked=await Promise.all(party.map(p=>p.next('load')));
  assert.equal(locked[15].names.length,16);
  for(const msg of locked)assert.deepEqual(msg.outfits,[custom,...Array(15).fill(Outfit.encode(Outfit.base))]);
  const other=await connect('create',{version:2});
  const friend=await connect('join',{version:2,code:(await other.next('waiting')).invite});
  await other.next('waiting');
  await friend.next('waiting');
  friend.send({type:'mark',ready:true});
  await other.next('waiting');
  other.send({type:'start'});
  assert.match((await other.next('waiting')).reason,/busy/);
  for(const p of [...party,friend,other])p.socket.close();
});

test('the first frame barrier holds the clock and a slow peer can recover a full v2 view',async t=>{
  const {connect}=await service(t);
  const a=await connect('quick',{version:2});
  await a.next('waiting');
  const b=await connect('quick',{version:2});
  await Promise.all([a,b].map(p=>p.next('load')));
  const pair=[a,b];
  for(const p of pair) {
    p.send({type:'ready'});
    await Promise.all(pair.map(q=>q.next('stage')));
  }
  const start=await Promise.all(pair.map(q=>q.next('state')));
  assert.equal(start[1].time,50);
  a.send({type:'painted'});
  await Promise.all(pair.map(q=>q.next('stage')));
  await new Promise(resolve=>setTimeout(resolve,175));
  assert.equal(a.queue.length+b.queue.length,0);
  b.send({type:'painted'});
  await Promise.all(pair.map(q=>q.next('stage')));
  await Promise.all(pair.map(q=>q.next('countdown')));
  await new Promise(resolve=>setTimeout(resolve,3100));
  await Promise.all(pair.map(q=>q.next('go')));
  let id=0,frame;
  do {
    frame=await a.next('state');
    const row=[++id,1000+frame.time/5,1,0,400,0,+(frame.time>=400),-1,0,-1];
    a.send({type:'controls',life:frame.players[0].sequence,seen:frame.time,
      frames:[row],stamp:row[1],echo:frame.echo});
  } while(frame.time<900);
  assert.ok(frame.me.ack>0 && frame.players[0].shot);
  let slow;
  do {slow=await b.next('state');}while(!slow.net.skipped);
  assert.ok(slow.me.motion.length===21);
  assert.ok(slow.items.length>0);
  assert.ok(slow.shots.some(s=>s[1]===0));
  assert.equal(slow.personal,undefined);
  const current=await b.next('state');
  b.send({type:'controls',life:current.players[1].sequence,seen:current.time,echo:current.echo,
    stamp:5000,frames:[[1,5000,0,0,0,0,0,-1,0,-1]],reset:true});
  let resumed;
  do {resumed=await b.next('state');}while(!resumed.me.ack && resumed.time<2500);
  assert.equal(resumed.me.ack,1);
  a.socket.close();
  b.socket.close();
});
