// Blackwood solo. Live map data comes only from squad updates and shot events.
const Field = (() => {
  const el = id => document.getElementById(id);
  const mates = new Map(), shots = new Map();
  const zones = {
    NW:'Cedar Heights', N:'School & clinic', NE:'North Orchard',
    W:'Pine Trail', Central:'Highway approach', E:'Freight Road',
    SW:'Blackwood Dairy', S:'Market Square', SE:'Motor Works'
  };
  function zone(x,y) {
    for(const [a,b,name] of [[512,456,'Highway Gate'],[320,504,'Helipad'],[704,504,'Rail Yard']])
      if(Math.hypot(x-a,y-b)<65) return name;
    return zones[BlackwoodDirector.region([x,y])];
  }
  function point(group,id,type) {
    if(!group.has(id)) {
      const mini = document.createElement('b');
      mini.className = 'pip '+type;
      const full = mini.cloneNode();
      el('radar').append(mini);
      el('world').append(full);
      group.set(id,{mini,full});
    }
    return group.get(id);
  }
  function shot(time,x,y,id) {
    Object.assign(point(shots,id,'shot'),{time,pos:[x,y]});
  }
  function mate(row,pos,state) {
    Object.assign(point(mates,row,'friend'),{pos,state});
  }
  function place(p,x,y) {
    p.full.hidden = !p.pos;
    if(!p.pos) { p.mini.hidden=true; return ''; }
    const [a,b] = p.pos, dx=a-x, dy=b-y, distance=Math.hypot(dx,dy);
    p.mini.hidden = Math.abs(dx)>120 || Math.abs(dy)>120;
    p.mini.style.left = (50+dx*100/240)+'%';
    p.mini.style.top = (50+dy*100/240)+'%';
    p.full.style.left = a*100/1024+'%';
    p.full.style.top = b*100/1024+'%';
    const dir = ['N','NE','E','SE','S','SW','W','NW'][(8+Math.round(Math.atan2(dx,-dy)*4/Math.PI))%8];
    return dir+' '+Math.round(distance)+' u';
  }
  function update(x,y,yaw,time) {
    el('field').hidden=false;
    el('terrain').style.transform='translate('+(-x*100/1024)+'%,'+(-y*100/1024)+'%)';
    el('heading').style.transform='rotate('+yaw+'deg)';
    const name=zone(x,y);
    if(el('zone').textContent!==name) el('zone').textContent=name;
    for(const [row,p] of mates) {
      const label = (p.state==='Active'?'':p.state+' ')+place(p,x,y);
      if(row.lastChild.textContent!==label) row.lastChild.textContent=label;
      for(const dot of [p.mini,p.full]) dot.classList.toggle('down',p.state==='Down');
    }
    for(const [id,p] of shots) {
      if(time-p.time>=4000) {
        p.full.remove();
        p.mini.remove();
        shots.delete(id);
      } else place(p,x,y);
    }
  }

  const prefix='blackwood.director.v1.';
  let match, lastSave=-Infinity;
  function keys() {
    return Object.keys(localStorage).filter(k=>k.startsWith(prefix)).sort().reverse();
  }
  function save() {
    if(!match) return;
    try {
      const key=prefix+match.start;
      const old=keys().filter(k=>k!==key);
      const data=JSON.stringify(match);
      while(true) {
        try { localStorage.setItem(key,data); break; }
        catch(error) {
          if(error.name!=='QuotaExceededError' || !old.length) throw error;
          localStorage.removeItem(old.pop());
        }
      }
      for(const k of old.slice(4)) localStorage.removeItem(k);
      lastSave=match.time;
    } catch(error) { console.warn('Director history unavailable',error); }
  }
  window.addEventListener('pagehide',save);
  function report({state,world,decisions,accepted,caps}) {
    if(!match) match={start:Date.now(),seed:state.seed,rolls:state.rolls,caps,outcome:'Interrupted',log:[]};
    if(match.outcome!=='Interrupted') return;
    match.time=state.timeMs;
    const winners=state.players.filter(p=>p.life==='extracted');
    const escaped=winners.some(p=>p.id===0);
    const offer=state.extraction;
    const details=[];
    if(offer) {
      const left=offer.seats-winners.length;
      const seconds=Math.max(0,Math.ceil((offer.boarding-state.timeMs)/1000));
      const instruction=escaped?'Extracted':!offer.boarding?'Reach the exit':seconds?'Defend exit · '+seconds+'s':'Board now';
      el('boarding').hidden=state.phase==='Results';
      el('boarding').textContent=instruction+'\n'+left+' / '+offer.seats+' seats left';
      if(!match.offer) {
        match.offer=offer;
        details.push('Capacity set for '+offer.alive+' survivors in '+offer.teams+' squads');
      }
      details.push(winners.length+'/'+offer.seats+' extracted, '+(offer.boarding?'boarding at '+offer.boarding+'ms':'awaiting approach'));
    }
    if(world.retired?.length) details.push('Retired far from survivors '+world.retired.map(a=>a.kind+' #'+a.id).join(', '));
    const lines=decisions.map(d=>{
      const r=state.regions[d.region];
      const context=r ? d.region+' '+r.active.length+' active/'+r.squads.length+' squads/'+r.shots15s+' shots/'+r.downed+' down/'+r.reviving+' reviving/'+(world.local[d.region]||0)+' walkers ' : '';
      const plan=d.commands.map(c=>c.type+' '+(c.kind||'')+' '+(c.sites?.length??c.walkers?.length??c.initialTarget)).join(', ');
      const done=accepted.filter(a=>a.region===d.region).map(a=>a.kind);
      const counts=[...new Set(done)].map(k=>k+' '+done.filter(v=>v===k).length);
      return context+d.event+' ('+d.reason+')'+(plan?' planned '+plan+' accepted '+(counts.join(', ')||'none'):'');
    });
    match.log.push(state.timeMs+'ms '+state.phase+' | '+world.walkers+' walkers, '+world.predators+' predators | '+details.concat(lines).join(' | '));
    if(state.phase==='Results') {
      match.outcome=!winners.length?'Nobody extracted':
        (escaped?'You escaped':'You missed extraction')+' · '+winners.length+' extracted';
      if(winners.length) match.log.push('Extracted '+winners.map(p=>p.id===0?'You':'CPU '+String(p.id).padStart(2,'0')).join(', '));
      save();
      el('outcome').textContent=match.outcome;
      el('result').textContent=escaped?'You win':winners.length?'You lose':'Everyone loses';
      if(document.pointerLockElement) document.exitPointerLock();
      el('results').showModal();
    } else if(match.time-lastSave>=5000) save();
  }
  function history() {
    const list=el('rounds'), log=el('log'), copy=el('copyLog');
    list.replaceChildren();
    log.value='No Blackwood rounds saved yet.';
    list.onchange=()=>{
      const {start,seed,rolls,caps,outcome,log:lines}=JSON.parse(localStorage.getItem(list.value));
      log.value=['Blackwood solo | '+new Date(start).toISOString()+' | '+outcome,
        JSON.stringify({seed,rolls,caps}),'Population before orders. Shots cover the last 15 seconds.',...lines].join('\n');
      copy.textContent='Copy log';
    };
    try {
      for(const k of keys()) {
        const {start,outcome}=JSON.parse(localStorage.getItem(k));
        list.add(new Option(new Date(start).toLocaleString()+' · '+outcome,k));
      }
      if(list.length) list.onchange();
    } catch { log.value='Browser storage unavailable.'; }
    copy.disabled=list.disabled=!list.length;
    copy.onclick=async()=>{
      try { await navigator.clipboard.writeText(log.value); copy.textContent='Copied'; }
      catch { log.focus(); log.select(); copy.textContent='Selected · use ⌘C or Ctrl+C'; }
    };
    el('history').showModal();
  }
  return {update,mate,shot,report,history};
})();
