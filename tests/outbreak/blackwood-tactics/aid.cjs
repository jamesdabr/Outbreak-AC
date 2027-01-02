'use strict';
const fs=require('node:fs'), path=require('node:path'), assert=require('node:assert/strict');
const {observe,roundClock}=require('../../../apps/player/director.js');
const [folder,seeds,only,seconds='10']=process.argv.slice(2);
const limitMs=Number(seconds)*1000;
assert(Number.isInteger(limitMs) && limitMs>=10000 && limitMs<=60000 && limitMs%50===0);
const create=require(path.resolve(folder,'gameplay.cjs'));
const map=fs.readFileSync(path.join(folder,'checkpoint.cgz'));
const routes=fs.readFileSync(path.join(folder,'checkpoint.routes'));
const cases={
  quiet:{}, approach:{gap:21}, separated:{gap:37},
  'two-down':{pair:true,helpers:2}, 'two-down-one-helper':{pair:true},
  'one-walker':{n:1}, 'one-wounded':{n:1,hp:28}, 'one-low-ammo':{n:1,rounds:2}, 'few-walkers':{n:3}, 'many-walkers':{n:20},
  'few-supported':{n:3,helpers:3}, 'many-supported':{n:20,helpers:3},
  'few-wounded':{n:3,hp:28}, 'few-low-ammo':{n:3,rounds:2},
  interruption:{n:1,delay:900}, 'interruption-guard':{n:1,delay:900,helpers:2},
  'interruption-wounded':{n:1,delay:900,hp:28}, 'interruption-horde':{n:20,delay:900},
  'distant-danger':{gap:37,n:1}, 'distant-two':{gap:37,n:2},
  'isolated-walker':{alone:true,n:1}, 'stationary-walker':{alone:true,n:1,control:true},
  'second-threat':{alone:true,n:1,rear:true}, encircled:{alone:true,ring:true,n:8},
  stalker:{alone:true,special:true}, 'stalker-help':{gap:37,special:true},
  'rifle-open':{rifle:true,y:574}, 'rifle-crate':{rifle:true,y:563},
  'rifle-edge':{rifle:true,y:567,alone:true}, 'stationary-edge':{rifle:true,y:567,alone:true,control:true}
};
const round=x=>Math.round(x*100)/100;
const distance=(a,b)=>Math.hypot(a[0]-b[0],a[1]-b[1]);

async function run(name,seed) {
  const spec=cases[name];
  const {n=0,gap=4,hp=100,rounds=30,delay=0,pair,alone,rifle,special,control}=spec;
  const rolls=Math.imul(seed+1,2654435761)>>>0;
  let ms=0, start, game;
  Date.now=()=>1760000000000+seed*1000000+ms;
  const primary=control ? 0 : 3;
  const helpers=alone ? [] : Array.from({length:spec.helpers??1},(_,i)=>4+i);
  const patients=(pair ? [primary,6] : [primary]).map(id=>({
    id,recognized:null,assigned:null,reached:null,started:null,ended:null,outcome:'pending',
    path:0,toward:0,away:0,damage:0,firstHit:null,coverAt:null,starts:0,interruptions:[],
    assignments:0,cancels:0,guards:0,holdMoveTicks:0
  }));
  const members=[...patients.map(p=>p.id),...helpers];
  const mask=members.reduce((m,id)=>m|(1<<id),0);
  const row={case:name,seed,patients,helpers,shots:0,guardShots:0,guardHits:0,intercepts:0,
    kills:0,enemyShots:0,helperDamage:0,helperDowns:0,helperDeaths:0,changes:[]};
  const actors={}, last={}, actions={}, positions={}, rescued=new Set(), deaths=new Set();
  const x=rifle ? 472 : 512, y=spec.y??570;
  const director=observe(()=>{},()=>rolls);
  function event(t,k,a,b,v,d) {
    if(start==null) return;
    const elapsed=t-start;
    if(process.env.TRACE && ['damage','down','death','revive','rescue','roundFired','zombieHit','zombieKill'].includes(k))
      console.error(name,seed,elapsed,k,a,b,v,d);
    if(k==='roundFired' && a===2) row.enemyShots++;
    if(k==='death') deaths.add(b);
    if(k==='damage' && helpers.includes(b)) row.helperDamage+=v;
    if(k==='down' && helpers.includes(b)) row.helperDowns++;
    if(helpers.includes(a)) {
      const guarding=patients.some(p=>p.ended===null && (actors[a]?.guard===p.id ||
        (actors[p.id]?.helper>=0 && actors[p.id].helper!==a)));
      if(k==='roundFired') {row.shots++; if(guarding) row.guardShots++;}
      if(k==='zombieHit' && guarding) row.guardHits++;
      if(k==='zombieKill') {row.kills++; if(patients.some(p=>p.ended===null)) row.intercepts++;}
    }
    const p=patients.find(p=>p.id===b);
    if(!p || p.ended!==null) return;
    if(k==='rescue') {
      if(v===0) { p.assignments++; p.assigned??=elapsed; }
      if(v===1) p.cancels++;
      if(v===2) p.guards++;
      p.recognized??=elapsed;
    }
    if(k==='down') p.down=elapsed;
    if(k==='damage' && p.down!=null) {p.damage+=v; p.firstHit??=elapsed;}
    if(k==='revive' || k==='death') {
      p.ended=elapsed;
      p.outcome=k==='revive' ? 'revived' : d===-11 ? 'wipe' : d===-10 ? 'bleed' : a<0 ? 'infected' : 'rifle';
      if(k==='revive') rescued.add(b);
    }
  }
  function aidState(id,x,y,flags,helper,patient,guard,rejected,
                    close,focus,kind,gap,hp,reach,speed) {
    const [down,retreat,retry,standing,moving,jump]=[1,2,4,8,16,32].map(bit=>+(flags&bit ? 1 : 0));
    actors[id]={pos:[x,y],down,helper,patient,guard,rejected,retreat,retry,standing,moving,jump,
      close,focus,kind,gap:round(gap),hp,reach,speed};
  }
  function sample() {
    const dt=ms-start;
    game._aid_sample(mask);
    for(const p of patients) {
      const a=actors[p.id];
      if(!a.down || p.ended!==null) continue;
      assert(!a.jump,'downed jump');
      if(a.reach) p.reached??=dt;
      if(rifle && !game._downed_sight(2,p.id)) p.coverAt??=dt;
      const previous=positions[p.id];
      if(previous) {
        const step=distance(previous,a.pos);
        p.path+=step;
        p.maxStep=Math.max(p.maxStep??0,step);
      } else p.origin=a.pos;
      positions[p.id]=a.pos;
      p.toward=helpers.length ? distance(p.origin,[x-gap,y])-distance(a.pos,[x-gap,y]) : 0;
      p.away=x-a.pos[0];
      if(a.helper>=0 && a.moving) p.holdMoveTicks++;
      if(helpers.some(i=>actors[i].rejected===p.id)) p.recognized??=dt;
      const prev=last[p.id]?.helper??-1;
      if(a.helper!==prev) {
        if(prev>=0) {
          const h=actors[prev];
          const why=!h.standing ? 'helper down' : !(a.reach&(1<<prev)) ? 'range or sight' :
            h.retreat ? 'retreat' : h.rejected===p.id ? 'unsafe' : h.retry ? 'retry' : 'released';
          p.interruptions.push([dt,prev,why]);
        }
        if(a.helper>=0) {p.started??=dt; p.starts++; p.lastStart=dt;}
      }
    }
    for(const id of members) {
      const a=actors[id], old=last[id];
      const key=[actions[id]?.action,a.down,a.helper,a.patient,a.guard,a.rejected,a.retreat,a.retry,
        a.standing,a.moving,a.focus>0,a.close>0];
      if(!old || old.key!==key.join()) {
        row.changes.push({ms:dt,id,x:round(a.pos[0]),y:round(a.pos[1]),hp:a.hp,
          action:actions[id]?.action??(a.down ? 'down' : 'ready'),helper:a.helper,patient:a.patient,
          guard:a.guard,rejected:a.rejected,retreat:a.retreat,retry:a.retry,
          ...(a.down ? {moving:a.moving,within8:a.close,targeting:a.focus,kind:a.kind,gap:a.gap} :
            actions[id]?.context)});
      }
      last[id]={key:key.join(),helper:a.helper};
    }
  }
  game=await create({print(){},printErr(m){if(!m.includes('emscripten GL emulation')) console.error(m);},
    requests:[-1,-1,-1],onPact(){},onSoloEvent:event,aidState,
    onCpuDecision(t,id,action,near,chasing,closest,ammo) {
      actions[id]={action,context:{near,chasing,closest,ammo}};
    },director:{...director,plan(s){director.plan(s);return 0;}}});
  game.FS.mkdirTree('/outbreak/packages/maps');
  game.FS.writeFile('/outbreak/packages/maps/blackwood_checkpoint.cgz',map);
  game.FS.writeFile('/outbreak/checkpoint.routes',routes);
  assert.equal(game._match_init(0,3),1);
  ms=game._match_tick();
  row.hold=game._aid_setup(mask|(alone ? 2 : 0)|(rifle ? 4 : 0),rolls);
  assert(row.hold>0);
  function place(id,x,y,h=100,ammo=30) {
    const style=game._aid_actor(id,x,y,h,ammo);
    assert(style>=0,name+' invalid player '+id);
    return style;
  }
  row.style=place(primary,x,y,14);
  if(pair) place(6,x,y+10,14);
  if(alone) place(1,446,546);
  if(rifle) place(2,x+18,y);
  if(helpers.length) place(4,x-gap,y,hp,rounds);
  if(helpers.length>=2) place(5,x-5,y+9);
  if(helpers.length===3) place(6,x-5,y-9);
  // Special deployment requires a standing owner. Stage the wound in
  // the same tick, after initializing the Stalker's live ability timers.
  if(special) assert(game._engage_infected(0,1,x+8+rolls/4294967296-.5,y)>=0);
  start=ms;
  for(const p of patients) game._downed_wound(p.id);
  if(rifle) assert.equal(game._downed_sight(2,primary),+(y!==563),name+' initial line of fire');
  function spawn() {
    const jitter=rolls/4294967296-.5;
    for(let i=0;i<n;i++) {
      const angle=i*2*Math.PI/n;
      const dx=spec.ring ? 5*Math.cos(angle) : 8+jitter+3*Math.floor(i/5);
      const dy=spec.ring ? 5*Math.sin(angle) : [0,-3,3,-6,6][i%5];
      assert.equal(game._engage_infected(i,0,x+dx,y+dy),i,name+' walker '+i);
    }
    if(spec.rear) assert.equal(game._engage_infected(n,0,x-7,y),n);
  }
  if(!delay) spawn();
  sample();
  while(ms-start<limitMs) {
    const elapsed=ms-start;
    if(delay && elapsed===delay) spawn();
    // An initial shot, then a burst along the same lane after a short pause.
    // A casualty can escape that lane without the shooter tracking through cover.
    if(rifle) game._match_input(2,0,0,270-Math.asin(1.6/18)*180/Math.PI,-9.5,
      +(elapsed===250 || (elapsed>=1350 && elapsed<2350)),-1,0);
    const prev=ms;
    ms=game._match_tick();
    // A total wipe can advance the authority directly to round results.
    // Keep the real elapsed tick and verify the death events independently.
    if(ms===roundClock.end && members.every(id=>deaths.has(id))) {
      assert(patients.every(p=>p.ended!==null && p.ended<=prev+50-start));
      ms=prev+50;
    }
    assert.equal(ms-prev,50,name+' clock');
    sample();
    if(members.every(id=>deaths.has(id))) break;
  }
  if(rifle) assert(row.enemyShots>0,'rifle never fired');
  for(const p of patients) {
    assert.equal(p.down,0);
    assert.equal(p.holdMoveTicks,0);
    if(p.outcome==='pending') p.outcome='censored';
    if(p.outcome==='revived') assert(p.lastStart!=null && p.ended-p.lastStart>=row.hold);
    p.exposure=p.ended??(ms-start);
    p.end=positions[p.id].map(round);
    for(const key of ['path','toward','away']) p[key]=round(p[key]);
  }
  row.helperDeaths=helpers.filter(i=>deaths.has(i)).length;
  row.standing=members.filter(i=>actors[i].standing).length;
  row.survived=members.filter(i=>!deaths.has(i)).length;
  row.rescuedStanding=[...rescued].filter(i=>actors[i].standing).length;
  row.duration=ms-start;
  console.log(JSON.stringify(row));
}

(async()=>{
  assert(!only || Object.hasOwn(cases,only),'unknown case '+only);
  for(const seed of seeds.split(',').map(Number))
    for(const name of only ? [only] : Object.keys(cases)) await run(name,seed);
})().catch(e=>{console.error(e);process.exitCode=1;});
