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
    setText(byId('duoTitle'),invited?'Join Blackwood':rogues?'Rogues':'Squads');
    setText(byId('duoBrief'),invited?'Join the room creator’s game. Their mode and match settings apply.':
      rogues?'Two players and 30 CPUs. Start separately. Face a willing survivor and press T to form a pact.':
      'You and another player join two CPU teammates against three rival squads. Hold F to revive a teammate.');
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
    radio.stop();
    music.play(null);
    if(document.pointerLockElement) document.exitPointerLock();
    byId('hud').hidden=true;
    hint.hidden=quit.hidden=true;
    setText(byId('result'),state?.players[slot].life===3?'Extracted':'Round over');
    setText(byId('outcome'),reason);
    setText(byId('afterAction'),state ? state.players.slice(0,2).map((p,i)=>names[i]+' · '+p.kills+' kills · '+p.revives+' revives').join('   /   ') : '');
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
    ws.onopen=()=>ws.send(JSON.stringify({type,mode:rogues?'rogues':'squads',name:byId('duoName').value,code:invited}));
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
        selectMode(m.mode==='rogues');
        Module.coop={loaded,frame,pin};
        launch(false);
      }
      if(m.type==='state') {
        state=m;
        received=performance.now();
        update(m);
        if(m.result) finish(m.winners+' extracted · '+(m.me.score?.total||0)+' points');
      }
    };
  }
  for(const [id,type] of [['duoCreate','create'],['duoJoin','join'],['duoQuick','quick']])
    byId(id).onclick=()=>connect(type);
  window.addEventListener('pagehide',()=>socket?.close());

  const keys=new Set(), pressed=new Set();
  const controls=['KeyW','KeyA','KeyS','KeyD','KeyR','KeyF','KeyE','KeyG','KeyC','Space','Digit1','Digit2','Digit3','Digit4'];
  let fire=false, scope=false, crouch=false, choice=-1, cycle=0, initialized=false;
  function active() { return playing && !done && document.pointerLockElement===canvas; }
  function clear() {
    keys.clear();
    pressed.clear();
    fire=scope=crouch=false;
    choice=Module.pactRequest=-1;
    cycle=Module.shakes=0;
  }
  function loaded() {
    if(done || socket.readyState!==WebSocket.OPEN) return;
    hint.textContent='Waiting for both players to load…';
    socket.send(JSON.stringify({type:'ready'}));
    for(const type of ['keydown','keyup']) window.addEventListener(type,e=>{
      if(!active() || !controls.includes(e.code)) return;
      e.stopImmediatePropagation();
      e.preventDefault();
      if(e.type==='keyup') { keys.delete(e.code); return; }
      if(e.repeat) return;
      keys.add(e.code);
      pressed.add(e.code);
      if(e.code==='KeyC') crouch=!crouch;
      if(e.code.startsWith('Digit')) choice=Number(e.code.at(-1))-1;
    },true);
    for(const type of ['mousedown','mouseup']) window.addEventListener(type,e=>{
      if(!active()) return;
      e.stopImmediatePropagation();
      if(!e.button) {
        fire=e.type==='mousedown';
        if(fire) pressed.add('fire');
      }
      if(e.button===2) scope=e.type==='mousedown';
    },true);
    window.addEventListener('wheel',e=>{
      if(!active()) return;
      e.stopImmediatePropagation();
      e.preventDefault();
      cycle=-Math.sign(e.deltaY);
    },{capture:true,passive:false});
    document.addEventListener('pointerlockchange',()=>{ if(!active()) clear(); });
    window.addEventListener('blur',clear);
  }

  function sendInput(now,yaw,pitch) {
    if(!initialized || now-lastSent<40 || socket.readyState!==WebSocket.OPEN || socket.bufferedAmount>=4096) return;
    const key=k=>keys.has('Key'+k);
    socket.send(JSON.stringify({type:'input',forward:key('W')-key('S'),right:key('D')-key('A'),
      yaw:yaw%360,pitch,fire:fire||pressed.has('fire'),scope,crouch,cycle,slot:choice,
      jump:pressed.has('Space'),reload:pressed.has('KeyR'),aid:key('F'),drop:pressed.has('KeyG'),
      use:key('E')||pressed.has('KeyE'),tap:Module.shakes>0,pact:Module.pactRequest??-1}));
    pressed.clear();
    choice=Module.pactRequest=-1;
    cycle=Module.shakes=0;
    lastSent=now;
  }

  const life=['Active','Down','Out','Extracted','Returning'];
  const local=id=>id===slot ? 0 : id===0 ? slot : id;
  const display=id=>names[id] || 'CPU '+String(id).padStart(2,'0');
  const pins=[], shots=[], sounds={1:'usp',3:'shotgun',5:'sniper',6:'auto'};
  function pin(id,x,y,w) { pins[id]=[x,y,w]; }
  let lastHorde;
  function soundscape(m,self) {
    const species=['Walker','Stalker','Screamer','Brute','Apex','Crawler'];
    const player={id:0,life:['active','downed','eliminated','extracted','waiting'][self.life],
      position:[self.x,self.y],region:BlackwoodDirector.region([self.x,self.y])};
    const state={timeMs:m.time,phase:m.phase,players:[player],extraction:m.seats ? {
      boarding:m.open || m.defense<60000,remainingMs:m.defense,paused:m.paused
    } : null};
    const actors=m.infected.filter(w=>w[9]>0).map(w=>({x:w[1],y:w[2],kind:species[w[5]]}));
    radio.report(state,m.mask);
    const cue=m.me.hordeAt;
    const incoming=cue!=null && cue!==lastHorde && m.time-cue<=2500;
    lastHorde=cue;
    music.update({state,world:{actors},alerts:incoming?[0]:[]});
  }
  function update(m) {
    const self=m.players[slot];
    combat.update({players:m.players.map(p=>({id:local(p.id),team:p.team})),rogues});
    for(const [time,kind,actor,target,value,detail] of m.events)
      combat.event(time,kind,local(actor),local(target),value,detail);
    Module.onControl(...m.me.control);
    if(rogues) Module.onPact(m.me.offer,m.me.partner);
    if(m.time%500===0 || !initialized || lastHorde!==m.me.hordeAt) soundscape(m,self);
    Module.onRun(m.run);
    Module.onExitOptions(m.mask,m.sites,m.me.known);
    if(m.seats && m.me.known && !(m.me.known & (m.me.known-1))) {
      const label=byId('boarding');
      label.hidden=false;
      const objective=m.open?'Board now':(m.paused?'Return to the exit':'Defend the exit')+' · '+Math.ceil(m.defense/1000)+'s';
      setText(label,objective+'\n'+(m.seats-m.winners)+' / '+m.seats+' seats left');
    }
    let count=0;
    for(const p of m.players) {
      if(p.shot && shots[p.id]!==p.shot && p.x!==undefined && sounds[p.gun]) {
        Gunfire.play(sounds[p.gun],p.id===slot,p.x-self.x,p.y-self.y,self.yaw);
        if(self.team!==p.team) Module.onGunfire(m.time,p.x,p.y,p.id);
      }
      shots[p.id]=p.shot;
      if(p.id!==slot && p.team===self.team)
        Module.onSquad(count++,display(p.id),life[p.life],Math.ceil(p.returning/1000),
          p.life<2?[p.x,p.y]:null,...(pins[local(p.id)]||[0,0,0]),false);
    }
    Module.onSquadCount(count);
    for(const [x,y] of m.blasts) Gunfire.play('grenade_exp',false,x-self.x,y-self.y,self.yaw);
    const other=m.players[1-slot];
    setText(byId('duoTeam'),names[1-slot]+' · '+(!other.connected?'Disconnected':
      self.team===other.team && !other.life ? other.hp+' HP' : life[other.life]));
    setText(byId('personalScore'),(m.me.score?.total||0)+' pts · '+self.kills+' kills · '+self.revives+' revives');
  }

  // Layout mirrors onlineview::snapshot. Network IDs remain stable when an
  // infected leaves the viewer's area. Never blend a return across the map.
  const {walkers,predators}=BlackwoodDirector.caps;
  const infectedSlots=walkers+predators;
  const horde=32*16, objects=horde+infectedSlots*10, end=objects+112*4;
  const poses=new Float32Array(end+3), lastShot=[];
  function place(k,x,y,z,snap,blend) {
    if(snap || !poses[k] || Math.abs(poses[k+1]-x)+Math.abs(poses[k+2]-y)>12) blend=1;
    poses[k]=1;
    poses[k+1]+=blend*(x-poses[k+1]);
    poses[k+2]+=blend*(y-poses[k+2]);
    poses[k+3]+=blend*(z-poses[k+3]);
  }
  let lastFrame=0;
  function frame(ptr,size,yaw,pitch,items,len) {
    if(failed && !done) { done=true; socket.close(); }
    if(done || !state) return 0;
    const now=performance.now();
    if(now-received>12000) { finish('The server stopped responding.'); return 0; }
    sendInput(now,yaw,pitch);
    initialized=true;
    const blend=Math.min(1,(now-lastFrame)/55);
    lastFrame=now;
    const self=state.players[slot], me=state.me;
    let total=0, ours=0;
    for(const p of state.players) {
      const k=local(p.id)*16;
      if(p.life<2) { total++; if(p.team===self.team) ours++; }
      if(p.x===undefined || p.life>=2 && p.id!==slot) { poses[k]=0; continue; }
      const shot=p.shot && lastShot[p.id]!==p.shot;
      lastShot[p.id]=p.shot;
      place(k,p.x,p.y,p.z,poses[k+15]!==p.sequence,blend);
      poses.set([p.yaw,+p.moving,p.hp,+shot,p.life,p.team,p.eye,p.gun,p.first,p.second,p.active,p.sequence],k+4);
    }
    const visible=new Set();
    for(const [id,x,y,z,angle,kind,variant,clip,once,hp] of state.infected) {
      visible.add(id);
      const k=horde+id*10;
      place(k,x,y,z,poses[k+5]!==kind,blend);
      poses.set([angle,kind,variant,clip,once,hp],k+4);
    }
    for(let i=0;i<infectedSlots;i++) if(!visible.has(i)) poses[horde+i*10]=0;
    let count=0;
    const prop=p=>{ if(count<112) poses.set(p,objects+4*count++); };
    if(state.run) {
      if(state.run.time<state.run.publicAt) prop([...state.run.recon,0,-3]);
      prop([...state.run.siren,0,-4]);
    }
    state.props.forEach(prop);
    poses[end]=count;
    poses[end+1]=[1,2,4].indexOf(me.known);
    poses[end+2]=+me.scope;
    if(size!==poses.length) throw Error('Online renderer version mismatch');
    HEAPF32.set(poses,ptr>>>2);
    HEAPU8.fill(0,items,items+len);
    for(const id of state.items) if(id>=0 && id<len) HEAPU8[items+id]=1;
    const seconds=Math.ceil(state.left/1000);
    const clock=String(Math.floor(seconds/60)).padStart(2,'0')+':'+String(seconds%60).padStart(2,'0')+' | '+state.phase;
    let cue=me.cue;
    if(self.life===4) cue='Returning in '+Math.ceil(self.returning/1000)+'s';
    else if(self.life===2) cue='Eliminated · Waiting for results';
    else if(self.life===3) cue='Extracted · Waiting for results';
    else if(self.life===1) cue=me.helper>=0?'Being revived':'Downed · '+Math.ceil(me.bleed/1000)+'s';
    else if(me.progress>=0) cue='Reviving · '+me.progress+'%';
    else if(me.patient>=0) cue='Hold F to revive '+display(me.patient);
    const slots=4+(self.first>=0?1:0)+(self.second>=0?2:0)+(me.grenades||self.active===3?8:0);
    Module.onSolo(clock,cue,state.players.length-2,ours,total,self.x,self.y,yaw,state.time,self.hp,me.armour,
      me.name,me.ammo,me.reserve,self.life===0,slots,1<<self.active,self.first,self.second,me.grenades,me.lives,me.spread*50);
    return 1;
  }
})();
