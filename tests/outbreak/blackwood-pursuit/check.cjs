'use strict';
const fs=require('node:fs'), path=require('node:path'), assert=require('node:assert/strict');
const {observe}=require('../../../apps/player/director.js');
const out=path.resolve(process.argv[2]), create=require(path.join(out,'pursuit.cjs'));
const towns=new Map();
function loadTown(name){
  if(!towns.has(name)) towns.set(name,{
    map:fs.readFileSync(path.join(out,name+'.cgz')),
    routes:fs.readFileSync(path.join(out,name+'.routes'))
  });
  return towns.get(name);
}
const distance=(a,b)=>Math.hypot(...a.map((v,i)=>v-b[i]));
const round=n=>Math.round(n*100)/100;
const cases=[];
function chase(name,cpu,start,options={}) {
  cases.push({name,cpu,starts:[start],limit:20000,...options});
}
const cue={cue:true};
chase('highway',[508,396,0],[508,366,0]);
chase('highway-reverse',[508,396,0],[508,420,0]);
for(const y of [301.25,302,302.5,303,303.75,303.85,304.05])
  chase('depot-'+y,[311,y,14.4],[311,279,12]);
chase('depot-inset',[311,299.5,12],[303,278,12]);
chase('depot-center',[311,285,12],[311,237,0],cue);
chase('depot-below',[311,285,0],[311,285,12],{...cue,limit:25000});
chase('cart',[299,296,15.4],[319,291,12]);
chase('pine-lip',[100,357,11],[100,340,0],cue);
chase('pine-inset',[100,359,11],[100,346,0],cue);
chase('pine-west',[100,359,11],[78,350,0],cue);
chase('pine-sight',[100,357,11],[100,340,0]);
chase('freight-eight',[872,485,8],[872,468,0],cue);
chase('freight-terrace',[872,534,13],[872,517,0],{...cue,limit:35000});
chase('freight-flank',[872,534,13],[890,527,0],cue);
chase('freight-thirteen',[872,604,13],[872,587,0],{...cue,safe:true,limit:35000});
chase('alternate',[872,604,13],[872,587,0],{second:[846,587,0],limit:9000});
chase('timber',[135,455,4],[135,444,0],cue);
chase('truck',[532,512,7],[545,512,0]);
chase('crate',[551,523,5],[540,523,0]);
chase('crate-drop',[540,523,0],[551,523,5]);
chase('fence',[74,257,0],[74,245,0],cue);
chase('shelter',[485,254.5,1],[485,242,0],cue);
chase('apartment',[98,300,24],[89,252,0],{...cue,limit:35000});
chase('motor-turn',[731,810,12],[731,769,0],cue);
chase('motor-roof',[720,771,24],[731,810,12],cue);
chase('motor-rail',[757,766,26.4],[757,790,24],cue);
chase('bank',[473,598.5,11],[476,606,0],cue);
chase('hollow',[391,504,3],[380,504,0],cue);
chase('hollow-reverse',[404,504,0],[391,504,3],cue);
chase('cross-aisle',[740,912,0],[716,912,0],cue);
chase('bridge-hidden',[167,207,12],[167,207,0],{safe:true,limit:2000});
chase('bridge-cued',[167,207,12],[167,207,0],{...cue,limit:35000});
chase('bridge-rail',[167,213.5,14.4],[202,207,12]);
chase('climb-stairs',[311,240,0],[311,220,0],{...cue,drive:[[311,278]]});
chase('descend-stairs',[311,277,12],[311,295,12],{...cue,drive:[[311,238]]});
chase('repeat',[311,240,0],[290,213,0],{...cue,drive:[[311,276],[311,239],[311,276]]});
chase('perimeter',[543,516,0],[570,544,0],{...cue,drive:[[560,516],[560,530],[543,530],[543,516]]});
chase('rail-close',[311,303.75,14.4],[311,299.9,12]);
chase('rail-dodge',[311,303.75,14.4],[311,299.9,12],{safe:true,limit:850,drive:[[323,303.75]]});
chase('rail-limit-dodge',[311,304.05,14.4],[311,299.99,12],
  {safe:true,limit:1100,moveAt:100,drive:[[323,304.05]]});
chase('rail-corner',[294,302,14.4],[305,280,12]);
chase('behind-screen',[485,254.5,1],[485,249.9,0],{safe:true,limit:1000});
chase('running-rail',[311,303,14.4],[300,279,12],{run:true});
chase('running-pine',[100,359,11],[100,346,0],{...cue,run:true});
const deck=Array.from({length:32},(_,i)=>[301+(i%8)*3,289-Math.floor(i/8)*3,12]);
const road=Array.from({length:48},(_,i)=>[81+(i%12)*3,351-Math.floor(i/12)*3,0]);
chase('pack-rail',[311,303,14.4],null,{starts:deck.slice(0,8),...cue});
chase('crowd-rail',[311,303,14.4],null,{starts:deck,...cue});
chase('crowd-pine',[100,359,11],null,{starts:road,observeUntil:8000,...cue});
chase('crowd-freight',[872,604,13],null,{starts:Array.from({length:8},(_,i)=>[863+i%4*3,586+Math.floor(i/4)*3,0]),...cue,safe:true});
chase('apex-stair',[311,285,12],[311,237,0],{...cue,apex:true});
chase('apex-roof',[720,771,24],[731,810,12],{...cue,apex:true});
// Reserve separate buildings, approaches and terrain for the final comparison.
chase('clinic-lip',[199,225.5,14.4],[211,197,12],{holdout:true});
chase('hayloft',[236,768,12],[257,735,0],{...cue,holdout:true,limit:35000});
chase('sawmill',[98,496,11],[104,498,0],{...cue,holdout:true,limit:35000});

// Dense 421, Clinic garage and its north bridge. The cart screens
// the last few steps to the corner. Stage the two floors separately.
const upper=Array.from({length:24},(_,i)=>[809+(i%6)*3,193+Math.floor(i/6)*3,12]);
const lower=Array.from({length:24},(_,i)=>[785+i%4*3,187+Math.floor(i/4)*3,0]);
const garage={town:'clinic',starts:[...upper,...lower],cue:true,limit:14500};
chase('garage-solo',[797,189,14.4],[812,198,12],{town:'clinic'});
chase('garage-hordes',[797.5,189.5,14.4],null,garage);
chase('garage-corner',[797,189,14.4],null,garage);
chase('garage-offset',[796.6,189.4,14.4],null,garage);
chase('garage-street',[797,189,14.4],null,{...garage,starts:lower,limit:42000});
chase('garage-sight',[798,190,14.4],null,{...garage,starts:lower,cue:false,limit:42000});
chase('garage-overhang',[796.1,188.1,14.4],null,{...garage,limit:10000});
chase('garage-return',[796.1,188.1,14.4],null,{...garage,drive:[[804,190]],moveAt:6000});

// Release control to the production CPU. Test the rail from rest, near
// either edge, and with one or both landing zones occupied.
const pincers=[-1,1].flatMap(k=>[-3,0,3].map(h=>[815+h,171+k*6,12]));
const west=[[801,171,0],[804,171,0],[805,168,0],[805,174,0]];
const east=west.map(([x,y,z])=>[1630-x,y,z]);
for(const [name,x,starts,escape] of [
  ['boxed',815,pincers,'either'],['left',812,pincers,'west'],['right',818,pincers,'east'],
  ['clear',815,pincers.slice(0,3),false],['alone',815,pincers.slice(0,1),false],
  ['busy',815,[...pincers,...west,...east],false],
  ['west-busy',815,[...pincers,...west],'east'],['east-busy',815,[...pincers,...east],'west']
]) chase('jump-'+name,[x,171,12],null,{town:'clinic',starts,escape,limit:3000,observeUntil:3000});

// The same pincer rotated across the east-west bridge on Dense 173.
for(const y of [204,207,210])
  chase('jump-rotated-'+y,[167,y,12],null,{starts:pincers.map(([x,y,z])=>[167+y-171,207+x-815,z]),
    escape:'either',limit:3000,observeUntil:3000});

async function stage(s) {
  let ms=0;
  Date.now=()=>1760000000000+ms;
  const d=observe(()=>{},()=>27), events=[];
  const g=await create({print(){},requests:[-1,-1],onPact(){},
    director:{...d,plan(sample){d.plan(sample);return 0;}},
    onSoloEvent(t,kind,actor,target,value){
      if(actor<0 && ['damage','attempt','stall'].includes(kind)) events.push({t:t-50,kind,actor,target,value});
    }});
  const {map,routes}=loadTown(s.town||'town');
  g.FS.mkdirTree('/outbreak/packages/maps');
  g.FS.writeFile('/outbreak/packages/maps/blackwood_checkpoint.cgz',map);
  g.FS.writeFile('/outbreak/checkpoint.routes',routes);
  assert.equal(g._match_init(0,2),1);
  ms=g._match_tick();
  assert.equal(ms,50);
  if(s.player){
    assert(g._block_prepare(1)>0 && g._block_player(...s.cpu),'player placement '+s.cpu);
    g._pursuit_rifle();
  } else assert(g._pursuit_cpu(2,...s.cpu,+!!s.second),'CPU placement '+s.cpu);
  if(s.second) assert(g._pursuit_cpu(3,...s.second,1),'second CPU placement '+s.second);
  const slots=s.starts.map((p,i)=>{
    const id=g._block_infected(...p,s.apex?-1:i);
    assert(id,'infected placement '+p);
    return id-1;
  });
  if(s.escape!==undefined) g._pursuit_release();
  if(s.run) g._pursuit_run();
  if(s.cue) g._block_noise(...s.cpu);
  function read(){
    g._pursuit_read(slots[0],slots.length);
    return {ms:ms-50,...g.frame};
  }
  return {g,events,read,tick(){ms=g._match_tick();}};
}

async function run(s){
  const {g,events,read,tick}=await stage(s);
  const frames=[read()], waypoints=[...(s.drive||[])];
  let travel=0,still=0,reversals=0,retries=0,delta,acquire=null,lost=0,reacquired=0;
  let f=frames[0];
  while(f.ms<s.limit && f.hp>0 &&
        (f.ms<s.observeUntil || !events.some(e=>e.kind==='damage'))){
    if(waypoints.length && f.ms>=(s.moveAt||0)){
      const [x,y]=waypoints[0], dx=x-f.cpu[0], dy=y-f.cpu[1];
      if(Math.hypot(dx,dy)<1.5) waypoints.shift();
      g._pursuit_drive(+!!waypoints.length,Math.atan2(dx,-dy)*180/Math.PI);
    }
    const prev=f.actors[0];
    tick();
    f=read();
    frames.push(f);
    const w=f.actors[0], step=distance(prev.p,w.p);
    travel+=step;
    if(step<.001 && !w.swing && !w.climb && w.alert) still+=50;
    if(w.retry>prev.retry) retries++;
    if(w.focus>=0 && prev.focus<0) {
      if(acquire!==null) reacquired++;
      acquire??=f.ms;
    }
    if(w.focus<0 && prev.focus>=0) lost++;
    if(step>.01) {
      const dir=w.p.map((n,i)=>(n-prev.p[i])/step);
      if(delta && dir.reduce((sum,n,i)=>sum+n*delta[i],0)<-.8) reversals++;
      delta=dir;
    }
  }
  fs.writeFileSync(path.join(out,s.name+'.json'),JSON.stringify({scenario:s,events,frames}));
  const eventTime=k=>events.find(e=>e.kind===k)?.t??null;
  const result={name:s.name,acquire,lost,reacquired,attempt:eventTime('attempt'),hit:eventTime('damage'),
    travel:round(travel),still,reversals,retries,stalls:events.filter(e=>e.kind==='stall').length};
  console.log(s.name,result.hit,round(travel),still,reversals,retries,result.stalls,
              f.cpu.map(round),f.actors[0].p.map(round),waypoints.length);
  return {result,frames,events,remaining:waypoints.length};
}

function verify(s,{result:r,frames,events,remaining}){
  const all=frames.flatMap(f=>f.actors);
  assert(!all.some(w=>w.invalid),'invalid support or static collision');
  assert(!all.some(w=>w.pull>8.001 || (s.apex && w.climb)),'illegal pull');
  for(let i=1;i<frames.length;i++){
    const actors=frames[i].actors;
    actors.forEach(({p},j)=>{
      const prev=frames[i-1].actors[j];
      assert(Math.abs(prev.p[2]-p[2])<=1.251,'vertical snap');
      if(!s.apex) for(let k=0;k<j;k++){
        const [x,y,z]=actors[k].p;
        if(Math.abs(z-p[2])<5.95) assert(Math.hypot(x-p[0],y-p[1])>=1.99,'crowd overlap');
      }
    });
  }
  if(s.escape!==undefined){
    const jumps=new Set(frames.map(f=>f.jump).filter(Boolean));
    assert.equal(jumps.size,s.escape?1:0,'unexpected jump count');
    if(s.escape){
      assert(frames.some(f=>!f.ground && f.cpu[2]>14.4),'never cleared the rail');
      const landing=frames.find(f=>f.ground && f.cpu[2]===0);
      const offset=s.town==='clinic' ? landing?.cpu[0]-815 : landing?.cpu[1]-207;
      assert(landing && landing.hp>0 && Math.abs(offset)>8,'no street landing');
      if(s.escape!=='either') assert.equal(landing.cpu[0]<815?'west':'east',s.escape);
    } else {
      // Beyond the ends a CPU can walk down the garage stairs normally.
      assert(frames.every(({cpu:[,y,z]})=>y<153 || y>189 || z>=12),'fell from bridge');
    }
    return;
  }
  if(s.name==='garage-overhang' || s.name==='garage-return'){
    assert(frames.some(f=>f.ms<4000 && f.actors.some(w=>w.focus===2)),'never acquired the overhang');
    assert(frames.filter(f=>f.ms>=4000 && f.ms<=6000).every(f=>
      f.actors.every(w=>w.focus<0 && !w.alert)),'horde held an unreachable target');
    if(s.name==='garage-overhang'){
      assert.equal(r.attempt,null,'swipe beyond reach');
      assert.equal(r.hit,null,'damage beyond reach');
      return;
    }
    assert(r.hit>s.moveAt,'did not reacquire after movement');
  }
  if(s.drive) assert.equal(remaining,0,'CPU failed to finish its route');
  if(s.name==='repeat'){
    const levels=frames.map(f=>f.cpu[2]).filter(z=>z===0 || z===12);
    assert.deepEqual(levels.filter((z,i)=>!i || z!==levels[i-1]),[0,12,0,12]);
  }
  if(s.safe){
    assert.equal(r.hit,null,'damage through cover or after dodge');
    if(s.name.endsWith('-dodge')) assert(r.attempt!==null,'expected a committed swipe');
    else {
      assert.equal(r.attempt,null,'invalid attack');
      assert(!all.slice(s.starts.length).some(w=>w.focus>=0 || w.alert || w.climb),
             'retained blocked target or forced climb');
    }
    return;
  }
  const hit=events.find(e=>e.kind==='damage');
  assert(hit,'no contact before timeout');
  assert.equal(hit.target,s.second ? 3 : 2);
  assert(events.some(e=>e.kind==='attempt' && e.actor===hit.actor && e.target===hit.target &&
         hit.t-e.t===(s.apex?2000:400)),'missing windup');
  if(s.second) assert.equal(frames[1].actors[0].focus,3,'inaccessible CPU screened an alternative');
  else {
    const id=s.apex ? 0 : -hit.actor-1;
    assert(frames.find(f=>f.ms===hit.t-50).actors[id].reach,'target out of reach at impact');
  }
  if(s.town==='clinic' && s.starts.length>1){
    const queued=events.filter(e=>e.kind==='stall').map(e=>e.actor);
    assert.equal(new Set(queued).size,queued.length,'same Walker stalled repeatedly');
    assert(!queued.includes(hit.actor),'attacker stalled');
    if(s.starts===lower){
      const attacker=-hit.actor-1;
      assert(frames.some(f=>{
        const [x,,z]=f.actors[attacker].p;
        return x>830 && z>0 && z<12;
      }),'street attacker skipped the east stairs');
    } else if(!s.drive) assert(hit.t<=6000,'crowd failed to close on the corner');
  } else assert.equal(r.stalls,0,'pursuit stalled');
  if(s.starts.length===1) assert(r.reversals<5,'oscillating pursuit');
  if(s.name==='crowd-pine'){
    assert(frames.at(-1).actors.filter(w=>w.p[2]>=10).length>=3,'only the leader got up the bank');
    assert(new Set(events.filter(e=>e.kind==='damage').map(e=>e.actor)).size>=2,'pack failed to follow');
  }
  if(s.name.startsWith('pine-') || s.name==='running-pine'){
    assert(all.some(w=>w.p[0]<90 && w.p[2]>0),'missed lower western courses');
  }
  if(s.name==='sawmill') assert(all.some(w=>w.p[1]>550 && w.p[2]>0),'missed south turn');
  if(s.name==='hollow-reverse') assert(r.travel<20,'unnecessary trip around the bank');
  if(s.name==='rail-corner') assert(all.some(w=>w.turns>0),'missed cart detour');
}

// Replay with the real player input slot. Give the Walker twelve seconds
// to punish a stationary perch, then test whether the player can shoot back.
async function exposure(){
  const results=[];
  for(const name of ['depot-303','depot-303.75','pine-lip','pine-inset']){
    const s=cases.find(c=>c.name===name);
    const {g,tick,events}=await stage({...s,player:true});
    let clear;
    for(let ms=0;ms<=16000;ms+=50){
      g._match_snapshot(0);
      const p=g.world.players[0], w=g.world.infected.find(a=>a[0]===0);
      if(!w || !w[9] || !p.hp || ms===16000){
        results.push({name,ms,clear,hp:p.hp,walker:w?.[9]||0,firstHit:events.find(e=>e.kind==='damage')?.t??null});
        break;
      }
      if(ms===12000){
        clear=g._block_sightline(p.x,p.y,p.z+p.eye,w[1],w[2],w[3]+3.6);
        assert(clear>=0,'gun and sight occlusion disagree');
      }
      if(ms>=12000){
        // Aim through the 1.6 unit shoulder offset at the Walker's chest.
        const x=w[1]-p.x,y=w[2]-p.y,r=Math.max(1.61,Math.hypot(x,y));
        const yaw=Math.atan2(x,-y)-Math.asin(1.6/r);
        const pitch=Math.atan2(w[3]+3.6-p.z-p.eye-1.1,Math.sqrt(r*r-1.6*1.6));
        g._match_input(0,0,0,yaw*180/Math.PI,pitch*180/Math.PI,1,-1,0);
      }
      tick();
    }
  }
  console.log(results);
  fs.writeFileSync(path.join(out,'exposure.json'),JSON.stringify(results,null,2));
  if(process.argv[4]!=='baseline') for(const r of results){
    assert(r.firstHit>0 && r.firstHit<12000,'uncontested firing position '+r.name);
    assert(r.clear && r.hp>0 && !r.walker,'player could not return fire '+r.name);
  }
}

async function bench(){
  const s=cases.find(c=>c.name==='crowd-pine'), moving=process.argv[4]==='moving';
  const runs=[];
  for(let n=0;n<6;n++){
    const {g,tick}=await stage(s);
    assert.equal(g._pursuit_fill(s.starts.length),1536);
    let times=[];
    for(let i=0;i<160;i++){
      // Change the approach cache key every tick in the moving run.
      if(moving && i%8===0) g._pursuit_drive(1,i%16===0 ? 90 : -90);
      const start=performance.now();
      tick();
      if(i>=20) times.push(performance.now()-start);
    }
    g._match_snapshot(0);
    assert.equal(g.world.infected.filter(row=>row[9]>0).length,1536);
    assert.equal(g.world.players[2].z,11,'CPU left the crest');
    times.sort((a,b)=>a-b);
    if(n) runs.push([times[70],times[133],times.reduce((a,b)=>a+b)/times.length]);
  }
  console.log('Tick ms (median, p95, mean)',runs);
  fs.writeFileSync(path.join(out,moving?'timing-moving.json':'timing.json'),JSON.stringify(runs));
}

(async()=>{
  if(process.argv[3]==='exposure') return exposure();
  if(process.argv[3]==='bench') return bench();
  const results=[],errors=[];
  for(const s of cases) {
    if(process.argv[4] && !new RegExp(process.argv[4]).test(s.name)) continue;
    try {
      const trial=await run(s);
      results.push(trial.result);
      if(process.argv[3]!=='baseline') verify(s,trial);
    } catch(e) {console.error(s.name,e.message); errors.push(s.name+' ERROR');}
  }
  if(!process.argv[4]) fs.writeFileSync(path.join(out,'summary.json'),JSON.stringify(results,null,2));
  console.log('Exceptions',errors);
  if(errors.length) process.exitCode=1;
})().catch(e=>{console.error(e);process.exitCode=1;});
