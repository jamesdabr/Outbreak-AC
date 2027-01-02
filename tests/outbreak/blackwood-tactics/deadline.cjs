// Matched board windows, including the last half minute before the reveal.
// Each row owns a fresh production room. No movement or combat is scripted.
'use strict';
const fs=require('node:fs'), path=require('node:path'), assert=require('node:assert/strict');
const {observe,roundClock,capacity}=require('../../../apps/player/director.js');
const [folder,key,only]=process.argv.slice(2), seed=+key;
const create=require(path.resolve(folder,'gameplay.cjs'));
const files=['checkpoint.cgz','checkpoint.routes'].map(f=>fs.readFileSync(path.join(folder,f)));
const cases={
  clear:{}, patrol:{n:5}, horde:{n:30}, dry:{n:30,dry:true},
  contest:{teams:2}, crossfire:{teams:2,n:20}, runners:{teams:2,n:20,run:true},
  predator:{teams:2,n:20,pred:true}, apex:{teams:2,n:20,apex:true},
  both:{teams:2,n:20,pred:true,apex:true}, three:{teams:3,n:20},
  late:{teams:2,n:20,late:true}, approaches:{teams:3,n:20,late:2}, inside:{wound:1}, outside:{wound:2},
  'apex-aid':{wound:1,apex:true}, 'last-aid':{wound:2,last:true},
};
const species=['Walker','Stalker','Screamer','Brute','Apex','Crawler'];
function add(o,k,v=1) { o[k]=(o[k]??0)+v; }

async function run(name,lead) {
  const {teams=1,n=0,wound=0,dry=false,late=false,apex=false,pred=false,run=false,last=false}=cases[name];
  const start=(last?roundClock.end-1000:roundClock.exit+60000)-lead*1000;
  const rolls=Math.imul(seed+1,2654435761)>>>0;
  let clock=0, ready=false, random=rolls, previous=0, apexOrder, game;
  Date.now=()=>1760000000000+seed*1000000+clock;
  const r={case:name,seed,lead,start,teams,players:teams*4,roster:[],sites:[],walkers:[],runners:[],
    apexAt:null,board:null,occupancy:0,contested:0,entered:[],returned:[],losses:[],wipes:[],hp:{},
    shots:0,aims:0,openingAims:0,boardAims:0,revives:[],rescues:[],downs:[],apexHits:0,
    exposed:0,breaks:0,fallbacks:0,dry:0,positions:0,far:0,followers:0,
    extracted:[],atBoard:[],actions:{},changes:[],route:[],stances:[]};
  const team=[],inside=new Set(),departed=new Set(),lastPosition=[],action=[],alive=new Set();
  const director=observe(()=>{},()=>rolls);
  function elapsed(ms) {
    if(r.board!==null) return;
    assert(ms>=previous);
    if(inside.size) r.occupancy+=ms-previous;
    if(new Set([...inside].map(i=>team[i])).size>1) r.contested+=ms-previous;
    previous=ms;
  }
  function event(t,k,a,b,v,d) {
    if(!ready) return;
    const ms=Math.max(0,t-start);
    if(k==='presence' || k==='board') elapsed(ms);
    if(k==='presence' && r.board===null) {
      if(v) {
        inside.add(a);
        if(!r.entered.includes(a)) r.entered.push(a);
        if(departed.has(a) && !r.returned.includes(a)) r.returned.push(a);
      } else if(inside.delete(a) && alive.has(a)) departed.add(a);
    }
    if(k==='board') { r.board=ms; r.atBoard=[...inside]; }
    if(k==='extract') r.extracted.push([ms,a,team[a]]);
    if(k==='formation' && a!==b && d>=0) { ++r.followers; if(d>42) ++r.far; }
    if(k==='stance') r.stances.push([ms,a,b,v,d]);
    if(k==='cpuAim') {
      ++r.aims;
      if(!d && v>13 && r.board===null) ++r.openingAims;
      if(r.board!==null) ++r.boardAims;
    }
    if(k==='roundFired') ++r.shots;
    if(k==='rescue') r.rescues.push([ms,a,b,v]);
    if(k==='revive') { r.revives.push([ms,a,b]); alive.add(b); }
    if(k==='redeploy') alive.add(a);
    if(k==='wipe') r.wipes.push([ms,v]);
    if(!['damage','down','death'].includes(k)) return;
    const cause=d===-11?'wipe':d===-10?'bleed':a<0?species[-d-1]:a===b?'self':
      team[a]===team[b]?'friendly':'rival';
    assert(cause);
    if(k==='damage') { add(r.hp,cause,v); if(cause==='Apex') ++r.apexHits; }
    else {
      alive.delete(b);
      (k==='death'?r.losses:r.downs).push([ms,b,team[b],cause]);
    }
  }
  function decision(t,id,label,near,chasing,closest,ammo,gap) {
    if(!ready) return;
    add(r.actions,label);
    if(action[id]===label) return;
    action[id]=label;
    r.changes.push([t-start,id,label,near,chasing,closest,ammo,gap]);
  }
  function position(id,x,y,sight,rivals,flee,patient,guard,gx,gy,remaining,armed) {
    const prev=lastPosition[id];
    if(sight) ++r.exposed;
    if(prev?.sight && !sight && (rivals&prev.sight)) ++r.breaks;
    if(flee && !prev?.flee) ++r.fallbacks;
    if(!armed) ++r.dry;
    ++r.positions;
    if(!prev || prev.action!==action[id] || prev.patient!==patient || prev.guard!==guard ||
       Math.hypot(gx-prev.gx,gy-prev.gy)>8)
      r.route.push([clock-start,id,x|0,y|0,gx|0,gy|0,remaining,patient,guard,sight]);
    lastPosition[id]={flee,sight,gx,gy,patient,guard,action:action[id]};
  }
  game=await create({print(){},requests:[],onPact(){},onCpuDecision:decision,onSoloEvent:event,position,
    origins:[],roster:[],deployed:r.roster,sites:r.sites,
    director:{...director,crossingDue:()=>false,
      plan(sample) {
        const orders=director.plan(apex && r.apexAt===null ? sample : null);
        if(apex && r.apexAt===null) for(let i=0;i<orders;i++) if(director.order(i).kind===4) {
          apexOrder=i; return 1;
        }
        return 0;
      },
      order:()=>director.order(apexOrder),
      accept(_,slot) {
        assert.equal(r.apexAt,null);
        director.accept(apexOrder,slot);
        r.apexAt=clock===start ? 0 : clock+50-start;
      }
    }});
  game.FS.mkdirTree('/outbreak/packages/maps');
  game.FS.writeFile('/outbreak/packages/maps/blackwood_checkpoint.cgz',files[0]);
  game.FS.writeFile('/outbreak/checkpoint.routes',files[1]);
  assert.equal(game._match_init(0,2),1);
  game._pacing_bots();
  game._match_tick();
  clock=start;
  r.patient=game._deadline_setup(teams,seed%4,start,+late,wound,+dry,rolls)-1;
  assert.equal(r.patient>=0,!!wound,name+' placement '+r.patient);
  assert.equal(r.roster.length,r.players);
  for(const [id,s] of r.roster) { team[id]=s; if(id!==r.patient) alive.add(id); }
  for(let i=game.origins.length-1;i>0;i--) {
    random=(Math.imul(1664525,random)+1013904223)>>>0;
    const j=Math.floor((i+1)*random/4294967296);
    [game.origins[i],game.origins[j]]=[game.origins[j],game.origins[i]];
  }
  for(const node of game.origins) {
    if(r.walkers.length===n) break;
    if(game._deadline_walker(r.walkers.length,node)) r.walkers.push(node);
  }
  assert.equal(r.walkers.length,n);
  if(pred) assert(game._finale_special(1+seed%3)>=0,'Predator');
  ready=true;
  assert.equal(game._deadline_open(lead),1,'defense clock');
  game._deadline_sample();
  let injected=false;
  while(clock<roundClock.end) {
    const before=clock;
    clock=game._match_tick();
    if(clock!==roundClock.end) assert.equal(clock,before+50);
    // Apply only after combat starts. The control receives the same
    // opportunities and never forces an otherwise inactive Walker to chase.
    if(run && !injected && r.aims) {
      injected=true;
      for(let j=0;j<n && r.runners.length<3;j++) if(game._trial_run(j,6000)) r.runners.push([clock-start,j]);
    }
    if((clock-start)%500 && clock!==roundClock.end) continue;
    if(clock!==roundClock.end) { game._deadline_sample(); continue; }
    game._match_snapshot(1);
    const w=game.world;
    r.elapsed=(game.extractionTime??clock)-start;
    elapsed(r.elapsed);
    r.seats=w.seats;
    r.winners=w.winners;
    r.away=[...departed];
    r.missed=r.atBoard.filter(id=>!r.extracted.some(e=>e[1]===id));
    const end=w.players.filter(p=>team[p.id]!==undefined);
    r.standing=end.filter(p=>p.life===0).map(p=>p.id);
    r.remaining=w.defense;
    r.survivingTeams=new Set([...r.standing,...r.extracted.map(e=>e[1])].map(i=>team[i])).size;
    r.collapse=0;
    for(let s=0;s<teams;s++) {
      const deaths=r.losses.filter(loss=>loss[2]===s);
      if(deaths.some(([t],i)=>deaths[i+2]?.[0]<=t+5000)) ++r.collapse;
    }
    if(lead<=60) assert.equal(r.seats,capacity(r.players,teams));
    assert.equal(r.extracted.length,r.winners);
    assert(r.board!==null || !r.winners);
    assert(r.board===null || r.board>=lead*1000);
    if(lead===0) assert.equal(r.board,0);
    return r;
  }
  throw Error('unresolved match');
}
(async()=>{
  assert(!only || Object.hasOwn(cases,only));
  for(const name of only?[only]:Object.keys(cases))
    for(const lead of [90,60,30,15,5,0]) {
      if(lead===90 && cases[name].last) continue;
      const row=await run(name,lead);
      console.log(JSON.stringify(row));
    }
})().catch(e=>{console.error(e);process.exitCode=1;});
