// Complete a round against a running Caddy + match service with two WebSocket clients.
'use strict';

const assert = require('node:assert/strict');
const {WebSocket} = require('../../web/transport/vendor/ws-8.21.0');
const {origin}=new URL(process.argv[2] || 'http://127.0.0.1:10000/');
const url=origin.replace(/^http/,'ws')+'/online/v1';
const timeout=setTimeout(()=>{ throw Error('Timed out waiting for extraction'); },45000);

function survivor() {
  return new Promise((resolve,reject)=>{
    const ws=new WebSocket(url,{origin});
    let slot,previous=-1;
    ws.on('error',reject);
    ws.on('close',()=>reject(Error('Closed without result')));
    ws.on('open',()=>ws.send(JSON.stringify({type:'quick'})));
    ws.on('message',data=>{
      const msg=JSON.parse(data);
      if(msg.type==='waiting') return;
      if(msg.type==='load') {
        slot=msg.slot;
        ws.send(JSON.stringify({type:'ready'}));
        return;
      }
      assert.equal(msg.type,'state',msg.reason);
      assert.ok(msg.time>previous);
      previous=msg.time;
      if(msg.result) return resolve(msg);
      const p=msg.players[slot];
      ws.send(JSON.stringify({type:'input',forward:Number(p.y>457),right:0,
        yaw:0,pitch:0,fire:true,reload:false,aid:false}));
    });
  });
}

Promise.all([survivor(),survivor()]).then(([a,b])=>{
  assert.deepEqual(a,b);
  assert.equal(a.result,'extracted');
  for(const p of a.players) assert.ok(p.kills>0 && p.hp>0);
  clearTimeout(timeout);
  console.log('PASS Quick Play and shared extraction through the player proxy');
}).catch(error=>{ console.error(error); process.exit(1); });
