// A fresh authority per encounter. Scripted players only send ordinary controls.
// Walkers acquire targets, close, wind up and cause the initial down themselves.
'use strict';
const fs = require('node:fs');
const path = require('node:path');
const assert = require('node:assert/strict');
const {observe} = require('../../../apps/player/director.js');
const [folder, seeds, only] = process.argv.slice(2);
const create = require(path.resolve(folder,'gameplay.cjs'));
const terrain = fs.readFileSync(path.join(folder,'checkpoint.cgz'));
const routes = fs.readFileSync(path.join(folder,'checkpoint.routes'));

const cases = {
  'quiet': {aid:true}, 'bleed': {far:true}, 'two-down': {pair:true,aid:true}, 'wipe': {pair:true,wipe:true},
  'rifle-open': {rifle:true,aid:true}, 'rifle-cover': {rifle:true,aid:true,crate:true},
  'one-far': {n:1,far:true}, 'two-far': {n:2,far:true},
  'four-far': {n:4,far:true}, 'six-far': {n:6,far:true},
  'six-healthy': {n:6,far:true,hp:100}, 'six-staggered': {n:6,far:true,stagger:true},
  'four-crawl': {n:4,far:true,crawl:true}, 'six-crawl': {n:6,far:true,crawl:true},
  'four-near': {n:4}, 'six-near': {n:6},
  'four-aid': {n:4,aid:true}, 'six-aid': {n:6,aid:true},
  'lone-guard': {n:1,aid:true,guard:true,lone:true},
  'four-guard': {n:4,aid:true,guard:true}, 'six-guard': {n:6,aid:true,guard:true},
};

async function run(name,seed) {
  const s = cases[name];
  const rolls = Math.imul(seed+1,2654435761)>>>0;
  let ms = 0, state = rolls;
  Date.now = () => 1760000000000+seed*1000000+ms;
  const director = observe(()=>{},()=>rolls);
  const random = () => ((state=(Math.imul(1664525,state)+1013904223)>>>0)/4294967296);
  const events = [], swings = new Map();
  let guardDamage=0, guardDownedHelper=false;
  const patients = (s.pair ? [0,2] : [0]).map(id=>({
    id,down:null,outcome:'no-down',elapsed:null,damage:0,committedDamage:0,firstHit:null,
    window:0,aidStart:null,contact:new Map()
  }));
  function event(time,kind,actor,target,value,detail) {
    if(!['attempt','damage','down','revive','death','rescue','roundFired','zombieKill'].includes(kind)) return;
    events.push([time,kind,actor,target,value,detail]);
    if(actor===3 && target===1) {
      if(kind==='damage') guardDamage+=value;
      if(kind==='down') guardDownedHelper=true;
    }
    const p = patients.find(p=>p.id===target);
    if(!p || p.elapsed!==null) return;
    if(kind==='attempt') swings.set(actor,{target,time});
    if(kind==='down') { p.down=time; p.outcome='pending'; return; }
    if(p.down===null) return;
    if(kind==='damage') {
      p.damage+=value;
      p.firstHit??=time-p.down;
      const swing=swings.get(actor);
      if(actor<0 && swing?.target===target && swing.time<p.down) p.committedDamage+=value;
    }
    if(kind==='revive' || kind==='death') {
      p.elapsed=time-p.down;
      p.outcome=kind==='revive' ? 'revived' : detail===-11 ? 'wipe' : detail===-10 ? 'bleed' :
        actor<0 ? 'infected' : 'rifle';
    }
  }
  const game=await create({print(){},requests:[-1,-1,-1],onPact(){},onSoloEvent:event,
    director:{...director,plan(sample){director.plan(sample);return 0;}}});
  game.FS.mkdirTree('/outbreak/packages/maps');
  game.FS.writeFile('/outbreak/packages/maps/blackwood_checkpoint.cgz',terrain);
  game.FS.writeFile('/outbreak/checkpoint.routes',routes);
  assert.equal(game._match_init(0,3),1);
  ms=game._match_tick();
  const start=ms;
  const hold=game._downed_setup(1 | (s.wipe ? 0 : 2) | (s.pair || s.rifle ? 4 : 0) | (s.guard ? 8 : 0));
  assert(hold>0);
  const x=s.lone ? 511 : s.rifle ? 472 : 512, y=s.lone ? 564 : s.rifle ? (s.crate ? 563 : 574) : 570;
  function player(id,x,y,hp=100,team=0) {
    assert.equal(game._downed_player(id,x,y,hp,team),1,name+' invalid player '+id);
  }
  player(0,x,y,s.hp||14);
  // T8 from the decision suite. A 28 HP helper has started helping.
  if(s.lone) player(1,x+1,y+2,28);
  else if(!s.wipe) player(1,s.far ? 446 : x,s.far ? 546 : y+5.5);
  if(s.pair) player(2,x+4,y+4,14);
  if(s.rifle) player(2,x+18,y,100,1);
  if(s.lone) player(3,x-11,y-4);
  else if(s.guard) player(3,x-10,y+7);
  if(!s.n || s.lone) for(const p of patients) game._downed_wound(p.id);
  if(s.rifle) assert.equal(game._downed_sight(2,0),+!s.crate,'Highway crate occlusion');
  // Even angular spacing, jittered range and orientation. Preserve the same
  // placements across assistance, guard, and crawl variants for each count.
  const offset=(s.n===4 ? Math.PI/4 : 0)+(random()-.5)*.2;
  if(s.lone) assert.equal(game._downed_walker(0,x+13,y+4),1);
  else for(let i=0;i<s.n;i++) {
    const angle=offset+2*Math.PI*i/s.n, radius=2.95+random()*.9+(s.stagger ? 1.8*i : 0);
    assert.equal(game._downed_walker(i,x+radius*Math.cos(angle),y+radius*Math.sin(angle)),1,
      name+' invalid Walker '+i);
  }
  const stop=start+(name==='bleed' ? 61000 : 10000);
  while(ms<stop && patients.some(p=>p.elapsed===null)) {
    const down=patients[0].down;
    if(down!==null && ms-down>=(s.lone ? 0 : 250)) {
      if(s.aid) game._match_input(1,0,0,0,0,4,-1,0);
      if(s.crawl) game._match_input(0,1,0,180,0,0,-1,0);
      // Hold the rifle on the casualty's torso, compensating for the right shoulder.
      if(s.rifle) game._match_input(2,0,0,270-Math.asin(1.6/18)*180/Math.PI,-9.5,1,-1,0);
    }
    const prev=ms;
    ms=game._match_tick();
    if(patients.every(p=>p.elapsed!==null)) break;
    assert.equal(ms-prev,50,'unexpected end or clock jump');
    if(patients.every(p=>p.down===null)) continue;
    game._match_snapshot();
    for(const p of patients) if(p.down!==null && p.elapsed===null) {
      const mask=game._downed_reach(p.id);
      if(game.world.personal[p.id].helper>=0) p.aidStart??=ms-p.down;
      for(const id of [1,3]) {
        if(!(mask & (1<<id))) { p.contact.delete(id); continue; }
        if(!p.contact.has(id)) p.contact.set(id,ms);
        p.window=Math.max(p.window,ms-p.contact.get(id));
      }
    }
  }
  for(const p of patients) {
    delete p.contact;
    if(p.outcome==='pending') { p.outcome='censored'; p.observed=ms-p.down; }
    if(p.down!==null) p.down-=start;
    // A completed revive qualifies even if the final tick cleared the helper.
    p.possible=p.outcome==='revived' || p.window>=hold;
    if(p.outcome==='revived') {
      assert(p.aidStart!==null && p.elapsed>=p.aidStart+hold);
      p.window=Math.max(p.window,hold);
    }
  }
  const count=(kind,actor)=>events.filter(e=>e[1]===kind && e[2]===actor).length;
  if(s.rifle) assert(count('roundFired',2)>0,'enemy must actually fire');
  console.log(JSON.stringify({case:name,seed,walkers:s.n||0,hp:s.hp||14,hold,patients,
    guardShots:count('roundFired',3),guardDamage,guardDownedHelper,helperDown:events.some(e=>e[1]==='down' && e[3]===1),
    helperDamage:events.filter(e=>e[1]==='damage' && e[3]===1).reduce((sum,e)=>sum+e[4],0),
    ...(process.env.TRACE ? {events} : {})}));
}

(async()=>{
  assert(!only || Object.hasOwn(cases,only),'unknown case '+only);
  for(const seed of seeds.split(',').map(Number)) {
    assert(Number.isSafeInteger(seed) && seed>=0);
    for(const name of only ? [only] : Object.keys(cases)) await run(name,seed);
  }
})().catch(e=>{console.error(e);process.exitCode=1;});
