'use strict';

const http = require('node:http');
const {randomBytes} = require('node:crypto');
const {Worker} = require('node:worker_threads');
const {WebSocketServer, WebSocket} = require('../../web/transport/vendor/ws-8.21.0');
const Net=require('../../apps/player/netcode.js');
const Outfit=require('../../apps/player/outfit.js');

const PATH='/online/v1', MAX_SEATS=16;
function createServer(limit=3,waitingLimit=12) {
  const rooms=new Map(), peers=new Set();
  let draining=false;
  const server=http.createServer((req,res)=>{
    const available=req.url==='/healthz' || req.url===PATH+'/status';
    res.writeHead(!available?404:draining?503:200, {
      'Cache-Control':'no-store','Content-Type':'text/plain','X-Outbreak-Match':'1',
      'X-Outbreak-Protocol':String(Net.VERSION)
    });
    res.end(available?'ok':'');
  });
  const wss=new WebSocketServer({noServer:true, maxPayload:512, perMessageDeflate:false});
  const send=(p,data)=>{
    if(p.socket.readyState===WebSocket.OPEN)p.socket.send(JSON.stringify(data));
  };
  const all=(room,data)=>room.peers.forEach(p=>send(p,data));
  function end(room,reason) {
    if(!rooms.delete(room.code))return;
    clearTimeout(room.countdown);
    room.worker?.terminate();
    for(const p of room.peers) {
      p.room=null;
      if(reason)send(p,{type:'end',reason});
      p.socket.close(1000);
    }
  }
  function reject(p,reason) {
    send(p,{type:'error',reason});
    p.socket.close(1008);
  }
  function lobby(room,reason) {
    const names=room.peers.map(p=>p.name),ready=room.peers.map(p=>!!p.marked);
    for(const p of room.peers)send(p,{type:'waiting',slot:p.slot,names,ready,mode:room.mode,reason,
      invite:room.private?room.code:null,max:room.private?MAX_SEATS:2});
  }
  function stage(room) {
    if(room.version!==2)return;
    all(room,{type:'stage',loaded:room.peers.filter(p=>p.ready).length,
      drawn:room.peers.filter(p=>p.painted).length,total:room.peers.length});
  }
  function play(room) {
    room.running=true;
    room.deadline=Date.now()+12000;
    room.worker.postMessage({type:'start'});
    if(room.version===2)all(room,{type:'go'});
  }
  function launch(room) {
    const humans=room.peers.length;
    const worker=room.worker=new Worker(require.resolve('./worker.cjs'),{
      workerData:{mode:room.mode,version:room.version,humans}
    });
    const failed=error=>{
      if(!rooms.has(room.code))return;
      console.error('Blackwood room stopped',error);
      end(room,'The match stopped unexpectedly. Return to the menu to reconnect.');
    };
    worker.on('error',failed);
    worker.on('exit',code=>failed('Worker exited with code '+code));
    worker.on('message',m=>{
      if(!rooms.has(room.code))return;
      if(m.type==='complete')return end(room);
      const p=room.peers[m.id];
      if(m.type==='consumed') { p.queued--;return; }
      if(m.type==='reject')return reject(p,m.reason);
      if(m.type!=='view')return;
      if(room.running)room.deadline=Date.now()+12000;
      if(p.socket.readyState===WebSocket.OPEN) {
        p.initial=true;
        p.socket.send(m.data,err=>{
          if(err)return p.socket.terminate();
          if(p.room===room)worker.postMessage({type:'written',id:p.slot});
        });
      }
      if(room.version===1 && !room.running && room.peers.every(p=>p.initial))play(room);
    });
  }
  function load(room) {
    const active=[...rooms.values()].filter(r=>r.loading);
    const large=room.peers.length>2;
    if(active.length>=limit || large && active.some(r=>r.peers.length>2)) {
      if(room.private && room.version===2)return lobby(room,'All match slots are busy. Try Start again shortly.');
      return end(room,'All rooms are busy. Try again shortly.');
    }
    room.loading=true;
    room.deadline=Date.now()+300000;
    const names=room.peers.map(m=>m.name);
    const outfits=room.version===2 ? room.peers.map(m=>m.outfit) : undefined;
    for(const p of room.peers)send(p,{type:'load',mode:room.mode,slot:p.slot,names,outfits});
  }
  function enter(p,msg) {
    const name=typeof msg.name==='string' ? msg.name.trim().slice(0,20).replace(/[\p{Cc}\p{Cf}]/gu,'') : '';
    const mode=msg.mode==='rogues'?'rogues':'squads';
    const version=msg.version??1;
    if(![1,Net.VERSION].includes(version))return reject(p,'Game updated. Refresh before joining.');
    let room;
    if(msg.type==='join') {
      room=rooms.get(msg.code);
      if(!room || !room.private || room.loading || room.peers.length>=(version===1?2:MAX_SEATS))
        return reject(p,'This invitation is full or no longer available.');
      if(room.version!==version)return reject(p,'Game versions differ. Refresh before joining.');
    } else if(msg.type==='quick' || msg.type==='create') {
      if(msg.type==='quick')room=[...rooms.values()].find(r=>!r.private && !r.loading &&
        r.version===version && r.mode===mode && r.peers.length===1);
      if(!room) {
        const waiting=[...rooms.values()].filter(r=>!r.loading).length;
        if(version===1?rooms.size>=limit:waiting>=waitingLimit)return reject(p,'All rooms are busy. Try again shortly.');
        room={mode,version,private:msg.type==='create',code:randomBytes(18).toString('base64url'),
              peers:[],deadline:Date.now()+300000};
        rooms.set(room.code,room);
      }
    } else return reject(p,'Choose Quick Play or a private room.');
    p.room=room;
    p.slot=room.peers.length;
    p.name=name || 'Survivor '+(p.slot+1);
    p.outfit=Outfit.validate(msg.outfit);
    p.marked=p.slot===0;
    room.peers.push(p);
    if(room.version===2 && room.private)return lobby(room);
    if(room.peers.length===1)send(p,{type:'waiting',invite:room.private?room.code:null});
    else load(room);
  }
  function message(p,data,binary) {
    if(p.socket.readyState!==WebSocket.OPEN)return;
    const now=Date.now();
    if(now-p.window>=1000) { p.window=now;p.messages=0; }
    if(binary || ++p.messages>60)return reject(p,'Invalid traffic.');
    let msg;
    try { msg=JSON.parse(data.toString()); } catch {return reject(p,'Invalid message.');}
    if(!msg || typeof msg!=='object')return reject(p,'Invalid message.');
    const room=p.room;
    if(!room)return enter(p,msg);
    // An in-flight ready toggle or double-click may cross roster lock.
    if(room.loading && room.version===2 && (msg.type==='mark' || msg.type==='start' ||
        msg.type==='ready' && p.ready || msg.type==='painted' && p.painted))return;
    if(!room.loading && room.private && room.version===2) {
      if(msg.type==='mark' && p.slot && typeof msg.ready==='boolean') {
        if(p.marked===msg.ready)return;
        p.marked=msg.ready;
        return lobby(room);
      }
      if(msg.type==='start' && !p.slot) {
        if(room.peers.length>=2 && room.peers.every(p=>p.marked))return load(room);
        return lobby(room);
      }
    }
    if(room.loading && msg.type==='ready' && !p.ready) {
      p.ready=true;
      stage(room);
      if(room.peers.every(peer=>peer.ready))launch(room);
      return;
    }
    if(room.version===2 && p.initial && msg.type==='painted' && !p.painted) {
      p.painted=true;
      stage(room);
      if(room.peers.every(p=>p.painted)) {
        all(room,{type:'countdown',seconds:3});
        room.countdown=setTimeout(()=>play(room),3000);
      }
      return;
    }
    if(!room.running || p.queued>=32 || (room.version===2 && !Net.validPacket(msg)))
      return reject(p,'Invalid match input.');
    p.queued++;
    room.worker.postMessage({type:'input',id:p.slot,msg,sent:performance.now()});
  }
  server.on('upgrade',(req,socket,head)=>{
    const host=req.headers.host;
    const local=/^(localhost|127\.0\.0\.1)(:\d+)?$/.test(host);
    const origin=req.headers.origin;
    if(draining || !host || req.url!==PATH || peers.size>=(limit+waitingLimit)*MAX_SEATS+8 ||
       !(origin==='https://'+host || local && origin==='http://'+host)) {
      socket.end('HTTP/1.1 403 Forbidden\r\nConnection: close\r\n\r\n');
      return;
    }
    wss.handleUpgrade(req,socket,head,ws=>{
      const p={socket:ws,window:Date.now(),messages:0,alive:true,created:Date.now(),queued:0};
      peers.add(p);
      ws.on('error',()=>ws.terminate());
      ws.on('message',(data,binary)=>message(p,data,binary));
      ws.on('pong',()=>{p.alive=true;});
      ws.on('close',()=>{
        peers.delete(p);
        const room=p.room;
        if(!room)return;
        p.room=null;
        if(!room.loading && room.version===2 && p.slot) {
          room.peers.splice(p.slot,1);
          room.peers.forEach((q,i)=>q.slot=i);
          return lobby(room);
        }
        if(!room.running)return end(room,'A player left before the match started.');
        if(!room.peers.some(q=>q.room))return end(room);
        room.worker.postMessage({type:'leave',id:p.slot});
      });
    });
  });
  const heartbeat=setInterval(()=>{
    for(const p of peers) {
      if(!p.alive || !p.room && Date.now()-p.created>15000)p.socket.terminate();
      else { p.alive=false;p.socket.ping(); }
    }
  },10000);
  const timer=setInterval(()=>{
    for(const room of rooms.values())if(Date.now()>room.deadline)
      end(room,room.running?'The match stopped responding.':'The room timed out.');
  },1000);
  function stop() {
    draining=true;
    clearInterval(heartbeat);
    clearInterval(timer);
    for(const room of rooms.values())end(room,'Server restarting. Please reconnect.');
    for(const p of peers)p.socket.close(1001);
    setTimeout(()=>{for(const p of peers)p.socket.terminate();},1500).unref();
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
