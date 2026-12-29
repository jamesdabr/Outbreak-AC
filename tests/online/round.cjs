// Run against an isolated player URL. Optional second argument is the number of concurrent rooms.
'use strict';

const assert = require('node:assert/strict');
const {WebSocket} = require('../../web/transport/vendor/ws-8.21.0');
const {origin}=new URL(process.argv[2] || 'http://127.0.0.1:10000/');
const url=origin.replace(/^http/,'ws')+'/online/v1';
const rooms=Number(process.argv[3] || 1);
assert.ok(Number.isInteger(rooms) && rooms>=1 && rooms<=8);
const timeout=setTimeout(()=>{ throw Error('Timed out waiting for extraction'); },45000);

function survivor(name) {
  return new Promise((resolve,reject)=>{
    const ws=new WebSocket(url,{origin});
    let slot,pair,previous=-1;
    ws.on('error',reject);
    ws.on('close',()=>reject(Error('Closed without result')));
    ws.on('open',()=>ws.send(JSON.stringify({type:'quick',name})));
    ws.on('message',data=>{
      const msg=JSON.parse(data);
      if(msg.type==='waiting') return;
      if(msg.type==='load') {
        slot=msg.slot;
        assert.equal(msg.names[slot],name);
        pair=msg.names.join('/');
        ws.send(JSON.stringify({type:'ready'}));
        return;
      }
      assert.equal(msg.type,'state',msg.reason);
      assert.ok(msg.time>previous);
      previous=msg.time;
      if(msg.result) return resolve({pair,slot,msg});
      const p=msg.players[slot];
      ws.send(JSON.stringify({type:'input',forward:Number(p.y>457),right:0,
        yaw:0,pitch:0,fire:true,reload:false,aid:false}));
    });
  });
}

// Pairing order depends on which sockets arrive first.
const clients=Array.from({length:rooms*2},(_,i)=>survivor('Test'+i));
Promise.all(clients).then(results=>{
  const matches=new Map();
  for(const {pair,slot,msg} of results) {
    if(!matches.has(pair)) matches.set(pair,[]);
    matches.get(pair)[slot]=msg;
  }
  assert.equal(matches.size,rooms);
  for(const [a,b] of matches.values()) {
    assert.deepEqual(a,b);
    assert.equal(a.result,'extracted');
    for(const p of a.players) assert.ok(p.kills>0 && p.hp>0);
  }
  clearTimeout(timeout);
  console.log('PASS Quick Play and shared extraction through the player proxy in',rooms,'room(s)');
}).catch(error=>{ console.error(error); process.exit(1); });
