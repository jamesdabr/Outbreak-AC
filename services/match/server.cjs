'use strict';

const http = require('node:http');
const {randomBytes} = require('node:crypto');
const {WebSocketServer, WebSocket} = require('../../web/transport/vendor/ws-8.21.0');
const {Match, STEP, DURATION} = require('./game.cjs');

const PATH='/online/v1';
function createServer(limit=3) {
  const rooms=new Map(), peers=new Set();
  let draining=false;
  const server=http.createServer((req,res)=>{
    const available=req.url==='/healthz' || req.url===PATH+'/status';
    res.writeHead(!available?404:draining?503:200, {
      'Cache-Control':'no-store','Content-Type':'text/plain','X-Outbreak-Match':'1'
    });
    res.end(available?'ok':'');
  });
  const wss=new WebSocketServer({noServer:true, maxPayload:512, perMessageDeflate:false});
  const send=(p,data)=>{
    if(p.socket.readyState===WebSocket.OPEN && (data.type!=='state' || data.result || p.socket.bufferedAmount<65536))
      p.socket.send(JSON.stringify(data));
  };
  function end(room,reason) {
    rooms.delete(room.code);
    for(const p of room.peers) {
      p.room=null;
      if(reason) send(p,{type:'end',reason});
      p.socket.close(1000);
    }
  }
  function reject(p,reason) {
    send(p,{type:'error',reason});
    p.socket.close(1008);
  }
  function enter(p,msg) {
    const name=typeof msg.name==='string' ? msg.name.trim().slice(0,20).replace(/[\p{Cc}\p{Cf}]/gu,'') : '';
    const mode=msg.mode==='rogues'?'rogues':'squads';
    let room;
    if(msg.type==='join') {
      room=rooms.get(msg.code);
      if(!room || !room.private || room.peers.length!==1 || room.game)
        return reject(p,'This invitation is no longer available.');
    } else if(msg.type==='quick' || msg.type==='create') {
      if(msg.type==='quick') room=[...rooms.values()].find(r=>!r.private && r.mode===mode && r.peers.length===1);
      if(!room) {
        if(rooms.size>=limit) return reject(p,'All rooms are busy. Try again shortly.');
        room={mode,private:msg.type==='create',code:randomBytes(18).toString('base64url'),
              peers:[],deadline:Date.now()+300000};
        rooms.set(room.code,room);
      }
    } else return reject(p,'Choose Quick Play or a private room.');
    p.room=room;
    p.slot=room.peers.length;
    p.name=name || 'Survivor '+(p.slot+1);
    room.peers.push(p);
    if(room.peers.length===1) {
      send(p,{type:'waiting',invite:room.private?room.code:null});
      return;
    }
    room.deadline=Date.now()+300000;
    for(const peer of room.peers)
      send(peer,{type:'load',mode:room.mode,slot:peer.slot,names:room.peers.map(m=>m.name)});
  }
  function message(p,data,binary) {
    if(p.socket.readyState!==WebSocket.OPEN) return;
    const now=Date.now();
    if(now-p.window>=1000) { p.window=now; p.messages=0; }
    if(binary || ++p.messages>60) return reject(p,'Invalid traffic.');
    let msg;
    try { msg=JSON.parse(data.toString()); } catch { return reject(p,'Invalid message.'); }
    if(!msg || typeof msg!=='object') return reject(p,'Invalid message.');
    const room=p.room;
    if(!room) return enter(p,msg);
    if(room.peers.length===2 && msg.type==='ready' && !p.ready) {
      p.ready=true;
      if(room.peers.every(peer=>peer.ready)) {
        Match.create(room.mode).then(game=>{
          if(!rooms.has(room.code)) return;
          room.game=game;
          room.last=performance.now();
          room.deadline=Date.now()+DURATION+60000;
          broadcast(room);
        }).catch(error=>failed(room,error));
      }
    } else if(!room.game || !room.game.input(p.slot,msg)) reject(p,'Invalid match input.');
  }
  function failed(room,error) {
    console.error('Blackwood room stopped',error);
    if(rooms.has(room.code)) end(room,'The match stopped unexpectedly. Return to the menu to reconnect.');
  }
  function broadcast(room) {
    for(const p of room.peers) if(room.game.stats[p.slot].connected) send(p,room.game.snapshot(p.slot));
    room.game.sent();
    if(room.game.result) end(room);
  }
  server.on('upgrade',(req,socket,head)=>{
    // Caddy preserves Host. Local development can use plain HTTP on loopback.
    const host=req.headers.host;
    const local=/^(localhost|127\.0\.0\.1)(:\d+)?$/.test(host);
    const origin=req.headers.origin;
    if(draining || !host || req.url!==PATH || peers.size>=limit*2+8 ||
       !(origin==='https://'+host || local && origin==='http://'+host)) {
      socket.end('HTTP/1.1 403 Forbidden\r\nConnection: close\r\n\r\n');
      return;
    }
    wss.handleUpgrade(req,socket,head,ws=>{
      const p={socket:ws,window:Date.now(),messages:0,alive:true,created:Date.now()};
      peers.add(p);
      ws.on('error',()=>ws.terminate());
      ws.on('message',(data,binary)=>message(p,data,binary));
      ws.on('pong',()=>{p.alive=true;});
      ws.on('close',()=>{
        peers.delete(p);
        const room=p.room;
        if(!room) return;
        if(!room.game) return end(room,'The other player left before the match started.');
        room.game.leave(p.slot);
        if(room.game.stats.every(m=>!m.connected)) end(room);
      });
    });
  });
  const heartbeat=setInterval(()=>{
    for(const p of peers) {
      if(!p.alive || !p.room && Date.now()-p.created>15000) p.socket.terminate();
      else { p.alive=false; p.socket.ping(); }
    }
  },10000);
  const timer=setInterval(()=>{
    for(const room of rooms.values()) {
      if(Date.now()>room.deadline) { end(room,'The room timed out.'); continue; }
      if(!room.game) continue;
      const now=performance.now();
      if(now-room.last<STEP) continue;
      try {
        // Bound catch-up work so one slow room cannot starve sibling sockets.
        for(let n=0;n<5 && now-room.last>=STEP && !room.game.result;n++) {
          room.last+=STEP;
          room.game.tick();
        }
        broadcast(room);
      } catch(error) { failed(room,error); }
    }
  },STEP/2);
  function stop() {
    draining=true;
    clearInterval(heartbeat);
    clearInterval(timer);
    for(const room of rooms.values()) end(room,'Server restarting. Please reconnect.');
    for(const p of peers) p.socket.close(1001);
    setTimeout(()=>{ for(const p of peers) p.socket.terminate(); },1500).unref();
    wss.close();
    server.close();
  }
  return {server,stop};
}

if(require.main===module) {
  const {server,stop}=createServer();
  server.listen(Number(process.env.PORT || 8081),process.env.MATCH_BIND || '0.0.0.0',
    ()=>console.log('Blackwood match server listening on',server.address().port));
  process.once('SIGTERM',stop);
  process.once('SIGINT',stop);
}
module.exports={createServer,PATH};
