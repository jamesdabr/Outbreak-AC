// Local WebSockets and real room workers, without the graphics workload.
// Run with OUTBREAK_ENGINE set to the matching WebAssembly engine bundle.
'use strict';
const assert=require('node:assert/strict');
const {once}=require('node:events');
const {setTimeout:delay}=require('node:timers/promises');
const {WebSocket}=require('../../web/transport/vendor/ws-8.21.0');
const {createServer}=require('../../services/match/server.cjs');
const {link}=require('./link.cjs');
const Net=require('../../apps/player/netcode.js');

async function run() {
  const {server,stop}=createServer();
  server.listen(0,'127.0.0.1');
  await once(server,'listening');
  const base='http://127.0.0.1:'+server.address().port;
  const active=new Set();
  async function createRoom(mode,humans,rtt) {
    const relay=await link(base,rtt);
    const players=[];
    let invite,failure;
    const session={
      close() {
        for(const p of players) {clearInterval(p.timer);p.ws.close();}
        relay.close();
        active.delete(session);
      },
      reset() {
        for(const p of players) {p.rejections=p.state.me.rejected;p.skips=p.state.net.skipped;p.samples=[];p.sent.clear();p.echoes=[];p.received=0;p.maxGap=0;p.bytes=0;}
      },
      async measure(label,ms) {
        session.reset();
        const started=performance.now(),before=process.cpuUsage();
        await delay(ms);
        if(failure)throw failure;
        const elapsed=performance.now()-started;
        const sorted=players.flatMap(p=>p.samples).sort((a,b)=>a-b);
        const echoes=players.flatMap(p=>p.echoes).sort((a,b)=>a-b);
        const at=(values,f)=>Math.round(values[Math.ceil(f*values.length)-1]);
        assert.ok(sorted.length>humans*ms/100 && echoes.length>0,'not enough acknowledgements');
        const cpu=process.cpuUsage(before);
        const row={label,mode,humans,rtt:typeof rtt==='function'?'variable':rtt,
          rssMiB:Math.round(process.memoryUsage.rss()/1048576),cpuMs:Math.round((cpu.user+cpu.system)/1000),
          samples:sorted.length,p50:at(sorted,.5),p95:at(sorted,.95),
          p99:at(sorted,.99),echoMedian:at(echoes,.5),maxGap:Math.max(...players.map(p=>p.maxGap)),
          rejected:players.reduce((n,p)=>n+p.state.me.rejected-p.rejections,0),
          skipped:players.reduce((n,p)=>n+p.state.net.skipped-p.skips,0),
          bytesPerSecond:Math.round(players.reduce((n,p)=>n+p.bytes,0)*1000/elapsed/humans)};
        console.log(JSON.stringify(row));
        return row;
      }
    };
    active.add(session);
    const waitFor=async fn=>{
      for(let i=0;i<1500;i++) {
        if(failure)throw failure;
        if(fn())return;
        await delay(10);
      }
      throw Error('room timeout');
    };
    for(let i=0;i<humans;i++) {
      const ws=new WebSocket(relay.url,{origin:base});
      const p={ws,log:new Net.InputLog(),sent:new Map(),samples:[],echoes:[],maxGap:0,bytes:0};
      players.push(p);
      const send=m=>ws.send(JSON.stringify(m));
      ws.on('error',e=>failure=e);
      ws.on('message',data=>{
        const m=JSON.parse(data);
        if(m.type==='error'||m.type==='end') {failure=Error(m.reason);return;}
        if(m.type==='waiting') {
          if(!i) {
            invite=m.invite;
            if(m.names.length===humans && m.ready.every(Boolean) && !p.locked) {
              p.locked=true;
              send({type:'start'});
            }
          } else if(!p.marked) {
            p.marked=true;
            send({type:'mark',ready:true});
          }
        }
        if(m.type==='load')send({type:'ready'});
        if(m.type==='state') {
          const now=performance.now();
          if(!p.state)send({type:'painted'});
          p.state=m;
          p.bytes+=data.length;
          if(p.received)p.maxGap=Math.max(p.maxGap,Math.round(now-p.received));
          p.received=now;
          if(m.net.rtt!==undefined)p.echoes.push(m.net.rtt);
          p.log.retire(m.me.ack);
          for(const [seq,time] of p.sent)if(seq<=m.me.ack) {
            p.samples.push(now-time);p.sent.delete(seq);
          }
        }
        if(m.type==='go') {
          const start=performance.now();
          const tick=()=>{
            if(ws.readyState!==WebSocket.OPEN)return;
            const now=performance.now();
            if(now-p.log.lastSend<20)return;
            const self=p.state.players[i];
            if(p.log.needsReset(p.state.me))p.log.reset();
            const paused=now-p.received>350 || p.state.me.resync;
            const forward=p.log.neutralize || paused ? 0 : Math.floor((now-start)/700)%2;
            const row=p.log.capture(now,forward,0,0,0,forward);
            if(!row) {p.log.reset();return;}
            const ok=p.log.flush(now,p.state,self.sequence,msg=>{
              p.sent.set(row[0],now);
              send(msg);
              return true;
            });
            if(ok===false)p.log.reset();
          };
          tick();
          p.timer=setInterval(tick,21);
        }
      });
      await once(ws,'open');
      send({type:i?'join':'create',version:2,mode,code:invite});
      if(!i)await waitFor(()=>invite);
    }
    await waitFor(()=>players.every(p=>p.timer && p.state.time>=500));
    return session;
  }
  try {
    for(const rtt of [0,40,150]) {
      const pair=await createRoom('squads',2,rtt);
      await pair.measure('stable',4000);
      pair.close();
      await delay(300);
    }
    const pair=await createRoom('squads',2,80);
    const baseRoom=await pair.measure('solo room',8500);
    const crowded=await createRoom('rogues',16,80);
    const [contended]=await Promise.all([pair.measure('sibling active',19000),crowded.measure('crowded',19000)]);
    console.log('Sibling p95 difference',contended.p95-baseRoom.p95,'ms');
    assert.ok(contended.p95-baseRoom.p95<100,'serious cross-room starvation');
    pair.close();
    crowded.close();
    await delay(350);
    // A throughput ceiling below the early full-state rate must produce
    // bounded skips, then return to fresh checkpoints without a reconnect.
    let throttled=true;
    const degraded=await createRoom('squads',2,downstream=>({
      latency:40+25*Math.sin(performance.now()/155),
      rate:downstream && throttled?46000:0
    }));
    const slow=await degraded.measure('jitter and bandwidth cap',5000);
    assert.ok(slow.skipped>0);
    throttled=false;
    await delay(1500);
    const recovered=await degraded.measure('jitter after recovery',4000);
    assert.equal(recovered.rejected,0,'controls did not recover after the link cleared');
    assert.ok(recovered.p95<300,'the state backlog did not clear');
  } finally {
    for(const room of active)room.close();
    stop();
  }
}
run().catch(e=>{console.error(e);process.exitCode=1;});
