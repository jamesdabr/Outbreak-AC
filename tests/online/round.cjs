// Exercise Quick Play through the production proxy. The engine tests advance
// the entire round without making CI wait fifteen minutes of wall time.
'use strict';

const assert = require('node:assert/strict');
const {WebSocket} = require('../../web/transport/vendor/ws-8.21.0');
const {origin}=new URL(process.argv[2] || 'http://127.0.0.1:10000/');
const url=origin.replace(/^http/,'ws')+'/online/v1';
const rooms=Number(process.argv[3] || 1);
assert.ok(Number.isInteger(rooms) && rooms>=1 && rooms<=3);
const timeout=setTimeout(()=>{ throw Error('Timed out joining Blackwood'); },45000);

function survivor(name,mode) {
  return new Promise((resolve,reject)=>{
    const ws=new WebSocket(url,{origin});
    let slot,pair,start,previous=-1;
    ws.on('error',reject);
    ws.on('close',()=>reject(Error('Match closed unexpectedly')));
    ws.on('open',()=>ws.send(JSON.stringify({type:'quick',name,mode})));
    ws.on('message',data=>{
      const msg=JSON.parse(data);
      if(msg.type==='waiting') return;
      if(msg.type==='load') {
        slot=msg.slot;
        assert.equal(msg.names[slot],name);
        assert.equal(msg.mode,mode);
        pair=msg.names.join('/');
        ws.send(JSON.stringify({type:'ready'}));
        return;
      }
      assert.equal(msg.type,'state',msg.reason);
      assert.ok(msg.time>previous);
      previous=msg.time;
      assert.equal(msg.time+msg.left,900000);
      assert.equal(msg.players.length,mode==='rogues'?32:16);
      const p=msg.players[slot];
      if(!start) {
        start=p;
        assert.equal(msg.me.name,'Knife');
        assert.equal(msg.me.known,0);
      }
      if(msg.time>=8000) {
        assert.ok(p.shot && Math.hypot(p.x-start.x,p.y-start.y)>1);
        return resolve({pair,slot,ws});
      }
      ws.send(JSON.stringify({type:'input',forward:Number(msg.time<1100),right:0,
        yaw:start.yaw,pitch:0,fire:true}));
    });
  });
}

const clients=Array.from({length:rooms*2},(_,i)=>survivor('Test'+i,i%4>=2?'rogues':'squads'));
Promise.all(clients).then(results=>{
  for(const {ws} of results) ws.close();
  const matches=new Set(results.map(r=>r.pair));
  assert.equal(matches.size,rooms);
  assert.equal(results.filter(r=>r.slot===1).length,rooms);
  clearTimeout(timeout);
  console.log('PASS Blackwood Quick Play through the player proxy in',rooms,'room(s)');
}).catch(error=>{ console.error(error); process.exit(1); });
