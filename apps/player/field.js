// Blackwood Solo. Public opportunities and squad intel come from the server.
const Field = (() => {
  const el = id => document.getElementById(id);
  const mates = new Map(), shots = new Map(), exits = new Map();
  const bearings = ['N','NE','E','SE','S','SW','W','NW'];
  const exitNames = ['Highway Gate','Helipad','Rail Yard'];
  let viewerX, viewerY, confirmedExit, boardingAction;
  const zones = {
    NW:'Cedar Heights', N:'School & clinic', NE:'North Orchard',
    W:'Pine Trail', Central:'Highway approach', E:'Freight Road',
    SW:'Blackwood Dairy', S:'Market Square', SE:'Motor Works'
  };
  function zone(x,y) {
    for(const [a,b,name] of [[512,456,'Highway Gate'],[320,504,'Helipad'],[704,504,'Rail Yard']])
      if(Math.hypot(x-a,y-b)<65) return name;
    const region=BlackwoodDirector.region([x,y]);
    const corner=['NW','NE','SW','SE'].indexOf(region);
    if(corner>=0 && Module.town?.plan) {
      const {districts,orders}=window.blackwoodTown;
      return districts[orders[Module.town.plan].indexOf(corner)];
    }
    return zones[region];
  }
  function point(group,id,type) {
    if(!group.has(id)) {
      const mini = document.createElement('b');
      mini.className = 'pip '+type;
      mini.hidden = true;
      const full = mini.cloneNode();
      el('radar').append(mini);
      el('world').append(full);
      group.set(id,{mini,full});
    }
    return group.get(id);
  }
  const jobs=new Map();
  const names=['North campus','Market Square','Pine Trail','Freight Road','Highway Gate','Helipad','Rail Yard'];
  const terminals=['School','Market','Ranger station','Freight depot'];
  let brief=null;
  function run(data,walk) {
    if(!brief && !data) return;
    brief=data;
    const panel=el('dispatch');
    panel.hidden=!data;
    if(!data) {
      for(const p of jobs.values()) { p.mini.remove(); p.full.remove(); }
      jobs.clear();
      return;
    }
    const {time,publicAt,secured,sounding,ready,opens,expiry,stock}=data;
    const seconds=end=>Math.ceil((end-time)/1000)+'s';
    function mark(name,symbol,show,text,pin=show) {
      const row=panel.querySelector('.'+name);
      row.hidden=!show;
      if(show) {
        const site=data[name+'Site'];
        const location=name==='cache'?names[site]:terminals[site];
        const units=walk?.[name];
        const route=pin && units>=0 ? ' · ~'+units+'u' : '';
        if(name==='cache') row.firstElementChild.textContent=site<4?'+ · Supplies':'+ · Salvage';
        row.lastElementChild.textContent=location+route+' · '+text;
      }
      const p=point(jobs,name,'job '+name);
      p.pos=pin ? data[name] : null;
      for(const dot of [p.mini,p.full]) {
        dot.textContent=symbol;
        dot.classList.toggle('sounding',name==='siren' && sounding>time);
        if(!pin) dot.hidden=true;
      }
    }
    const use=Module.touchMode?'Hold Use':'Hold E';
    mark('recon','R',time<publicAt,secured ?
      'Two exits remain · Public in '+seconds(publicAt) :
      use+' for 5s to rule out one exit · '+seconds(publicAt)+' left',time<publicAt && !secured);
    mark('siren','!',true,sounding>time?'Drawing Walkers · '+seconds(sounding):
      ready>time?'Recharging · '+seconds(ready):use+' for 3s to draw Walkers here for up to 45s.');
    mark('cache','+',opens>time || stock>0,opens>time ? 'Shared supplies open in '+seconds(opens) :
      stock+(stock===1?' item':' items')+' left · '+seconds(expiry)+' · Shared by all survivors.');
  }
  function options(mask, sites, early=false) {
    const confirmed = mask && !(mask & (mask-1));
    confirmedExit = null;
    const names = [];
    sites.forEach(([x,y],i)=>{
      const p = point(exits,i,'candidate');
      const shown = !!(mask & (1 << i));
      p.pos = shown ? [x,y] : null;
      const label = String.fromCharCode(65+i);
      if(shown && confirmed) confirmedExit = p;
      if(!p.full.dataset.name) p.full.dataset.name = exitNames[i];
      if(shown) names.push(label);
      for(const mark of [p.mini,p.full]) {
        mark.hidden = !shown;
        mark.textContent = label;
        mark.classList.toggle('confirmed',!!confirmed);
      }
    });
    // Only hint at candidates. The final in-world waypoint comes from the server.
    el('boarding').hidden=confirmed || !names.length;
    if(!confirmed) {
      el('extraction').hidden=true;
      Module.boardingOpen=false;
      const prompt=early?'Early intel':'Possible exits';
      el('boarding').textContent = names.length ? prompt+' · '+names.join(' / ')+'\n'+(Module.touchMode?'Tap minimap':'Hold Caps Lock for map')+(brief?' & tasks':'') : '';
    }
  }
  // One presentation for the embedded round and the filtered online view.
  // Only the server can advance the clock or open the smaller boarding area.
  function extraction(remainingMs,paused,open,left,seats,escaped) {
    if(!confirmedExit) return;
    const panel=el('extraction');
    panel.hidden=false;
    Module.boardingOpen=open;
    for(const dot of [confirmedExit.full,confirmedExit.mini]) dot.classList.toggle('open',open);
    panel.dataset.phase=open?'open':paused?'paused':'defend';
    const progress=1-remainingMs/60000;
    panel.style.setProperty('--progress',Math.max(0,Math.min(1,progress))*100+'%');
    setText(el('exitLetter'),confirmedExit.full.textContent);
    setText(el('exitName'),confirmedExit.full.dataset.name);
    setText(el('exitSeats'),left+' / '+seats+' seats left');
    setText(el('exitSeconds'),open?(escaped?'':'Green flares'):(paused?'Paused · ':'')+Math.ceil(remainingMs/1000)+'s');
    boardingAction=escaped?'Extracted':open?'Board now':paused?'Return to site':'';
    exitAction();
  }
  function exitAction() {
    const panel=el('extraction');
    if(!confirmedExit || panel.hidden) return;
    const [x,y]=confirmedExit.pos;
    const distance=Math.hypot(viewerX-x,viewerY-y);
    const gap=distance-BlackwoodDirector.defenseRadius;
    const label=Module.boardingOpen ? Math.ceil(distance)+' u' :
      gap>0 ? Math.ceil(gap)+' u' : gap>-4 ? 'At edge' : 'On site';
    setText(el('exitDistance'),Number.isFinite(distance)?' · '+label:'');
    setText(el('exitAction'),boardingAction || (gap<=0?'Hold the area':'Reach the site'));
  }
  // Test the listener when the shot arrives and again while moving. A shot
  // outside earshot must never pop up later when walking into its radius.
  function inEarshot(x,y,listenerX,listenerY) {
    return Math.hypot(x-listenerX,y-listenerY)<Gunfire.range;
  }
  function shot(time,x,y,id,listenerX=viewerX,listenerY=viewerY) {
    if(!inEarshot(x,y,listenerX,listenerY)) return;
    const p = point(shots,id,'shot');
    p.time=time;
    p.pos=[x,y];
  }
  function trimSquad(count) {
    const list=el('squad');
    while(list.children.length>count) {
      const row=list.lastElementChild, p=mates.get(row);
      if(p) { p.mini.remove(); p.full.remove(); p.pin.remove(); mates.delete(row); }
      row.remove();
    }
  }
  function mate(row,pos,state,cx,cy,w,blocked) {
    const p=point(mates,row,'friend');
    if(!p.pin) {
      const number=row.firstChild.textContent;
      p.mini.textContent=p.full.textContent=number;
      p.pin=document.createElement('div');
      p.pin.className='squadPin';
      p.pin.innerHTML='<b></b><span hidden></span>';
      p.pin.firstChild.textContent=number;
      el('squadPins').append(p.pin);
    }
    Object.assign(p,{pos,state,cx,cy,w,blocked});
  }
  function place(p,x,y,inset=0) {
    p.full.hidden = !p.pos;
    if(!p.pos) { p.mini.hidden=true; return; }
    const [a,b] = p.pos, dx=a-x, dy=b-y;
    p.mini.hidden = Math.abs(dx)>120 || Math.abs(dy)>120;
    // Keep letter badges legible at the rim. Preserve exact positions for
    // the defense circle, shot origins and squad badge leaders.
    p.mini.style.left = Math.max(inset,Math.min(100-inset,50+dx/2.4))+'%';
    p.mini.style.top = Math.max(inset,Math.min(100-inset,50+dy/2.4))+'%';
    p.full.style.left = a*100/1024+'%';
    p.full.style.top = b*100/1024+'%';
  }

  function guideExit(x,y) {
    const edge=el('exitBearing');
    edge.hidden=!confirmedExit || !confirmedExit.mini.hidden;
    if(edge.hidden) return;
    const dx=confirmedExit.pos[0]-x, dy=confirmedExit.pos[1]-y;
    // Leave extra room for the north label when the exit is straight ahead on the map.
    const radius=dy<0 && Math.abs(dx)<.34*Math.abs(dy) ? 31 : 39;
    const scale=radius/Math.max(Math.abs(dx),Math.abs(dy));
    edge.style.left=(50+dx*scale)+'%';
    edge.style.top=(50+dy*scale)+'%';
    edge.style.setProperty('--turn',Math.atan2(dx,-dy)+'rad');
    if(edge.textContent!==confirmedExit.mini.textContent) edge.textContent=confirmedExit.mini.textContent;
  }

  // Keep the three small identifiers separate, including when the squad
  // stacks on the same doorway or is behind the camera.
  function separate(used,x,y,gapX,gapY,origin=50,overhead=false) {
    const side=y<origin?-1:1;
    const offsets=overhead ? [0,-1,-2,-3,1,2,3] : [0,side,-side,2*side,-2*side,3*side,-3*side];
    for(const offset of offsets) {
      const next=y+offset*gapY;
      if(next<4 || next>96 || used.some(q=>Math.abs(x-q.x)<gapX && Math.abs(next-q.y)<gapY-.01)) continue;
      y=next;
      break;
    }
    used.push({x,y});
    return y;
  }
  // A short leader preserves the actual map location when nearby badges overlap.
  function badge(dot,used,x,y,gap,origin) {
    const top=separate(used,x,y,gap,gap,origin);
    dot.style.top=top+'%';
    dot.classList.toggle('shifted',top!==y);
    if(top!==y) {
      dot.style.setProperty('--line',Math.abs(top-y)+'cqw');
      dot.classList.toggle('above',top<y);
    }
  }
  function locate(p,x,y,pins,radar,map) {
    place(p,x,y);
    const {pin,pos,state,cx,cy,w,blocked}=p;
    pin.hidden=!pos;
    if(!pos) return;
    const down=state==='Down';
    for(const dot of [p.mini,p.full,pin]) dot.classList.toggle('down',down);
    const dx=pos[0]-x, dy=pos[1]-y;
    if(!p.mini.hidden) badge(p.mini,radar,50+dx/2.4,50+dy/2.4,9.5,50);
    badge(p.full,map,pos[0]/10.24,pos[1]/10.24,3.6,y/10.24);

    const front=w>.01, nx=front?cx/w:0, ny=front?cy/w:0;
    const edge=!front || Math.abs(nx)>.93 || Math.abs(ny)>.89;
    let left=50+50*nx, top=50-50*ny-2.4;
    if(edge) {
      // Behind the camera the perspective divide mirrors left and right.
      // Use the sign of clip X and guide the turn along the bottom edge.
      const angle=front?Math.atan2(-cy,cx):Math.atan2(-w,cx);
      const horizontal=Math.cos(angle), vertical=Math.sin(angle);
      const scale=1/Math.max(Math.abs(horizontal),Math.abs(vertical),.001);
      left=50+horizontal*scale*(down?44:47);
      top=50+vertical*scale*40;
      if(left>80 && top<43) top=43;
      if(left<22 && top<15) top=15;
      if((left<23 || left>77) && top>80) top=80;
      pin.style.setProperty('--turn',(angle*180/Math.PI-90)+'deg');
      if(down) pin.style.setProperty('--arrow','"'+['→','↘','↓','↙','←','↖','↑','↗'][(Math.round(angle*4/Math.PI)+8)%8]+'"');
    }
    pin.classList.toggle('edge',edge);
    pin.classList.toggle('faint',blocked && !down && !edge);
    const label=pin.lastChild;
    label.hidden=!down;
    if(down) {
      const text='+ '+Math.round(Math.hypot(dx,dy))+' u';
      if(label.textContent!==text) label.textContent=text;
    }
    left=Math.min(down?94:98,Math.max(down?6:2,left));
    top=separate(pins,left,Math.max(5,Math.min(93,top)),down?9:4,4.5,50,!edge);
    pin.style.left=left+'%';
    pin.style.top=top+'%';
  }
  function update(x,y,yaw,time) {
    viewerX=x;
    viewerY=y;
    roundTime=time;
    if(match?.outcome==='Interrupted') telemetry.frame(document.hidden ? null : performance.now());
    el('field').hidden=false;
    el('terrain').style.transform='translate('+(-x*100/1024)+'%,'+(-y*100/1024)+'%)';
    el('radarPlayer').style.setProperty('--yaw',yaw+'deg');
    const heading=bearings[(Math.round(yaw/45)%8+8)%8];
    if(el('bearing').textContent!==heading) el('bearing').textContent=heading;
    const name=zone(x,y);
    if(el('zone').textContent!==name) el('zone').textContent=name;
    for(const p of exits.values()) place(p,x,y,p===confirmedExit ? 0 : 6);
    guideExit(x,y);
    if(confirmedExit) exitAction();
    for(const p of jobs.values()) place(p,x,y,7);
    const pins=[{x:50,y:50}], radar=[{x:50,y:50}], map=[{x:x/10.24,y:y/10.24}];
    for(const p of mates.values()) locate(p,x,y,pins,radar,map);
    for(const [id,p] of shots) {
      if(time-p.time>=4000 || !inEarshot(p.pos[0],p.pos[1],x,y)) {
        p.full.remove();
        p.mini.remove();
        shots.delete(id);
      } else place(p,x,y);
    }
  }

  const prefix='blackwood.director.v1.';
  const telemetry=BlackwoodTelemetry.create();
  const graphics=BlackwoodGraphics.create();
  let roundTime=0;
  function renderFrame(start,sim,visibility,terrain,props,actors,items,end,x,y,z,yaw,pitch,draws,vertices,models,rejected,model,ray=props,...lod) {
    if(document.hidden || (match && match.outcome!=='Interrupted')) return;
    const world=window.OUTBREAK_DIRECTOR?.world;
    const text=graphics.frame({start,x,y,z,yaw,pitch,draws,vertices,models,rejected,model,
      time:roundTime,zone:zone(x,y),infected:world ? world.walkers+world.predators : 0,
      costs:[sim-start,visibility-sim,terrain-visibility,props-terrain,actors-ray,items-actors,end-items,ray-props],lod});
    const meter=el('fpsMeter');
    if(text && !meter.hidden) meter.textContent=text;
  }
  let match, lastSave=-Infinity, logSize=0;
  function runEvent(time,kind,who,site,value) {
    if(!match || match.outcome!=='Interrupted') return;
    const item=['pistol','rifle','grenade','medicine','helmet','armour','sniper'][value-3];
    const action={
      ops:'Recon at '+terminals[site]+', siren at '+terminals[value],
      cache:'Emergency supplies at '+names[site],salvage:'Abandoned supplies at '+names[site],
      taken:'Collected '+item+' at '+names[site],empty:'Cache empty at '+names[site],
      expired:'Cache expired at '+names[site]+' with '+value+' items',
      recon:'Secured recon at '+terminals[site]+' for '+(['Red','Blue','Green','Gold'][value] || 'Rogue'),
      siren:'Activated '+terminals[site]+' siren for '+Math.ceil(value/1000)+'s',
      quiet:terminals[site]+' siren stopped · '+value+' Walker redirects'
    }[kind];
    const actor=who<0?'':who===0?'You · ':'CPU '+String(who).padStart(2,'0')+' · ';
    (match.opportunities??=[]).push(time+'ms · '+actor+action);
  }
  function append(line) {
    match.log.push(line);
    logSize+=line.length;
    // Retain aggregate metrics for the full round, even when very frequent
    // updates need to displace old snapshots from the five-round cache.
    while(logSize>260000) {
      logSize-=match.log.shift().length;
      match.omitted++;
    }
  }
  function keys() {
    return Object.keys(localStorage).filter(k=>k.startsWith(prefix)).sort().reverse();
  }
  function save() {
    if(!match) return;
    try {
      const key=prefix+match.start;
      const old=keys().filter(k=>k!==key);
      const review=telemetry.summary();
      if(match.opportunities?.length) review.text+='\n\nMAKE THE RUN\n'+match.opportunities.join('\n');
      const canvas=el('canvas');
      review.graphics=graphics.summary(canvas.width+'×'+canvas.height);
      const data=JSON.stringify({...match,review});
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
  document.addEventListener('visibilitychange',()=>{
    telemetry.frame(null);
    graphics.reset();
    if(document.hidden && match?.outcome==='Interrupted') save();
  });
  function showScore(final) {
    const {rows,mvp,squads}=telemetry.scores();
    const you=rows.find(r=>r.id===0);
    if(!you) return;
    const count=(n,label)=>n+' '+label+(n===1?'':'s');
    el('personalScore').textContent=you.total+' pts · '+count(you.kills,'kill')+' · '+count(you.revives,'revive');
    if(!final) return;
    const report=el('afterAction');
    report.replaceChildren();
    function line(parent,tag,text) {
      const child=document.createElement(tag);
      child.textContent=text;
      parent.append(child);
      return child;
    }
    line(report,'strong',you.total+' POINTS');
    line(report,'div',you.kills+' infected killed · '+count(you.headshots,'fatal headshot')+' · '+count(you.revives,'revive'));
    const table=line(report,'dl','');
    for(const [category,value] of Object.entries(you.points)) {
      line(table,'dt',category);
      line(table,'dd',value);
    }
    line(report,'div','MVP · '+(mvp||'No survivors extracted'));
    if(squads.length) line(report,'div',(match?.rogues?'Extracted · ':'Squads · ')+squads.map(s=>s.name+' '+s.total).join(' / '));
  }
  function buildInfo() {
    return {engine:globalThis.soloEngineBuild || 'unknown',web:globalThis.soloWebBuild || 'unknown'};
  }
  function report({state,world,decisions,accepted,caps}) {
    if(!match) match={start:Date.now(),rogues:state.rogues,build:buildInfo(),seed:state.seed,rolls:state.rolls,caps,outcome:'Interrupted',log:[],omitted:0};
    if(match.outcome!=='Interrupted') return;
    if(!document.hidden) graphics.director(world,accepted);
    telemetry.report({state,world,decisions,accepted,caps});
    match.time=state.timeMs;
    showScore(state.phase==='Results');
    const winners=state.players.filter(p=>p.life==='extracted');
    const escaped=winners.some(p=>p.id===0);
    const offer=state.extraction;
    const details=[];
    const arc=state.match;
    if(arc) details.push(arc.beat+(arc.mode?' / '+arc.mode:'')+' · '+arc.left+' remaining in '+arc.teams+' groups');
    if(offer) {
      const left=offer.seats-winners.length;
      if(state.phase==='Results') el('extraction').hidden=true;
      else extraction(offer.remainingMs,offer.paused,offer.remainingMs===0,left,offer.seats,escaped);
      if(!match.offer) {
        match.offer=offer;
        details.push('Capacity set for '+offer.alive+' survivors in '+offer.teams+' groups');
      }
      details.push(winners.length+'/'+offer.seats+' extracted, '+(offer.paused?'defense paused, '+offer.remainingMs+'ms left':offer.boarding?'boarding at '+offer.boarding+'ms':'awaiting approach'));
    }
    if(world.retired?.length) details.push('Retired far from survivors '+world.retired.map(a=>a.kind+' #'+a.id).join(', '));
    const lines=decisions.map(d=>{
      const r=state.regions[d.region];
      const context=r ? d.region+' '+r.active.length+' active/'+r.squads.length+' groups/'+r.shots15s+' shots/'+r.downed+' down/'+r.reviving+' reviving/'+(world.local[d.region]||0)+' threatening/'+(world.inbound?.[d.region]||0)+' inbound '+
        (r.fire ? (r.fire.ms/1000).toFixed(1)+'s sustained fire ' : '') : '';
      const plan=d.commands.map(c=>c.type+' '+(c.kind||'')+' '+(c.sites?.length??c.walkers?.length??c.initialTarget)).join(', ');
      const done=accepted.filter(a=>a.region===d.region && a.event===d.event).map(a=>a.kind);
      const counts=[...new Set(done)].map(k=>k+' '+done.filter(v=>v===k).length);
      const p=d.pace;
      const pace=p ? p.beat+' ('+p.reason+') '+p.armed+'/'+p.total+' armed, '+p.lowAmmo+' low ammo, '+
        p.moving+' moving, '+p.caches+' pickups, '+p.pvp+' PvP damage, target bias '+p.goalDelta+' · ' : '';
      const lane=['E','S','W','N'], a=d.approach;
      const approach=d.march ? 'via '+d.march.via.map(Math.round)+' to '+d.march.end.map(Math.round)+', escape '+lane[d.march.escape]+' · ' :
        a ? 'main '+lane[a.primary]+', escape '+lane[a.escape]+', E/S/W/N '+a.counts.join('/')+' · ' : '';
      return context+pace+approach+(d.tactic?d.tactic+' · ':'')+(d.goal ? 'target '+d.goal+' ' : '')+d.event+' ('+d.reason+')'+(plan?' planned '+plan+' accepted '+(counts.join(', ')||'none'):'');
    });
    append(state.timeMs+'ms '+state.phase+' | '+world.walkers+' walkers, '+world.predators+' predators | '+details.concat(lines).join(' | '));
    if(state.phase==='Results') {
      match.outcome=!winners.length?'Nobody extracted':
        (escaped?'You escaped':'You missed extraction')+' · '+winners.length+' extracted';
      if(winners.length) append('Extracted '+winners.map(p=>p.id===0?'You':'CPU '+String(p.id).padStart(2,'0')).join(', '));
      save();
      el('outcome').textContent=match.outcome;
      el('result').textContent=escaped?'You win':winners.length?'You lose':'Everyone loses';
      if(document.pointerLockElement) document.exitPointerLock();
      mobileControls?.stop();
      el('results').showModal();
    } else if(match.time-lastSave>=5000) save();
  }
  function history() {
    const list=el('rounds'), log=el('log'), copy=el('copyLog');
    let section=el('reportSection');
    if(!section) {
      section=document.createElement('select');
      section.id='reportSection';
      section.setAttribute('aria-label','Report section');
      list.after(section);
    }
    list.replaceChildren();
    section.replaceChildren();
    section.hidden=true;
    log.value='No Blackwood rounds saved yet.';
    list.onchange=()=>{
      const {start,rogues,build,seed,rolls,caps,outcome,log:lines,review,omitted,opportunities}=JSON.parse(localStorage.getItem(list.value));
      const header=[(rogues?'Blackwood Rogues | ':'Blackwood solo | ')+new Date(start).toISOString()+' | '+outcome,JSON.stringify({seed,rolls,caps}),
        build ? 'Build · engine '+build.engine+' | web '+build.web : 'Build · not recorded'];
      const raw=['Population before orders. Shots cover the last 15 seconds.',
        ...(omitted?[omitted+' earlier snapshots omitted']:[]),...lines].join('\n');
      section.replaceChildren();
      section.hidden=!review;
      if(review) {
        section.add(new Option('Complete report','all'));
        section.add(new Option('Round review','summary'));
        section.add(new Option('Director decisions','decisions'));
        if(opportunities?.length) section.add(new Option('Make the Run','run'));
        if(review.cpu) section.add(new Option('CPU decisions','cpu'));
        if(review.graphics) section.add(new Option('Graphics performance','graphics'));
        review.histories.forEach((p,i)=>section.add(new Option(p.label,String(i))));
      }
      section.onchange=()=>{
        const key=section.value;
        const text=!review || key==='decisions' ? raw : key==='summary' ? review.text :
          key==='run' ? opportunities.join('\n') : key==='cpu' ? review.cpu :
          key==='graphics' ? review.graphics :
          key==='all' ? [review.text,...(review.cpu?[review.cpu]:[]),...(review.graphics?[review.graphics]:[]),'SURVIVOR HISTORIES',...review.histories.map(p=>p.text),'DIRECTOR DECISIONS',raw].join('\n\n') :
          review.histories[Number(key)].text;
        log.value=[...header,text].join('\n');
        log.scrollTop=0;
        copy.textContent='Copy log';
      };
      section.onchange();
    };
    try {
      for(const k of keys()) {
        try {
          const {start,rogues,outcome,log:lines}=JSON.parse(localStorage.getItem(k));
          if(Array.isArray(lines)) list.add(new Option(new Date(start).toLocaleString()+(rogues?' · Rogues · ':' · ')+outcome,k));
        } catch { /* A damaged entry should not hide earlier reports. */ }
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
  return {buildInfo,renderFrame,directorTiming:graphics.directorTiming,update,trimSquad,mate,shot,report,history,options,extraction,run,runEvent,cpu:telemetry.cpu,event:telemetry.event,loadout:telemetry.loadout};
})();
