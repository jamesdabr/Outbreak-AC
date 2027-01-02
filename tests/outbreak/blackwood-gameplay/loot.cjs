// One fresh server per trial. Run the real return queue before moving the
// rejoining CPU(s) to a controlled Highway lane and placing scarce supplies.
'use strict';
const fs=require('node:fs');
const path=require('node:path');
const assert=require('node:assert/strict');
const {observe}=require('../../../apps/player/director.js');
const [folder,seeds,only]=process.argv.slice(2);
const create=require(path.resolve(folder,'gameplay.cjs'));
const terrain=fs.readFileSync(path.join(folder,'checkpoint.cgz'));
const routes=fs.readFileSync(path.join(folder,'checkpoint.routes'));
const PISTOL=1, SHOTGUN=3, SNIPER=5, RIFLE=6;
// [x, y, weapon, rounds]. Omitted rounds mean a normal respawning map gun.
// A drop carries exactly its remaining rounds and disappears when taken.
const cases={
  near:{items:[[526,570,RIFLE]]},
  sparse:{items:[[566,570,RIFLE]]},
  pressure:{walkers:3,items:[[526,570,RIFLE]]},
  // Contact interrupts an active search for an off-axis gun.
  interrupted:{walkers:4,delay:900,items:[[538,590,RIFLE]]},
  escape:{walkers:4,items:[[515,570,RIFLE]]},
  surrounded:{walkers:8,ring:true,items:[[526,570,RIFLE]]},
  depleted:{last:1,walkers:1,items:[[538,570,PISTOL]]},
  dry:{last:0,items:[[515,570,SHOTGUN,0]],limit:10000},
  swap:{last:0,items:[[516,570,SNIPER,4]]},
  'mixed-drops':{last:0,items:[[515,570,SHOTGUN,0],[516,570,SNIPER,4]]},
  competition:{pair:true,items:[[526,570,RIFLE],[490,570,PISTOL]]},
  'shared-drop':{pair:true,items:[[526,570,RIFLE,12],[490,570,PISTOL,8]]},
  crate:{x:472,y:563,items:[[490,563,RIFLE]]},
  // Negative control. A bad pickup inside the Highway crate cannot be
  // collected. See whether a stalled approach yields to the real alternative.
  blocked:{x:472,y:563,items:[[479,563,RIFLE],[449,563,PISTOL]]}
};

async function run(name,seed) {
  const s=cases[name], x=s.x??512, y=s.y??570;
  const rolls=Math.imul(seed+1,2654435761)>>>0;
  let ms=0, start=null, state=rolls;
  Date.now=()=>1760000000000+seed*1000000+ms;
  const random=()=>((state=(Math.imul(1664525,state)+1013904223)>>>0)/4294967296);
  const director=observe(()=>{},()=>rolls);
  const players=(s.pair?[2,3]:[2]).map(id=>({
    id,returned:null,dryAt:null,loadedAt:null,death:null,down:null,damage:0,
    path:0,goals:[],skips:[],actions:{},missed:0,emptyNearby:0,swaps:0,reloads:0,
    shots:0,decisions:0
  }));
  function event(t,kind,actor,target,value,detail) {
    const p=players.find(p=>p.id===target);
    if(kind==='redeploy' && p) p.returned=t;
    if(start===null) return;
    if(kind==='roundFired') {
      const shooter=players.find(p=>p.id===actor);
      if(shooter) shooter.shots++;
    }
    if(!p || p.loadedAt!==null || p.death) return;
    if(kind==='damage') p.damage+=value;
    if(kind==='down') p.down=t-start;
    if(kind==='death') p.death={ms:t-start,actor,detail};
  }
  const items=[];
  function loot(id,x,y,think,goal,skip,retry,gun,doing,fallback,near,rounds,has,slots) {
    const p=players[id-2], t=ms-start;
    if(p.dryAt===null && !has) {p.dryAt=t; p.origin=[x,y];}
    if(p.dryAt!==null) {
      if(p.prev) p.path+=Math.hypot(x-p.prev[0],y-p.prev[1]);
      p.prev=[x,y];
      if(doing!==p.doing) {
        if(doing===1) p.reloads++;
        if(doing===2) p.swaps++;
        p.doing=doing;
      }
      if(gun>=0) {p.loadedAt=t; p.gun=gun;}
      if(p.deadline!==think && p.action && think>ms) {
        p.decisions++;
        if(fallback) p.lastRetreat=t;
        const action=p.action;
        p.actions[action]=(p.actions[action]||0)+1;
        if(goal!==p.goal && goal!==-1) p.goals.push([t,goal]);
        if(retry!==p.retry && retry>ms) p.skips.push([t,skip,p.lastRetreat===undefined?null:t-p.lastRetreat]);
        if(fallback && slots<2 && near!==-1 && rounds>0 && !has && p.down===null) p.missed++;
        if(near!==-1 && !rounds) p.emptyNearby++;
        p.retry=retry;
        p.goal=goal;
        if(process.env.TRACE) console.error(name,id,t,x,y,action,goal,near,rounds,doing,gun);
      }
    }
    p.deadline=think;
  }
  const game=await create({print(){},printErr(m){if(!m.includes('emscripten GL emulation')) console.error(m);},requests:[-1,-1],onPact(){},onSoloEvent:event,loot,
    onCpuDecision(t,id,action){if(players[id-2]) players[id-2].action=action;},
    director:{...director,plan(sample){director.plan(sample);return 0;}}});
  game.FS.mkdirTree('/outbreak/packages/maps');
  game.FS.writeFile('/outbreak/packages/maps/blackwood_checkpoint.cgz',terrain);
  game.FS.writeFile('/outbreak/checkpoint.routes',routes);
  assert.equal(game._match_init(0,2),1);
  ms=game._match_tick();
  const style=game._loot_setup(players.length);
  assert(style>=0);
  function tick() {
    const before=ms;
    ms=game._match_tick();
    assert.equal(ms-before,50,'authority time jump');
  }
  while(ms<25000 && players.some(p=>p.returned===null)) tick();
  start=ms;
  for(const p of players) {
    assert.equal(p.returned,start,'expected a real redeployment');
    assert.equal(game._loot_player(p.id,x,y+(p.id-2)*4,s.last??-1),1,name+' placement');
  }
  for(const [x,y,gun,rounds=-1] of s.items) {
    const id=game._loot_place(x,y,gun,rounds);
    assert.notEqual(id,-1,'missing gun');
    items.push({id,x,y,gun,rounds});
  }
  // Discard old decision labels before sampling the new life.
  for(const p of players) {delete p.action;game._loot_sample(p.id);}
  while(ms-start<(s.delay??0)) {
    tick();
    for(const p of players) game._loot_sample(p.id);
  }
  for(let i=0;i<s.walkers;i++) {
    const [px,py]=players[0].prev??[x,y];
    const r=(s.ring?4:s.last===1?6:8)+random()*1.5;
    const angle=2*Math.PI*i/s.walkers;
    const dx=s.ring?r*Math.cos(angle):-r;
    const dy=s.ring?r*Math.sin(angle):3*(i-(s.walkers-1)/2);
    assert.equal(game._loot_walker(i,px+dx,py+dy),1,'Walker placement');
  }
  const stop=start+(s.limit??70000);
  while(ms<stop && players.some(p=>p.loadedAt===null && !p.death)) {
    tick();
    for(const p of players) if(p.loadedAt===null && !p.death) game._loot_sample(p.id);
  }
  for(const p of players) {
    assert.notEqual(p.dryAt,null,name+' did not deplete');
    if(s.last===1) assert(p.shots>0,'last round was not fired');
    p.unarmedMs=(p.loadedAt??p.death?.ms??ms-start)-p.dryAt;
    p.outcome=p.loadedAt!==null?'loaded':p.death?'died':'timeout';
    const available=items.filter(i=>i.rounds!==0);
    const gap=i=>Math.hypot(i.x-p.origin[0],i.y-p.origin[1]);
    p.path=+p.path.toFixed(2);
    p.origin=p.origin.map(v=>+v.toFixed(2));
    // Lower bound only. Geometry, detours, contested pickups and retreat
    // can make the shortest straight line unrealistic or unsafe.
    p.extraVsStraight=available.length && p.loadedAt!==null?
      +Math.max(0,p.path-Math.max(0,Math.min(...available.map(gap))-4.5)).toFixed(2):null;
    for(const k of ['action','deadline','prev','retry','goal','doing','lastRetreat']) delete p[k];
  }
  console.log(JSON.stringify({case:name,seed,style,items,players}));
}

(async()=>{
  assert(!only || Object.hasOwn(cases,only),'unknown case '+only);
  for(const seed of seeds.split(',').map(Number))
    for(const name of only?[only]:Object.keys(cases)) await run(name,seed);
})().catch(e=>{console.error(e);process.exitCode=1;});
