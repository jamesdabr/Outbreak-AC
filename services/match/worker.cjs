'use strict';
// One worker owns one engine. Only filtered views leave the worker. The
// gateway grants one outstanding write per peer, independent of other peers.
const {parentPort:port,workerData:options}=require('node:worker_threads');
const {Match,STEP}=require('./game.cjs');
const peers=Array.from({length:options.humans},()=>({
  pending:false,skipped:0,receipts:[],events:[],impacts:[],blasts:[],decisions:[],shots:[],echoes:new Map()
}));
let game,deadline,echo=0,started=false,lastWork=0;
const post=data=>port.postMessage(data);

function publish(skip=false,tickAt=performance.now()) {
  const startedAt=performance.now();
  peers.forEach((peer,id)=>{
    if(!game.stats[id].connected)return;
    // Socket callbacks alone cannot measure buffering in Caddy or TCP.
    // Limit unacknowledged views and occasionally probe a suspended tab.
    const slow=peer.echoes.size>=6 && startedAt-peer.sentAt<250;
    const wait=(peer.pending || slow || skip) && !game.result;
    // Durations are measured on the server's monotonic clock. Carry the
    // latest retired sequence through a skipped state without retaining a log.
    while(peer.receipts.length && peer.receipts[0].seq<=game.timelines[id].retired) {
      const arrival=peer.receipts.shift();
      peer.retired={seq:arrival.seq,queue:arrival.queue,
        wait:Math.max(0,Math.round(tickAt-arrival.at)),decision:startedAt};
    }
    if(wait && !game.events.length && !game.impacts.length && !game.blasts.length &&
       !game.decisions[id].length && !game.shots.length) {peer.skipped++;return;}
    const view=wait?game.eventsFor(id):game.snapshot(id);
    peer.events.push(...view.events);
    peer.blasts.push(...view.blasts);
    if(options.version===2) {
      peer.impacts.push(...view.impacts);
      peer.decisions.push(...game.decisions[id]);
      peer.shots.push(...view.shots);
    }
    if(peer.events.length>512 || peer.decisions.length>128) {
      // Do not silently discard ordered game events on a dead connection.
      post({type:'reject',id,reason:'Connection too slow. Please reconnect.'});
      game.leave(id);
      return;
    }
    for(const list of [peer.impacts,peer.blasts,peer.shots])if(list.length>64)list.splice(0,list.length-64);
    if(wait) {peer.skipped++;return;}
    view.events=peer.events.splice(0);
    view.blasts=peer.blasts.splice(0);
    if(options.version===2) {
      view.me.decisions=peer.decisions.splice(0);
      view.impacts=peer.impacts.splice(0).filter(e=>game.time-e[1]<=350);
      view.shots=peer.shots.splice(0).filter(e=>game.time-e[0]<=350);
      if(started) {
        view.echo=++echo;
        peer.sentAt=performance.now();
        peer.echoes.set(echo,peer.sentAt);
      }
      if(peer.echoes.size>32)peer.echoes.delete(peer.echoes.keys().next().value);
      const record=peer.retired;
      const ack=record && [record.seq,record.queue,record.wait,
        Math.max(0,Math.round(performance.now()-record.decision))];
      peer.retired=null;
      view.net={rtt:peer.rtt,ack,work:lastWork,skipped:peer.skipped,
        late:deadline?Math.max(0,Math.round(startedAt-deadline)):0,received:game.timelines[id].received};
    }
    peer.pending=true;
    post({type:'view',id,data:JSON.stringify(view),final:game.result});
  });
  game.sent();
  if(game.result)post({type:'complete'});
}

function run() {
  const start=performance.now();
  if(start<deadline) { setTimeout(run,Math.max(1,deadline-start)); return; }
  // Never skip physics. Yield after two overdue ticks so new releases and
  // disconnects can be processed before another catch-up batch.
  for(let n=0;n<2 && performance.now()>=deadline;n++) {
    const before=performance.now();
    const catchup=!n && before>=deadline+STEP;
    // After a long pause do not discharge queued trigger edges while
    // catching up. Every peer first needs a fresh neutral baseline.
    if(before-deadline>=200 && game.timelines)
      for(const timeline of game.timelines)timeline.discard(true);
    game.tick(catchup);
    publish(catchup,before);
    lastWork=+(performance.now()-before).toFixed(2);
    if(game.result)return;
    deadline+=STEP;
    if(!catchup)break;
  }
  setTimeout(run,Math.max(1,deadline-performance.now()));
}

port.on('message',({type,id,msg,sent})=>{
  if(type==='start' && !started) {
    started=true;
    deadline=performance.now()+STEP;
    setTimeout(run,STEP);
  } else if(type==='written') peers[id].pending=false;
  else if(type==='leave' && game.stats[id].connected)game.leave(id);
  else if(type==='input') {
    const peer=peers[id], now=performance.now();
    if(peer.echoes.has(msg.echo)) {
      peer.rtt=Math.round(now-peer.echoes.get(msg.echo));
      for(const id of peer.echoes.keys())if(id<=msg.echo)peer.echoes.delete(id);
    }
    if(!game.input(id,msg,sent-(deadline-STEP),now-sent>200))post({type:'reject',id,reason:'Invalid match input.'});
    else if(options.version===2 && peer.receipts.length<32) {
      peer.receipts.push({seq:msg.frames.at(-1)[0],at:now,queue:Math.max(0,Math.round(now-sent))});
    }
    post({type:'consumed',id});
  }
});

Match.create(options.mode,options).then(room=>{
  game=room;
  publish();
}).catch(error=>{throw error;});
