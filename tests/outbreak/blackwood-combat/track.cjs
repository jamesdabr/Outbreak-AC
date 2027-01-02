// Motion and sound enter via ordinary room inputs. No position or alert
// writes after staging. Distances use the horizontal plane in world units.
'use strict';
const fs=require('node:fs'), path=require('node:path'), assert=require('node:assert/strict');
const {observe}=require('../../../apps/player/director.js');
const [folder,seeds,only]=process.argv.slice(2);
const create=require(path.resolve(folder,'gameplay.cjs'));
const map=fs.readFileSync(path.join(folder,'checkpoint.cgz'));
const routes=fs.readFileSync(path.join(folder,'checkpoint.routes'));
const dist=(a,b)=>Math.hypot(a.x-b.x,a.y-b.y);
const round=n=>Math.round(n*100)/100;
const xy=p=>[round(p.x),round(p.y)];

function scenarios(j) {
  const lane={w:[500,574+j],p:[[520,574+j]]};
  const school={w:[422+j,272],p:[[422+j,237]]};
  const choice={w:school.w,p:[[422+j,254],[450+j,272]],stalker:true,end:1500};
  const far={w:[510,574+j],p:[[562,574+j],[450,574+j]],stalker:true,end:500};
  const crossing={w:[512,574+j],p:[[500,556+j]],move:t=>t<1250 ? 90 : null};
  return {
    front:lane, behind:{...lane,yaw:270},
    inside:{...lane,p:[[547,574+j]],end:12000},
    outside:{...lane,p:[[550,574+j]],end:500},
    approach:{...lane,p:[[554,574+j]],move:t=>t<850 ? 270 : null},
    flee:{...lane,p:[[536,574+j]],move:t=>t<1850 ? 90 : null,end:12000},
    silent:school, gun:{...school,fire:1000}, 'gun-far':{...school,w:[422+j,282],fire:1000},
    doorway:{w:[440+j,264],p:[[440+j,230]]},
    corner:{w:[440+j,264],p:[[440+j,236]],move:t=>t>=250 && t<1000 ? 270 : null},
    alley:{w:[402+j,219],p:[[402+j,249]],move:t=>t<1300 ? 0 : null},
    freight:{w:[684+j,473],p:[[704+j,456]],fire:1000},
    roof:{w:[692+j,504],p:[[692+j,495]],roof:[692+j,480],move:t=>t>=4200 && t<5150 ? 180 : null,end:12000},
    pack:{...lane,end:4500,extra:[[520,556+j],[520,587+j],[540,574+j]],move:t=>t<600 ? 90 : null},
    'freight-door':{w:[704+j,480],p:[[704+j,456]]},
    'two-routes':{w:[686+j,513],p:[[686+j,489]],fire:1000},
    'low-wall':{w:[336+j,482],p:[[336+j,503]]},
    'crate':{w:[492,563+j],p:[[472,563+j]],fire:1000},
    'bus':{w:[407+j,302],p:[[407+j,280]],fire:1000,end:12000},
    'emerge':{...school,move:t=>t>=1500 && t<2450 ? 90 : t>=2550 && t<3700 ? 180 : null},
    switch:{...lane,p:[[513,574+j],[483,574+j]],move:t=>t<1100 ? 90 : null},
    crossing, intercept:{...crossing,wave:true},
    'stalker-alone':choice,
    'stalker-far':far,
    'stalker-beyond':{...far,p:[...far.p,[581,574+j]]},
    'stalker-hidden':{...choice,p:[...choice.p,[422+j,237]]},
    'stalker-visible':{...choice,p:[...choice.p,[409+j,264]]},
    'walker-hidden':{...choice,stalker:false,p:[...choice.p,[422+j,237]]}
  };
}

async function run(name,s,seed,roll) {
  let ms=0,start=0,slot,prior,lastFocus=-1,wasStalled=false;
  const r={case:name,seed,actor:s.stalker?'Stalker':'Walker',wave:!!s.wave,acquire:null,
    first:null,loss:null,reacquire:null,switches:0,shot:null,heard:null,reached:null,
    attempt:null,hit:null,attempts:0,hits:0,focusMs:0,memoryMs:0,leadMs:0,
    detourMs:0,graphMs:0,retries:0,travel:0,stalls:[],trace:[]};
  Date.now=()=>1760000000000+seed*1000000+ms;
  function event(t,k,a,b,v) {
    if(k==='roundFired') r.shot=t-start;
    if(s.extra && k==='damage' && a<0) r.packHits++;
    if(slot===undefined || a!==-slot-1) return;
    if(k==='attempt') { r.attempt??=t-start; r.attempts++; }
    if(k==='damage') { r.hit??=t-start; r.hits++; }
    if(k==='stall') { r.stalls.push([t-start,v]); wasStalled=true; }
  }
  const d=observe(()=>{},()=>roll);
  const g=await create({print(){},requests:[-1,-1,-1],onPact(){},onSoloEvent:event,
    director:{...d,plan(sample){d.plan(sample);return 0;}}});
  g.FS.mkdirTree('/outbreak/packages/maps');
  g.FS.writeFile('/outbreak/packages/maps/blackwood_checkpoint.cgz',map);
  g.FS.writeFile('/outbreak/checkpoint.routes',routes);
  assert.equal(g._match_init(0,3),1);
  ms=start=g._match_tick();
  assert(g._downed_setup((1<<s.p.length)-1)>0);
  s.p.forEach(([x,y],i)=>assert.equal(g._downed_player(i,x,y,100,i%2),1,name+' survivor '+i));
  if(s.roof) assert.equal(g._track_roof(...s.roof),1,name+' roof');
  if(s.extra) {
    s.extra.forEach((p,i)=>assert.equal(g._downed_walker(i+1,...p),1,name+' pack '+i));
    r.peakSectors=0; r.packHits=0;
  }
  slot=g._track_stage(...s.w,s.yaw??90,roll,+!!s.stalker,+!!s.wave);
  assert(slot>=0,name+' placement '+slot);
  function read(t) {
    g._track_read(slot,s.p.length);
    const w=g.tracker, p=w.people[0], gap=dist(w,p);
    if(s.extra) {
      const sectors=new Set();
      const mark=v=>{
        if(dist(v,p)<=12 && v.focus===0)
          sectors.add((Math.round(2*Math.atan2(v.y-p.y,v.x-p.x)/Math.PI)+4)%4);
      };
      mark(w);
      for(let i=1;i<=s.extra.length;i++) { g._track_read(i,1); mark(g.tracker); }
      r.peakSectors=Math.max(r.peakSectors,sectors.size);
    }
    if(!prior) {
      r.initialSight=w.seen; r.initialGap=round(gap); r.closest=gap;
      r.initialPlayers=w.people.map(xy);
    } else {
      r.travel+=dist(w,prior);
      r.closest=Math.min(r.closest,gap);
      if(w.focus>=0) {
        if(r.acquire===null) { r.acquire=t; r.first=w.focus; r.detectGap=round(dist(prior,prior.people[w.focus])); }
        if(lastFocus>=0 && w.focus!==lastFocus) r.switches++;
        if(r.loss!==null) r.reacquire??=t;
        lastFocus=w.focus;
        r.focusMs+=50;
        if(!s.stalker && gap>6 && w.node<0 && !w.turns && Math.hypot(w.ax-w.tx,w.ay-w.ty)>.25) r.leadMs+=50;
      } else {
        if(prior.focus>=0) r.loss??=t;
        if(w.alert) r.memoryMs+=50;
      }
      if(w.heard>0) r.heard??=t;
      if(w.turns) r.detourMs+=50;
      if(w.node>=0) r.graphMs+=50;
      if(w.retry>prior.retry) r.retries++;
      if(gap<=3 && Math.abs(w.z-p.z)<2 && (w.seen&1)) r.reached??=t;
    }
    if(!prior || t%500===0 || prior.focus!==w.focus || prior.seen!==w.seen ||
       prior.alert!==w.alert || prior.node!==w.node || prior.turns!==w.turns ||
       wasStalled || t===r.attempt || t===r.hit || t===r.heard || process.env.TRACE)
      r.trace.push([t,...xy(w),...xy(p),w.seen,w.focus,w.alert?round(w.tx):null,w.alert?round(w.ty):null,
        w.alert?round(w.ax):null,w.alert?round(w.ay):null,w.node,w.turns,+wasStalled,round(w.z),round(p.z)]);
    prior=w;
    wasStalled=false;
  }
  read(0);
  while(ms-start<(s.end??9000)) {
    const t=ms-start, yaw=s.move?.(t);
    g._match_input(0,+(yaw!=null),0,yaw??180,45,+(s.fire===t),-1,0);
    ms=g._match_tick();
    assert.equal(ms-start,t+50,name+' clock');
    read(t+50);
    if(r.hit!==null) break;
  }
  if(s.fire!=null) assert(r.shot!==null,name+' no shot');
  r.elapsed=ms-start;
  r.travel=round(r.travel); r.closest=round(r.closest);
  r.finalGap=round(dist(prior,prior.people[0]));
  r.efficiency=(!s.move && s.p.length===1 && r.hit && r.travel) ?
    round((r.initialGap-r.finalGap)/r.travel) : null;
  console.log(JSON.stringify(r));
}

(async()=>{
  for(const seed of seeds.split(',').map(Number)) {
    const roll=Math.imul(seed+1,2654435761)>>>0;
    const cases=scenarios(roll/4294967296*1.4-.7);
    assert(!only || Object.hasOwn(cases,only),'unknown case '+only);
    for(const name of only?[only]:Object.keys(cases)) await run(name,cases[name],seed,roll);
  }
})().catch(e=>{console.error(e);process.exitCode=1;});
