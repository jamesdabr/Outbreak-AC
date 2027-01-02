// Phone controls own their pointers until release, even when a thumb crosses
// another button. Use the same actions as the desktop client in both modes.
const TouchControls=(()=>{
  const codes={KeyW:119,KeyA:97,KeyS:115,KeyD:100,KeyC:99,KeyE:101,KeyF:102,
    KeyR:114,KeyG:103,Space:32,Fire:-1,Scope:-3,Digit1:49,Digit2:50,Digit3:51,Digit4:52};
  const directions=['KeyW','KeyS','KeyA','KeyD'];
  function create(game,engine) {
    const el=id=>document.getElementById(id);
    const root=el('touch'), pad=el('movePad'), knob=el('moveKnob'), use=el('touchUse');
    const menu=el('touchMenu'), map=el('world'), roster=el('roster');
    const pointers=new Map(), held=new Set();
    let pane='',crouch=false,ready=false,live=false,aid=false,scoped=false;
    const slots=Array.from(el('slots').querySelectorAll('span'));
    slots.forEach((slot,i)=>{ slot.dataset.control='Digit'+(i+1); });
    for(const [id,control] of [['field','map'],['clock','score'],['pactOffer','pact']])
      el(id).dataset.control=control;

    function send(code,down) {
      if(held.has(code)===down) return;
      if(down) held.add(code); else held.delete(code);
      if(engine.coop) engine.coop.input(code,down);
      else engine._touch_key(codes[code],+down);
    }
    function tap(code) { send(code,true); send(code,false); }
    function center() {
      pad.style.transform=knob.style.transform='';
      pad.classList.remove('pressed');
    }
    // Online resync also calls this without sending another neutral packet.
    function forget() {
      pointers.clear();
      held.clear();
      center();
      for(const b of game.querySelectorAll('.pressed')) b.classList.remove('pressed');
      crouch=scoped=false;
      el('touchCrouch').setAttribute('aria-pressed','false');
      el('touchScope').setAttribute('aria-pressed','false');
      engine.shakes=0;
      engine.pactRequest=-1;
    }
    function reset() {
      forget();
      if(engine.coop) engine.coop.clear();
      else engine._touch_reset?.();
    }
    function show(next='') {
      reset();
      pane=next;
      game.dataset.pane=next;
      menu.hidden=next!=='menu';
      map.hidden=next!=='map';
      roster.hidden=next!=='score';
      el('touchClose').hidden=next!=='map' && next!=='score';
    }
    function stop() {
      if(!ready) return;
      show();
      ready=false;
      root.hidden=true;
    }
    function moveStick(p,x,y) {
      const dx=x-p.x,dy=y-p.y,r=Math.hypot(dx,dy),scale=Math.min(1,p.radius/(r||1));
      knob.style.transform='translate('+dx*scale+'px,'+dy*scale+'px)';
      // Eight digital directions, matching the movement axes on the wire.
      const limit=Math.max(7,r*.38);
      const active=[-dy>limit,dy>limit,-dx>limit,dx>limit];
      directions.forEach((key,i)=>send(key,active[i]));
    }
    function look(p,e) {
      // Keep the fractional remainder between events. The engine applies
      // the sensitivity setting and reduces it when using the sniper scope.
      p.fx+=(e.clientX-p.x)*4;
      p.fy+=(e.clientY-p.y)*4;
      p.x=e.clientX; p.y=e.clientY;
      const dx=Math.trunc(p.fx),dy=Math.trunc(p.fy);
      p.fx-=dx; p.fy-=dy;
      if(!dx && !dy) return;
      if(engine.coop) engine.coop.look(dx,dy);
      else engine._touch_look(dx,dy);
    }
    function down(e) {
      if(!ready || document.hidden || e.button!==0 || !el('duoLoading').hidden || el('results').open) return;
      const button=e.target.closest('[data-control]');
      let code=button?.dataset.control;
      if(pane==='menu') return; // real buttons in the menu use click
      e.preventDefault();
      if(pane) { show(); return; }
      if(code==='menu' || code==='map' || code==='score') { show(code); return; }
      if(engine.coop && !engine.coop.active()) return;
      engine.touchStarted=true;
      const x=e.clientX,y=e.clientY;
      if(code==='pact') {
        if(engine.rogues && engine.pactOffer>=0) engine.pactRequest=engine.pactOffer;
        return;
      }
      if(code==='use') {
        if(engine.pinned || engine.stalkerState===3) { engine.shakes++; return; }
        code=aid?'KeyF':'KeyE';
      }
      if(code==='Scope') {
        scoped=!scoped;
        send('Scope',scoped);
        button.setAttribute('aria-pressed',String(scoped));
        return;
      }
      if(code==='KeyC') {
        crouch=!crouch;
        tap(code);
        button.setAttribute('aria-pressed',String(crouch));
        return;
      }
      if(button?.classList.contains('empty')) return;
      if(!code) code=x<game.clientWidth*.43 ? 'move' : 'look';
      if([...pointers.values()].some(p=>p.code===code)) return;
      const p={x,y,fx:0,fy:0,code,button};
      pointers.set(e.pointerId,p);
      game.setPointerCapture(e.pointerId);
      if(code==='move') {
        const rect=pad.getBoundingClientRect(),cx=rect.x+rect.width/2,cy=rect.y+rect.height/2;
        p.radius=rect.width*.32;
        if(Math.hypot(x-cx,y-cy)<=rect.width*.58) { p.x=cx; p.y=cy; }
        else pad.style.transform='translate('+(x-cx)+'px,'+(y-cy)+'px)';
        pad.classList.add('pressed');
        moveStick(p,x,y);
      } else if(code!=='look') {
        button.classList.add('pressed');
        send(code,true);
      }
    }
    function move(e) {
      const p=pointers.get(e.pointerId);
      if(!p) return;
      if(p.code==='move') moveStick(p,e.clientX,e.clientY);
      else if(p.code==='look' || p.code==='Fire') look(p,e);
    }
    function up(e) {
      const p=pointers.get(e.pointerId);
      if(!p) return;
      pointers.delete(e.pointerId);
      p.button?.classList.remove('pressed');
      if(p.code==='move') {
        center();
        for(const key of directions) send(key,false);
      } else if(p.code!=='look') send(p.code,false);
    }
    game.addEventListener('pointerdown',down);
    game.addEventListener('pointermove',move);
    game.addEventListener('pointerup',up);
    game.addEventListener('lostpointercapture',up);
    game.addEventListener('pointercancel',up);
    game.addEventListener('contextmenu',e=>e.preventDefault());
    game.addEventListener('touchmove',e=>{if(ready && !menu.contains(e.target)) e.preventDefault();},{passive:false});
    for(const type of ['blur','pagehide','orientationchange','resize'])
      window.addEventListener(type,()=>{if(ready) show();});
    document.addEventListener('visibilitychange',()=>{if(ready && document.hidden) show();});
    el('touchResume').onclick=()=>show();
    el('touchMap').onclick=()=>show('map');
    el('touchScore').onclick=()=>show('score');
    el('touchDrop').onclick=()=>{show();tap('KeyG');};
    el('touchQuit').onclick=()=>el('quit').click();
    el('touchMap').hidden=!engine.checkpoint;
    function update(action,alive,equipped,first,second) {
      if(!ready) return;
      if(live!==!!alive) {
        live=!!alive;
        if(!live) reset();
        el('touchActions').hidden=!live;
      }
      aid=/Hold F to revive|Reviving/i.test(action);
      const pinned=engine.pinned || engine.stalkerState===3;
      const label=pinned?'Break':aid?'Revive':'Use';
      if(use.textContent!==label) use.textContent=label;
      use.classList.toggle('available',pinned || aid || /\[(Hold )?E\]/.test(action));
      const firearm=equipped===1 || equipped===2;
      const sniper=firearm && (equipped===1 ? first : second)===5;
      el('touchReload').hidden=!firearm && engine.checkpoint;
      el('touchScope').hidden=!sniper;
      el('touchDrop').hidden=!firearm;
      if(scoped && (!sniper || action.startsWith('Reloading'))) {
        scoped=false;
        send('Scope',false);
        el('touchScope').setAttribute('aria-pressed','false');
      }
    }
    return {start(){ready=true;root.hidden=false;},update,stop,forget};
  }
  function prompt(text) {
    return text.replaceAll('[Hold E]','Hold Use ·').replaceAll('[E]','Tap Use ·')
      .replace('Hold F to revive','Hold Revive').replace('Mouse 1','Fire')
      .replace('Esc to leave','Menu to leave');
  }
  return {create,prompt};
})();
