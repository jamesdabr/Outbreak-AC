// One real embedded Squads authority per encounter. The only Director orders
// suppressed are additional spawns. Seed and geometry stay paired across runs.
'use strict';
const fs=require('node:fs'), path=require('node:path'), assert=require('node:assert/strict');
const {observe}=require('../../../apps/player/director.js');
const [folder,seeds,only]=process.argv.slice(2);
const create=require(path.resolve(folder,'gameplay.cjs'));
const map=fs.readFileSync(path.join(folder,'checkpoint.cgz'));
const routes=fs.readFileSync(path.join(folder,'checkpoint.routes'));
const cases={
  east:{},west:{turn:2},south:{turn:1},north:{turn:3},
  close:{range:5},far:{range:34},crate:{x:472,y:563},
  five:{pack:5},ten:{pack:10},twenty:{pack:20},squad:{pack:20,size:4},
  surrounded:{pack:10,ring:true,range:8},retreat:{pack:10,range:9},
  mixed:{pack:5,stalker:true},'squad-mixed':{pack:10,stalker:true,size:4},
  limited:{pack:5,rounds:3,reserve:0},reload:{pack:5,rounds:1},
  sidearm:{pack:5,rounds:1,spare:true},resource:{pack:20,rounds:-1},
  'retreat-large':{pack:20,range:9},'ring-large':{pack:20,ring:true,range:8}
};
const pressure=['twenty','squad','ring-large','retreat-large','resource'];
const runners=process.env.RUNNERS==='1';
const axes=['east','west','south','north'];
const round=x=>Math.round(x*100)/100;

async function run(name,seed,percent) {
  const {size=1,pack=1,x=512,y=570,turn=0,ring=false,range=18,rounds=30,reserve=60,spare=false,stalker=false}=cases[name];
  const rolls=Math.imul(seed+1,2654435761)>>>0;
  let ms=0,start=null,game;
  Date.now=()=>1760000000000+seed*1000000+ms;
  const players=Array.from({length:size},(_,i)=>({
    id:i+3,firstVisible:null,firstShot:null,firstHit:null,firstDamage:null,shots:0,hits:0,
    headHits:0,headKills:0,kills:0,dealt:0,received:0,friendly:0,downs:0,deaths:0,
    choices:0,nonNearest:0,switches:0,retreatShots:0,retreatMs:0,encircledMs:0,
    peakChasing:0,clearMs:0,escaped:false,armedAt:null,travel:0,actions:{},weapons:{},reloads:[]
  }));
  const rec={case:name,seed,percent,size,pack,stalker,players,selected:[],maxSplit:0,splitMs:0,
    firstDamage:null,firstShotHit:false,firstShotHead:false,firstShotRange:null};
  function event(t,k,a,b,v,d) {
    if(start===null) return;
    const p=players[a-3], q=players[b-3], dt=t-start;
    if(k==='roundFired' && p) {
      p.firstShot??=dt;
      p.shots++;
      p.lastShot=t;
      p.weapons[d]=(p.weapons[d]||0)+1;
      game._engage_aim(a);
    }
    if(k==='zombieHit' && p) {
      p.dealt+=v;
      if(p.lastShot===t) {
        p.firstHit??=dt;
        p.hits++;
        if(p.shots===1 && p.id===3) rec.firstShotHit=true;
      }
    }
    if(k==='headshot' && p) p.headKills++;
    if(k==='zombieKill' && p) p.kills++;
    if(k==='damage' && q) {
      if(a<0) {q.received+=v;q.firstDamage??=dt;rec.firstDamage??=dt;}
      else q.friendly+=v;
    }
    if(k==='down' && q) q.downs++;
    if(k==='death' && q) q.deaths++;
    if(k==='cpuArmed' && p) p.armedAt=dt;
    if(process.env.TRACE && ['roundFired','zombieHit','damage','death','down'].includes(k))
      console.error(name,dt,k,a,b,v,d);
  }
  function aim(id,target,closest,near,kind,dist,fallback) {
    const p=players[id-3];
    if(p.shots===1 && id===3) rec.firstShotRange=round(dist);
    if(fallback) p.retreatShots++;
    if(target<0) return;
    p.firstTargetKind??=kind;
    if(kind===1) p.stalkerShots=(p.stalkerShots||0)+1;
    if(near>1 && closest>=0) {p.choices++; if(target!==closest) p.nonNearest++;}
    if(p.target!==undefined && target!==p.target) p.switches++;
    p.target=target;
    if(process.env.TRACE) console.error(name,ms-start,'aim',id,target,closest,near,kind,round(dist),fallback);
  }
  function sample(id,x,y,closest,distance,chasing,sides,gun,reload,fallback) {
    const p=players[id-3], dt=ms-start;
    if(closest>=0) p.firstVisible??=dt;
    if(p.pos) p.travel+=Math.hypot(x-p.pos[0],y-p.pos[1]);
    p.pos=[x,y];
    p.sampleAt=dt;
    if(reload && !p.reload) p.reloads.push([dt,null]);
    if(!reload && p.reload) p.reloads.at(-1)[1]=dt;
    p.reload=reload;
    if(dt===0) return;
    p.peakChasing=Math.max(p.peakChasing,chasing);
    if(fallback) p.retreatMs+=50;
    if(sides===15) p.encircledMs+=50;
    if(chasing || distance<15) p.clearMs=0;
    else if(p.retreatMs) p.clearMs+=50;
    if(p.clearMs>=3000) p.escaped=true;
    if(p.action) p.actions[p.action]=(p.actions[p.action]||0)+50;
  }
  const director=observe(()=>{},()=>rolls);
  game=await create({print(){},printErr(m){if(!m.includes('emscripten GL emulation')) console.error(m);},requests:[-1,-1,-1],onPact(){},onSoloEvent:event,aim,sample,
    onImpact(t,id,slot,gen,dx,dy,dz,side,head) {
      const p=players[id-3];
      if(!p || !head || p.lastShot!==t) return;
      p.headHits++;
      if(p.shots===1 && id===3) rec.firstShotHead=true;
    },
    onCpuDecision(t,id,action){if(start!==null && players[id-3]) players[id-3].action=action;},
    director:{...director,plan(s){director.plan(s);return 0;}}});
  game.FS.mkdirTree('/outbreak/packages/maps');
  game.FS.writeFile('/outbreak/packages/maps/blackwood_checkpoint.cgz',map);
  game.FS.writeFile('/outbreak/checkpoint.routes',routes);
  assert.equal(game._match_init(0,3),1);
  start=ms=game._match_tick();
  rec.style=game._engage_setup(size,rounds,reserve,+spare,x,y,rolls);
  assert(rec.style>=0,name+' CPU placement');
  // Keep the four cardinal comparisons strictly congruent. For packs, jitter
  // the approach distance by at most one unit, with 3 units between centers.
  const jitter=pack>1 ? 2*rolls/4294967296-1 : 0;
  for(let i=0;i<pack;i++) {
    const theta=ring ? 2*Math.PI*i/pack : turn*Math.PI/2;
    const forward=range+jitter+(ring ? 0 : 3*Math.floor(i/5));
    const cross=ring ? 0 : 3*(i%5-(Math.min(pack,5)-1)/2);
    const px=x+forward*Math.cos(theta)-cross*Math.sin(theta);
    const py=y+forward*Math.sin(theta)+cross*Math.cos(theta);
    assert.equal(game._engage_infected(i,0,px,py),i,name+' walker '+i);
  }
  if(stalker) assert(game._engage_infected(pack,1,x+range+3,y+9)>=0,'Stalker placement');
  if(percent) {
    const slots=Array.from({length:pack},(_,i)=>i);
    let state=rolls;
    for(let i=slots.length-1;i>0;i--) {
      state=(Math.imul(1664525,state)+1013904223)>>>0;
      const j=Math.floor((i+1)*state/4294967296);
      [slots[i],slots[j]]=[slots[j],slots[i]];
    }
    rec.selected=slots.slice(0,Math.round(pack*percent/100));
    for(const slot of rec.selected) assert.equal(game._trial_run(slot,6000),1);
  }
  game._engage_sample(size);
  let cost=0,ticks=0;
  while(ms-start<12000) {
    const before=ms, at=performance.now();
    ms=game._match_tick();
    cost+=performance.now()-at;
    ticks++;
    if(ms-before>50 && players.every(p=>p.downs)) ms=before+50;
    assert.equal(ms-before,50,name+' unexpected clock jump');
    game._engage_sample(size);
    let split=0;
    for(const p of players) if(p.sampleAt===ms-start)
      for(const q of players) if(q.sampleAt===ms-start)
        split=Math.max(split,Math.hypot(p.pos[0]-q.pos[0],p.pos[1]-q.pos[1]));
    rec.maxSplit=Math.max(rec.maxSplit,split);
    if(split>42) rec.splitMs+=50;
    if(only==='compass' && players[0].shots) break;
    if(players.every(p=>p.deaths) || players.reduce((n,p)=>n+p.kills,0)===pack+Number(stalker)) break;
  }
  rec.duration=ms-start;
  rec.maxSplit=round(rec.maxSplit);
  rec.ticks=ticks;
  rec.tickMs=cost/ticks;
  for(const p of players) {
    p.travel=round(p.travel);
    p.end=p.pos.map(round);
    for(const k of ['lastShot','target','pos','action','sampleAt','reload']) delete p[k];
    assert(p.headHits<=p.hits && p.hits<=p.shots);
    if(axes.includes(name)) assert(p.shots && rec.firstShotRange>0,name+' did not engage');
  }
  console.log(JSON.stringify(rec));
}

(async()=>{
  assert(!only || only==='compass' || Object.hasOwn(cases,only),'unknown case '+only);
  assert(!runners || !only || pressure.includes(only),'choose a 20-Walker pressure case for a runner sweep');
  for(const seed of seeds.split(',').map(Number))
    for(const name of only==='compass' ? axes : only ? [only] : runners ? pressure : Object.keys(cases))
      for(const percent of runners ? [0,10,15] : [0]) await run(name,seed,percent);
})().catch(e=>{console.error(e);process.exitCode=1;});
