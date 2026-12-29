// The static export stays CPU-only unless its web service has a match backend.
(() => {
  if (byId('map')) return; // The standalone debug launcher has a separate lobby sandbox.
  const path='/online/v1', room=byId('duoRoom');
  let invited=location.hash.match(/^#duo\/([\w-]{24})$/)?.[1];
  let socket, playing=false, done=false, state, slot, names, received, lastSent=-Infinity;
  const status=text=>setText(byId('duoStatus'),text);
  function openRoom() {
    byId('duoQuick').hidden=byId('duoCreate').hidden=!!invited;
    byId('duoJoin').hidden=!invited;
    byId('duoSetup').hidden=false;
    byId('duoLink').hidden=true;
    status('');
    room.showModal();
  }
  // HEAD avoids downloading a fallback HTML response on a static host.
  fetch(path+'/status',{method:'HEAD',cache:'no-store'}).then(r=>{
    if(!r.ok || r.headers.get('X-Outbreak-Match')!=='1') throw Error();
    byId('duo').hidden=false;
    if(invited && !byId('menu').hidden) openRoom();
  }).catch(()=>{
    if(invited) { openRoom(); byId('duoSetup').hidden=true; status('The online server is unavailable.'); }
  });
  byId('duo').onclick=openRoom;
  byId('duoCopy').onclick=async()=>{
    byId('duoUrl').select();
    try { await navigator.clipboard.writeText(byId('duoUrl').value); status('Copied. Waiting for your partner…'); }
    catch { status('Select and copy the invite link.'); }
  };
  byId('duoBack').onclick=()=>room.close();
  room.onclose=()=>{
    if(!playing) { const old=socket; socket=null; old?.close(); }
    if(invited) history.replaceState(null,'',location.pathname);
    invited=null;
  };
  function finish(reason) {
    if(done) return;
    done=true;
    socket?.close();
    if(!playing) {
      byId('duoLink').hidden=true;
      byId('duoSetup').hidden=false;
      status(reason);
      return;
    }
    if(document.pointerLockElement) document.exitPointerLock();
    byId('hud').hidden=true;
    hint.hidden=quit.hidden=true;
    setText(byId('result'),state?.result==='extracted'?'Extracted':'Round over');
    setText(byId('outcome'),reason);
    setText(byId('afterAction'),state ? state.players.map((p,i)=>names[i]+' · '+p.kills+' kills').join('   /   ') : '');
    byId('results').showModal();
  }
  function connect(type) {
    if(playing || socket && socket.readyState<2) return;
    done=false;
    byId('duoSetup').hidden=true;
    status('Connecting…');
    const url=new URL(path,location.href);
    url.protocol=location.protocol==='https:'?'wss:':'ws:';
    const ws=socket=new WebSocket(url);
    ws.onopen=()=>ws.send(JSON.stringify({type,name:byId('duoName').value,code:invited}));
    ws.onclose=()=>{ if(socket===ws) finish('Connection closed. Return to the menu to join a new game.'); };
    ws.onmessage=e=>{
      if(socket!==ws || done) return;
      const m=JSON.parse(e.data);
      if(m.type==='error'||m.type==='end') return finish(m.reason);
      if(m.type==='waiting') {
        if(m.invite) {
          byId('duoUrl').value=location.origin+'/#duo/'+m.invite;
          byId('duoLink').hidden=false;
        }
        status(m.invite?'Waiting for your partner…':'Searching for a partner…');
      }
      if(m.type==='load') {
        playing=true;
        slot=m.slot;
        names=m.names;
        room.close();
        byId('duoTeam').hidden=false;
        Module.coop={loaded,frame};
        launch(false);
      }
      if(m.type==='state') {
        state=m;
        received=performance.now();
        if(m.result) finish({extracted:'Highway Gate secured.',timeout:'The extraction window closed.',overrun:'Both survivors are down.'}[m.result]);
      }
    };
  }
  for(const [id,type] of [['duoCreate','create'],['duoJoin','join'],['duoQuick','quick']])
    byId(id).onclick=()=>connect(type);
  window.addEventListener('pagehide',()=>socket?.close());

  const keys=new Set();
  let fire=false, firePressed=false, reloadPressed=false, hitUntil=0;
  function clear() { keys.clear(); fire=firePressed=reloadPressed=false; }
  function active() { return playing && !done && document.pointerLockElement===canvas; }
  function loaded() {
    if(done || socket.readyState!==WebSocket.OPEN) return;
    hint.textContent='Waiting for both players to load…';
    socket.send(JSON.stringify({type:'ready'}));
    for(const type of ['keydown','keyup']) window.addEventListener(type,e=>{
      if(!active()) return;
      if(['KeyW','KeyA','KeyS','KeyD','KeyR','KeyF'].includes(e.code)) {
        if(e.type==='keydown') { keys.add(e.code); if(e.code==='KeyR') reloadPressed=true; }
        else keys.delete(e.code);
      }
    },true);
    window.addEventListener('mousedown',e=>{ if(active() && !e.button) fire=firePressed=true; },true);
    window.addEventListener('mouseup',e=>{ if(!e.button) fire=false; },true);
    // Input can arrive after the lock takes effect but before its event fires.
    document.addEventListener('pointerlockchange',()=>{ if(!active()) clear(); });
    window.addEventListener('blur',clear);
  }

  // Eight floats per pose. IDs and rig selection come only from server snapshots.
  const poses=new Float32Array(18*8), previous=[], shots=[0,0];
  function pose(index,actor,action,variant) {
    const k=index*8;
    if(!actor) { poses[k+6]=0; previous[index]=null; return; }
    const prior=previous[index];
    const mix=prior && prior.id===actor.id ? Math.min(1,(performance.now()-prior.at)/55) : 1;
    poses[k]+=mix*(actor.x-poses[k]);
    poses[k+1]+=mix*(actor.y-poses[k+1]);
    poses[k+2]=actor.yaw;
    poses[k+3]=+actor.moving;
    poses[k+4]=actor.hp;
    poses[k+5]=+action;
    poses[k+6]=1;
    poses[k+7]=variant;
    previous[index]={at:performance.now(),id:actor.id};
  }
  function frame(ptr,size,yaw,pitch) {
    if(failed && !done) { done=true; socket.close(); }
    if(done || !state) return 0;
    const now=performance.now();
    if(now-received>12000) { finish('The server stopped responding.'); return 0; }
    const me=state.players[slot], mate=state.players[1-slot];
    const key=k=>Number(active() && keys.has('Key'+k));
    if(now-lastSent>=40 && socket.readyState===WebSocket.OPEN && socket.bufferedAmount<4096) {
      socket.send(JSON.stringify({type:'input',forward:key('W')-key('S'),right:key('D')-key('A'),
        yaw:yaw%360,pitch,fire:active() && (fire || firePressed),reload:reloadPressed || !!key('R'),aid:!!key('F')}));
      firePressed=reloadPressed=false;
      lastSent=now;
    }
    for(const [i,p] of [me,mate].entries()) {
      const shot=p.shots!==shots[i];
      if(shot) Gunfire.play('auto',!i,p.x-me.x,p.y-me.y,yaw);
      shots[i]=p.shots;
      pose(i,p.connected?p:null,shot,0);
    }
    state.walkers.forEach((w,i)=>pose(i+2,w,w && w.swing-state.time>700,w?w.id%6:0));
    if(size!==poses.length) throw Error('Online renderer version mismatch');
    HEAPF32.set(poses,ptr>>>2);
    const seconds=Math.ceil(state.left/1000);
    const clock=Math.floor(seconds/60)+':'+String(seconds%60).padStart(2,'0');
    const alive=Number(!!me.hp)+Number(!!mate.hp);
    let cue=mate.connected?'Reach Highway Gate together':'Reach Highway Gate';
    if(!me.hp) cue='Downed · Wait for your partner';
    else if(me.revive) cue='Reviving · '+Math.ceil(me.revive/30)+'%';
    else if(state.hold<15000) cue='Defend the gate · '+Math.ceil(state.hold/1000)+'s';
    else if(mate.connected && !mate.hp) cue='Hold F near your partner to revive';
    else if(Math.abs(me.x-512)>29 || me.y>583 || me.y<445) cue='Stay on the highway';
    if(me.hp && me.reload && !me.revive) cue+=' · Reloading…';
    Module.onSolo(clock,cue,0,alive,alive,me.x,me.y,yaw,state.time,me.hp,0,'Assault rifle',me.ammo,'∞',!!me.hp);
    setText(byId('duoTeam'),names[1-slot]+' · '+(mate.connected?mate.hp+' HP':'Disconnected')+'   /   Your kills · '+me.kills);
    if(me.hits!==Module.duoHits && me.hits) hitUntil=now+160;
    Module.duoHits=me.hits;
    byId('hitMarker').hidden=now>=hitUntil;
    return 1;
  }
})();
