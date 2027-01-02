// The static export stays CPU-only unless its web service has a match backend.
(() => {
  if (byId('map')) return; // The standalone debug launcher has a separate lobby sandbox.
  const path='/online/v1', room=byId('duoRoom');
  let invited=location.hash.match(/^#duo\/([\w-]{24})$/)?.[1];
  let socket, playing=false, done=false, state, slot, names, received, marked=false, countdown;
  const status=text=>setText(byId('duoStatus'),text);
  function openRoom() {
    byId('duoQuick').hidden=byId('duoCreate').hidden=!!invited;
    byId('duoJoin').hidden=!invited;
    byId('duoSetup').hidden=false;
    byId('duoLink').hidden=byId('duoRoster').hidden=true;
    setText(byId('duoTitle'),invited?'Join Blackwood':rogues?'Rogues':'Squads');
    setText(byId('duoBrief'),invited?'Join the room creator’s game. Their mode and match settings apply.':
      rogues?'Start alone among 32 survivors. Face a willing survivor and press T to form a pact.':
      'Four squads of four. CPUs fill empty seats. Hold F to revive a teammate.');
    if(touchEnabled.checked) byId('duoBrief').textContent=byId('duoBrief').textContent
      .replace('press T','tap the offer').replace('Hold F','Hold Revive');
    byId('duoBrief').textContent+=' Online rooms use the same dense Blackwood layout for everyone.';
    status('');
    room.showModal();
  }
  // HEAD avoids downloading a fallback HTML response on a static host.
  fetch(path+'/status',{method:'HEAD',cache:'no-store'}).then(r=>{
    if(!r.ok || r.headers.get('X-Outbreak-Match')!=='1' || +r.headers.get('X-Outbreak-Protocol')!==Net.VERSION) throw Error();
    byId('duo').hidden=false;
    if(invited && !byId('menu').hidden) openRoom();
  }).catch(()=>{
    if(invited) { openRoom(); byId('duoSetup').hidden=true; status('The online server is unavailable.'); }
  });
  byId('duo').onclick=openRoom;
  byId('duoCopy').onclick=async()=>{
    byId('duoUrl').select();
    try { await navigator.clipboard.writeText(byId('duoUrl').value); status('Invite link copied.'); }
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
    clearInterval(countdown);
    clearTimeout(sendTimer);
    byId('duoLoading').hidden=byId('duoWarning').hidden=true;
    socket?.close();
    if(!playing) {
      byId('duoLink').hidden=byId('duoRoster').hidden=true;
      byId('duoSetup').hidden=false;
      status(reason);
      return;
    }
    radio.stop();
    music.play(null);
    if(document.pointerLockElement) document.exitPointerLock();
    mobileControls?.stop();
    byId('hud').hidden=true;
    hint.hidden=quit.hidden=true;
    setText(byId('result'),state?.players[slot].life===3?'Extracted':'Round over');
    setText(byId('outcome'),reason);
    setText(byId('afterAction'),state ? state.players.slice(0,names.length).map((p,i)=>names[i]+' · '+p.kills+' kills · '+p.revives+' revives').join('   /   ') : '');
    byId('results').showModal();
  }
  function loading(text) {
    byId('duoLoading').hidden=false;
    setText(byId('duoStage'),text);
  }
  byId('duoReady').onclick=()=>socket.send(JSON.stringify({type:'mark',ready:!marked}));
  byId('duoStart').onclick=()=>{
    byId('duoStart').disabled=true;
    socket.send(JSON.stringify({type:'start'}));
  };
  function connect(type) {
    if(playing || socket && socket.readyState<2) return;
    done=false;
    byId('duoSetup').hidden=true;
    status('Connecting…');
    const url=new URL(path,location.href);
    url.protocol=location.protocol==='https:'?'wss:':'ws:';
    const ws=socket=new WebSocket(url);
    ws.onopen=()=>ws.send(JSON.stringify({type,version:Net.VERSION,mode:rogues?'rogues':'squads',
      name:byId('duoName').value,code:invited,outfit:Locker.code()}));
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
        if(!m.invite)return status('Searching for a partner…');
        const host=m.slot===0;
        marked=m.ready[m.slot];
        byId('duoRoster').hidden=false;
        setText(byId('duoTitle'),(m.mode==='rogues'?'Rogues':'Squads')+' · '+m.names.length+' / '+m.max);
        setText(byId('duoBrief'),'Private room · CPUs fill the remaining places.');
        const list=byId('duoPlayers');
        list.replaceChildren(...m.names.map((name,i)=>{
          const row=document.createElement('li');
          const label=document.createElement('span'),status=document.createElement('strong');
          label.textContent=name+(i===m.slot?' (you)':'');
          status.textContent=!i?'Host':m.ready[i]?'Ready':'Waiting';
          if(m.ready[i])status.className='marked';
          row.append(label,status);
          return row;
        }));
        byId('duoStart').hidden=!host;
        byId('duoStart').disabled=m.names.length<2 || !m.ready.every(Boolean);
        byId('duoReady').hidden=host;
        setText(byId('duoReady'),marked?'Unready':'Ready up');
        status(m.reason || (host?'Start when everyone is ready.':marked?'Waiting for the host.':'Ready up to join the round.'));
      }
      if(m.type==='load') {
        playing=true;
        slot=m.slot;
        names=m.names;
        // The engine keeps this viewer at index zero, including for late seats.
        Module.outfits=Locker.roster(names.map((_,i)=>m.outfits?.[local(i)] ?? (i===0 ? Locker.code() : null)));
        room.close();
        byId('duoTeam').hidden=false;
        selectMode(m.mode==='rogues');
        Module.coop={input,look,active,clear,loaded,frame,pin,rendered,pose,correction,aim,predict,effects,diagnostics};
        loading('Loading the map and character models');
        launch(false);
      }
      if(m.type==='stage')loading(m.loaded<m.total?'Map loaded · '+m.loaded+' / '+m.total:
        'Synchronizing first frame · '+m.drawn+' / '+m.total);
      if(m.type==='countdown') {
        let seconds=m.seconds;
        loading('Starting in '+seconds);
        countdown=setInterval(()=>{if(--seconds>0)loading('Starting in '+seconds);},1000);
      }
      if(m.type==='go') {
        clearInterval(countdown);
        byId('duoLoading').hidden=true;
        started=true;
        received=performance.now();
        clear();
        capture();
      }
      if(m.type==='state') {
        checkpoint(m);
        if(m.result) finish(m.winners+' extracted · '+(m.me.score?.total||0)+' points');
      }
    };
  }
  for(const [id,type] of [['duoCreate','create'],['duoJoin','join'],['duoQuick','quick']])
    byId(id).onclick=()=>connect(type);
  window.addEventListener('pagehide',()=>socket?.close());

  const Net=BlackwoodNet, {Track,Weapon,Trace}=BlackwoodPresentation;
  const log=new Net.InputLog(), trace=new Trace();
  const keys=new Set();
  const controls=['KeyW','KeyA','KeyS','KeyD','KeyR','KeyF','KeyE','KeyG','KeyC','Space','Digit1','Digit2','Digit3','Digit4'];
  let fire=false,scope=false,crouch=false,initialized=false,stale=false,started=false,painted=false;
  let yaw=0,pitch=0,sendTimer,displayed=0,localShot=false,lastPose,frameTime;
  const impacts=[],remoteShots=new Set();
  let lastImpact=0;
  const weapon=new Weapon((gun,predicted,id)=>{
    if(sounds[gun])Gunfire.play(sounds[gun],true,0,0,yaw);
    localShot=true;
    trace.note('shot',id,predicted,gun,performance.now());
  });
  function aim(y,p) {yaw=y;pitch=Math.max(-90,Math.min(90,p));}
  function active() {
    return started && initialized && !stale && !state.me.resync && !done && !document.hidden &&
      (Module.touchMode || document.pointerLockElement===canvas);
  }
  function clear() {
    mobileControls?.forget();
    keys.clear();
    fire=scope=crouch=localShot=false;
    Module.pactRequest=-1;
    Module.shakes=0;
    log.reset();
    log.capture(performance.now(),0,0,yaw,pitch,0);
    weapon.trigger=0;
    weapon.pending.length=0;
    if(started && !done)pump();
  }
  function captureEvent(action=0,choice=-1,cycle=0,at) {
    const key=k=>keys.has('Key'+k);
    const buttons=(fire?Net.FIRE:0)|(scope?Net.SCOPE:0)|(crouch?Net.CROUCH:0)|
      (key('F')?Net.AID:0)|(key('E')?Net.USE:0)|(Module.shakes?Net.TAP:0)|action;
    const now=performance.now();
    // A render stall can queue a complete tap. Retain its original duration.
    if(at!==undefined && now-at>300) {clear();return;}
    const row=log.capture(Math.min(now,at??now),key('W')-key('S'),key('D')-key('A'),yaw,pitch,buttons,choice,cycle,Module.pactRequest??-1);
    if(!row) {clear();return;}
    Module.shakes=0;
    Module.pactRequest=-1;
    if(at!==undefined) {
      trace.input(row,at);
      pump();
    }
    return row;
  }
  function pump() {
    clearTimeout(sendTimer);
    if(done || !started || socket.readyState!==WebSocket.OPEN)return;
    const now=performance.now();
    if(now-received>350 && !stale) {
      stale=true;
      byId('duoWarning').hidden=false;
      clear();
      return;
    }
    const renewing=fire || scope || crouch || keys.size || Module.shakes || Module.pactRequest>=0;
    // When idle, one heartbeat per update is sufficient for RTT and liveness.
    const interval=renewing || log.sent<log.sequence ? 20 : 50;
    if(now-log.lastSend>=interval) {
      if(!log.neutralize && !stale && !document.hidden && log.sent===log.sequence)captureEvent();
      const ok=log.flush(performance.now(),state,state.players[slot].sequence,packet=>{
        if(socket.bufferedAmount>=4096)return false;
        trace.sent(packet,performance.now());
        socket.send(JSON.stringify(packet));
        return true;
      });
      if(ok===false) {clear();return;}
    }
    sendTimer=setTimeout(pump,Math.max(4,Math.ceil(log.lastSend+interval-now),stale||document.hidden?75:0));
  }
  // Touch and desktop feed one prediction log and one server input stream.
  function input(code,down,at=performance.now()) {
    if(!active())return;
    if(code==='Fire' || code==='Scope') {
      const pressed=code==='Fire' && down && !fire;
      if(code==='Fire')fire=down;else scope=down;
      const row=captureEvent(0,-1,0,at);
      if(pressed && row && fire)weapon.press(row[0],row[1],blocked());
      return;
    }
    if(down)keys.add(code);else keys.delete(code);
    if(down && code==='KeyC')crouch=!crouch;
    const action=down && ({Space:Net.JUMP,KeyR:Net.RELOAD,KeyG:Net.DROP})[code]||0;
    const choice=down && code.startsWith('Digit')?Number(code.at(-1))-1:-1;
    captureEvent(action,choice,0,at);
  }
  function look(dx,dy) {
    if(active())Module._online_look(dx,dy);
  }
  function loaded() {
    if(done || socket.readyState!==WebSocket.OPEN)return;
    loading('Waiting for the other players');
    socket.send(JSON.stringify({type:'ready'}));
    // Touch handles focus loss together with pointer cancellation and rotation.
    if(Module.touchMode)return;
    window.addEventListener('blur',clear);
    document.addEventListener('visibilitychange',clear);
    for(const type of ['keydown','keyup'])window.addEventListener(type,e=>{
      if(!active() || !controls.includes(e.code))return;
      e.stopImmediatePropagation();
      e.preventDefault();
      if(e.repeat)return;
      input(e.code,type==='keydown',e.timeStamp);
    },true);
    // Apply mouse motion through the engine sensitivity/scoping code before
    // a click, without a second copy going into SDL's next input batch.
    window.addEventListener('mousemove',e=>{
      if(document.pointerLockElement!==canvas || done || !initialized)return;
      e.stopImmediatePropagation();
      Module._online_look(e.movementX,e.movementY);
    },true);
    for(const type of ['mousedown','mouseup'])window.addEventListener(type,e=>{
      if(!active())return;
      e.stopImmediatePropagation();
      if(e.button===0 || e.button===2)input(e.button===0?'Fire':'Scope',type==='mousedown',e.timeStamp);
    },true);
    window.addEventListener('wheel',e=>{
      if(!active())return;
      e.stopImmediatePropagation();
      e.preventDefault();
      captureEvent(0,-1,-Math.sign(e.deltaY),e.timeStamp);
    },{capture:true,passive:false});
    document.addEventListener('pointerlockchange',()=>{if(!active())clear();});
  }
  function blocked() {
    return state.players[slot].life!==0 || log.history.some(r=>r[6]&(Net.RELOAD|Net.DROP|Net.AID) || r[7]>=0 || r[8]);
  }
  function checkpoint(m) {
    const self=m.players[slot],old=state?.players[slot];
    if(m.me.revision!==Net.VERSION || m.me.motion?.length!==21)
      return finish('Game updated. Refresh to reconnect.');
    const reset=stale || !old || old.sequence!==self.sequence || old.life!==self.life;
    received=performance.now();
    state=m;
    if(reset || log.needsReset(m.me)) {
      stale=false;
      if(!old || old.sequence!==self.sequence)aim(self.yaw,0);
      clear();
    }
    byId('duoWarning').hidden=!m.me.resync;
    log.retire(m.me.ack);
    trace.acknowledge(m,received);
    weapon.update(self,m.me);
    record(m);
    for(const event of m.impacts)if(event[0]>lastImpact) {
      lastImpact=event[0];
      if(impacts.length===64)impacts.shift();
      impacts.push(event);
    }
    update(m);
  }
  function predict(cp,steps,bodies,count,kick,through,max,bodyLimit) {
    const me=state.me,from=me.through,until=Math.max(from,Net.stamp(frameTime)+1);
    if(me.bodies.length>bodyLimit*5)return -1;
    HEAPF32.set(me.motion,cp>>>2);
    HEAPF32.set(me.bodies,bodies>>>2);
    HEAP32[count>>>2]=me.bodies.length/5;
    HEAPF32[kick>>>2]=me.recoil;
    HEAP32[through>>>2]=from;
    if(!started || !from || stale || until-from>max)return 0;
    let k=steps>>>2;
    Net.consume(me.held,log.history,from,until,(slice,row,action)=>{
      displayed=row[0];
      HEAPF32[k++]=row[2];
      HEAPF32[k++]=row[3];
      HEAPF32[k++]=row[4]/100;
      HEAPF32[k++]=row[5]/100;
      HEAPF32[k++]=(row[6]&Net.CROUCH)|(action&Net.JUMP)|(weapon.impulse(slice,from)<<9);
    });
    return until-from;
  }
  function effects(ptr,max) {
    let count=0;
    for(const e of impacts.splice(0,max)) {
      if(state.time-e[1]>350)continue;
      HEAPF32.set(e.slice(2,10),(ptr>>>2)+8*count++);
    }
    return count;
  }
  function rendered() {
    if(!initialized || done)return;
    if(!painted) {
      painted=true;
      socket.send(JSON.stringify({type:'painted'}));
    }
    trace.frame(performance.now(),displayed);
  }
  function pose(slice,x,y,z,kick) { lastPose={slice,x,y,z,kick}; }
  function correction(at,error) {trace.note('correction',at,error,error>.25);}
  function diagnostics() {return {samples:trace.samples.slice(),pose:lastPose,stale,started,
    pending:log.history.length,ack:state?.me.ack,rejected:state?.me.rejected,now:performance.now()};}

  const life=['Active','Down','Out','Extracted','Returning'];
  const local=id=>id===slot ? 0 : id===0 ? slot : id;
  const display=id=>names[id] || 'CPU '+String(id).padStart(2,'0');
  const pins=[], sounds={1:'usp',3:'shotgun',5:'sniper',6:'auto'};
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
    combat.update({players:m.players.map(p=>({id:local(p.id),team:p.team,name:names[p.id]})),rogues});
    for(const [time,kind,actor,target,value,detail] of m.events)
      combat.event(time,kind,local(actor),local(target),value,detail);
    Module.onControl(...m.me.control);
    if(Module.pinned)keys.delete('KeyE');
    if(rogues)Module.onPact(m.me.offer,m.me.partner,names[m.me.offer]);
    if(m.time%500===0 || !initialized || lastHorde!==m.me.hordeAt) soundscape(m,self);
    Module.onRun(m.run);
    Module.onExitOptions(m.mask,m.sites,m.me.known);
    if(m.seats) Field.extraction(m.defense,m.paused,m.open,m.seats-m.winners,m.seats,self.life===3);
    for(const [time,id,sequence,gun,x,y] of m.shots) {
      const p=m.players[id];
      if(p.sequence!==sequence || p.x===undefined)continue;
      remoteShots.add(id);
      if(!sounds[gun])continue;
      Gunfire.play(sounds[gun],false,x-self.x,y-self.y,yaw);
      if(self.team!==p.team)Module.onGunfire(time,x,y,id,self.x,self.y);
    }
    let count=0;
    for(const p of m.players) {
      if(p.id!==slot && p.team===self.team)
        Module.onSquad(count++,display(p.id),life[p.life],Math.ceil(p.returning/1000),
          p.life<2?[p.x,p.y]:null,...(pins[local(p.id)]||[0,0,0]),false);
    }
    Module.onSquadCount(count);
    for(const [x,y] of m.blasts) Gunfire.play('grenade_exp',false,x-self.x,y-self.y,self.yaw);
    const others=m.players.slice(0,names.length).filter(p=>p.id!==slot);
    const other=others[0];
    setText(byId('duoTeam'),others.length===1?display(other.id)+' · '+(!other.connected?'Disconnected':
      self.team===other.team && !other.life ? other.hp+' HP' : life[other.life]):
      (1+others.filter(p=>p.connected).length)+' / '+names.length+' connected');
    setText(byId('personalScore'),(m.me.score?.total||0)+' pts · '+self.kills+' kills · '+self.revives+' revives');
  }

  // Write into the engine's persistent snapshot. Remote poses use delayed
  // samples, while collision proxies always come from the newest checkpoint.
  const {walkers,predators}=BlackwoodDirector.caps;
  const horde=32*16,objects=horde+(walkers+predators)*11,end=objects+112*4;
  const tracks=new Map(),removed=new Set();
  let lastItems=[],previousState,poses,buffer,offset,drawTime=0;
  function record(m) {
    function add(k,x,y,z,angle,identity) {
      let t=tracks.get(k);
      if(!t) { t=new Track();tracks.set(k,t); }
      t.add(m.time,x,y,z,angle,identity);
      t.seen=m.time;
    }
    for(const p of m.players)if(p.id!==slot && p.x!==undefined && p.life<2)
      add(local(p.id)*16,p.x,p.y,p.z,p.yaw,p.sequence*8+p.life);
    for(const w of m.infected)add(horde+w[0]*11,w[1],w[2],w[3],w[4],w[10]*16+w[5]*2+(!w[9]?1:0));
    for(const [k,t] of tracks)if(t.seen!==m.time) {tracks.delete(k);removed.add(k);}
  }
  function frame(ptr,size,y,p,items,len) {
    if(failed && !done) { done=true;socket.close(); }
    if(done || !state)return 0;
    frameTime=performance.now();
    if(started && frameTime-received>12000) {finish('The server stopped responding.');return 0;}
    if(size!==end+3)throw Error('Online renderer version mismatch');
    if(buffer!==HEAPF32.buffer || offset!==ptr) {
      offset=ptr;
      buffer=HEAPF32.buffer;
      poses=new Float32Array(buffer,ptr,size);
    }
    const self=state.players[slot],me=state.me;
    if(initialized && previousState?.players[slot].sequence===self.sequence)aim(y,p);
    initialized=true;
    if(active() && fire && !blocked())weapon.tryShot(Net.stamp(frameTime));
    displayed=me.ack;
    let total=0,ours=0,changed=1;
    for(const k of removed)poses[k]=0;
    removed.clear();
    for(const player of state.players) {
      const k=local(player.id)*16;
      if(player.life<2) {total++;if(player.team===self.team)ours++;}
      if(player.x===undefined || player.life>=2 && player.id!==slot) {poses[k]=0;continue;}
      if(previousState!==state) {
        poses.set([1,player.x,player.y,player.z,player.yaw,+player.moving,player.hp,0,player.life,player.team,
          player.eye,player.gun,player.first,player.second,player.active,player.sequence],k);
      }
      poses[k+7]=+(k?remoteShots.has(player.id):localShot);
    }
    remoteShots.clear();
    localShot=false;
    if(previousState!==state) {
      for(const w of state.infected) {
        const k=horde+w[0]*11;
        poses[k]=1;
        for(let i=5;i<11;i++)poses[k+i]=w[i];
      }
      let count=0;
      const prop=p=>{ if(count<112)poses.set(p,objects+4*count++); };
      if(state.run) {
        if(state.run.time<state.run.publicAt)prop([...state.run.recon,0,-3]);
        prop([...state.run.siren,0,-4]);
      }
      state.props.forEach(prop);
      poses[end]=count;
      poses[end+1]=[1,2,4].indexOf(me.known);
      poses[end+2]=+me.scope;
      if(lastItems.length!==state.items.length || lastItems.some((id,i)=>id!==state.items[i])) {
        for(const id of lastItems)if(id>=0 && id<len)HEAPU8[items+id]=0;
        for(const id of state.items)if(id>=0 && id<len)HEAPU8[items+id]=1;
        lastItems=state.items;
        changed=2;
      }
      previousState=state;
    }
    drawTime=Math.max(drawTime,state.time+Math.min(160,frameTime-received)-80);
    for(const [k,track] of tracks)track.draw(drawTime,poses,k);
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
    Module.onSolo(clock,cue,state.players.length-names.length,ours,total,lastPose?.x??self.x,lastPose?.y??self.y,yaw,state.time,self.hp,me.armour,
      me.name,weapon.ammo,me.reserve,self.life===0,slots,1<<self.active,self.first,self.second,me.grenades,me.lives,me.spread*50);
    return changed;
  }
})();
