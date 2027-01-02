// Each observation is a fresh authority. Only placement and further spawn
// orders are controlled. Pursuit, abilities, physics, shots and damage are live.
'use strict';
const fs=require('node:fs'), path=require('node:path'), assert=require('node:assert/strict');
const {observe}=require('../../../apps/player/director.js');
const [folder,seeds,only]=process.argv.slice(2);
const create=require(path.resolve(folder,'gameplay.cjs'));
const map=fs.readFileSync(path.join(folder,'checkpoint.cgz'));
const routes=fs.readFileSync(path.join(folder,'checkpoint.routes'));
const kinds=['Walker','Stalker','Screamer','Brute','Apex','Crawler'];
const cases=new Map();
for(const kind of [...kinds,'None']) {
  const scenes=kind==='None' ? ['squad','mixed','reserve'] :
    ['still','moving','retreat','crate','squad','mixed'];
  if(['Screamer','Apex'].includes(kind)) scenes.push('reserve');
  if(kind==='Brute') scenes.push('sidestep','crate-retreat');
  for(const scene of scenes) cases.set(kind.toLowerCase()+'-'+scene,{kind,scene});
}
const gap=(p,q)=>Math.hypot(p.x-q.x,p.y-q.y);

async function run(name,seed) {
  const {kind,scene}=cases.get(name);
  const squad=['squad','mixed'].includes(scene), size=squad ? 4 : 1;
  const pack=scene==='reserve' ? 8 : scene==='mixed' ? 4 : 0;
  const rolls=Math.imul(seed+1,2654435761)>>>0;
  const crate=scene.startsWith('crate');
  const x=crate ? 472 : 512, y=crate ? 563 : 574;
  // Keep even the Apex clear of the east lip of the crate at setup.
  const range=Math.max(16,15+5*(rolls/4294967296));
  const r={case:name,seed,kind,scene,size,pack,range,acquire:null,firstAttempt:null,
    attempts:0,landed:0,hits:0,hp:0,downs:0,actions:[],calls:0,redirects:0,pools:0,
    acidEntries:0,holds:0,heldMs:0,stalls:0,focusMs:0,closest:null,killed:null,
    shots:0,packHp:0,packDowns:0,closeWalkerMs:0,focusedWalkerMs:0,peakClose:0,
    displacement:0,spread:0};
  let ms=0,start=0,slot,action,origin;
  const events=[];
  Date.now=()=>1760000000000+seed*1000000+ms;
  function event(t,k,a,b,v,d) {
    if(k==='strategy' && a===0) r.style=v;
    if(slot===undefined) return;
    if(process.env.TRACE && ['attempt','rally','interrupt','acid','restrained','released',
      'down','damage','stall','zombieKill','crawl'].includes(k)) events.push([t-start,k,a,b,v,d]);
    if(k==='roundFired') r.shots++;
    if(a<0 && -a-1<pack) {
      if(k==='damage') r.packHp+=v;
      if(k==='down') r.packDowns++;
    }
    if(slot<0) return;
    if(b===-slot-1 && k==='zombieKill') r.killed=t-start;
    if(b===-slot-1 && k==='interrupt' && action) action.result='interrupted';
    if(a!==-slot-1) return;
    if(k==='attempt') {
      assert(!action,'overlapping windups');
      r.attempts++;
      r.firstAttempt??=t-start;
      action={at:t-start,target:b,kind:kinds[d],result:'pending'};
      r.actions.push(action);
    }
    if(k==='rally') {
      r.calls++;
      r.redirects+=v;
      if(kind==='Screamer') action.result='call';
      action.redirects=v;
    }
    if(k==='damage') {
      r.hits++;
      r.hp+=v;
      if(kind!=='Screamer') action.result='hit';
    }
    if(k==='restrained') { r.holds++; action.result='hold'; }
    if(k==='acid') r.acidEntries++;
    if(k==='down') r.downs++;
    if(k==='stall') r.stalls++;
  }
  const director=observe(()=>{},()=>rolls);
  const game=await create({print(){},requests:[-1,-1,-1],onPact(){},onSoloEvent:event,
    director:{...director,plan(sample){director.plan(sample);return 0;}}});
  game.FS.mkdirTree('/outbreak/packages/maps');
  game.FS.writeFile('/outbreak/packages/maps/blackwood_checkpoint.cgz',map);
  game.FS.writeFile('/outbreak/checkpoint.routes',routes);
  assert.equal(game._match_init(0,3),1);
  start=ms=game._match_tick();
  assert(game._downed_setup((1<<size)-1)>0);
  const initial=[{x,y},{x:x-4,y:y+5},{x:x-4,y:y-5},{x:x-8,y}].slice(0,size);
  initial.forEach((p,i)=>assert.equal(game._downed_player(i,p.x,p.y,100,0),1,name+' player '+i));
  // Reserve lies outside ordinary Walker sight but within call radius.
  for(let i=0;i<pack;i++) {
    const px=pack===8 ? 568 : x+10;
    const py=pack===8 ? 550+5*i : y+(i-1.5)*6;
    assert.equal(game._downed_walker(i,px,py),1,name+' Walker '+i);
  }
  slot=game._specials_actor(kinds.indexOf(kind),x+range,y,+squad,rolls);
  assert(slot>=0 || (kind==='None' && slot===-1),name+' invalid deployment '+slot);
  game._specials_observe(slot,pack,size);
  if(slot>=0) r.initialSight=game.focal.visible;
  const limit=scene==='reserve' ? 16000 : 10000;
  while(ms-start<limit) {
    const t=ms-start;
    // Change direction each second across the lane, or flee for 1.5s
    // starting 250ms after the first telegraph. Never move via coordinates.
    if(scene==='moving') game._match_input(0,Math.floor((t+500)/1000)%2 ? -1 : 1,0,180,0,0,-1,0);
    if(scene.endsWith('retreat') || scene==='sidestep') {
      const dt=r.firstAttempt===null ? -1 : t-r.firstAttempt;
      const side=scene==='sidestep';
      game._match_input(0,+(dt>=250 && dt<(side ? 950 : 1750)),0,side ? 180 : 270,0,0,-1,0);
    }
    const before=ms;
    ms=game._match_tick();
    game._match_snapshot(1);
    // A wipe advances the authority straight to RESULTS after resolving this tick.
    if(game.world.result && ms>before+50) ms=before+50;
    assert.equal(ms-before,50,'unexpected clock jump');
    const players=game.world.players.slice(0,size);
    const oldPool=game.focal?.pool;
    game._specials_observe(slot,pack,size);
    const [close,focused]=game.pack, w=game.focal;
    r.closeWalkerMs+=50*close;
    r.focusedWalkerMs+=50*focused;
    r.peakClose=Math.max(r.peakClose,close);
    for(const p of players) if(p.life<2) {
      r.displacement=Math.max(r.displacement,gap(p,initial[p.id]));
      for(const q of players) if(q.life<2) r.spread=Math.max(r.spread,gap(p,q));
      if(w?.hp) r.closest=Math.min(r.closest??Infinity,gap(p,w));
    }
    if(w?.hp && w.target>=0) {
      r.acquire??=ms-start;
      r.focusMs+=50;
    }
    if(w?.hp && w.held>=0) r.heldMs+=50;
    if(process.env.TRACE && w && (t%250===0 || action && !w.busy))
      events.push([ms-start,'position',w.x,w.y,w.target,w.busy,w.visible]);
    if(action) origin??=w;
    if(action && (!w.hp || !w.busy)) {
      if(w.pool>oldPool) { action.result='pool'; r.pools++; }
      if(action.result==='pending') action.result=w.hp ? 'miss' : 'killed';
      if(['hold','hit'].includes(action.result)) r.landed++;
      action.end=ms-start;
      action.gap=gap(players[action.target],w);
      action.travel=gap(origin,w);
      action=origin=null;
    }
    if(game.world.result || players.every(p=>p.life!==0)) break;
  }
  r.elapsed=ms-start;
  if(process.env.TRACE) r.events=events;
  console.log(JSON.stringify(r));
}

(async()=>{
  assert(!only || cases.has(only),'unknown case '+only);
  for(const seed of seeds.split(',').map(Number))
    for(const name of only ? [only] : cases.keys()) await run(name,seed);
})().catch(error=>{console.error(error);process.exitCode=1;});
