// A new Node process per match resets module globals and the authority RNG.
'use strict';
const fs = require('node:fs');
const path = require('node:path');
const assert = require('node:assert/strict');
const {observe, roundClock} = require('../../../apps/player/director.js');
const [folder, town, density, plan, key, mode] = process.argv.slice(2);
const seed = Number(key), rolls = Math.imul(seed+1,2654435761)>>>0;
let clock = 0;
Date.now = () => 1760000000000 + seed*1000000 + clock;
const create = require(path.resolve(folder,'gameplay.cjs'));
const gaps = () => ({samples:0,far:0,sum:0,max:0});
const r = {splits:{},farActions:{},initialGun:{},town:+town,density,seed,rolls,formation:gaps(),fixed:gaps(),early:gaps(),down:0,death:0,
  finishes:0,fast:0,near:0,withinReach:0,assign:0,cancel:0,cover:0,revives:0,
  armed:[],rearmed:[],returns:0,shots:0,kills:0,byKind:{},pvp:0,teamDamage:0,
  wipes:[],snapshots:[],exitDeaths:{},peak:0,peakLoss5s:0};
const previous=[], deaths=[], entrants=new Set(), downAt=new Map(), check=[], returned=new Set();
const kinds=['Walker','Stalker','Screamer','Brute','Apex','Crawler'];
for(const kind of kinds) r.byKind[kind]={spawns:0,attempts:0,hp:0,hits:0,downs:0,calls:0,redirects:0};
function add(bucket,gap) {
  bucket.samples++;
  if(gap>42) bucket.far++;
  bucket.max=Math.max(bucket.max,gap);
  bucket.sum+=gap;
}
// Optional chronological evidence for a puzzling room. Keep normal timings
// free of the decision callback and extra snapshot work.
const trace = process.env.TRACE ? [] : null;
if(trace) r.trace=trace;
let sites=false;
function report(row) {
  if(!row) return;
  r.peak=Math.max(r.peak,row.world.walkers);
  if(row.world.sites.length || row.world.roam?.sites.length) sites=true;
  for(const order of row.accepted) if(order.kind!=='Redirect') r.byKind[order.kind].spawns++;
  if(row.state.exit) r.exit=row.state.exit.slice(0,2);
}
function event(t,kind,a,b,v,d) {
  if(trace && ['rescue','revive','redeploy','cpuArmed','down','death','wipe'].includes(kind))
    trace.push([t,kind,a,b,v,d]);
  switch(kind) {
    case 'formation': if(a!==b && d>=0) add(r.formation,d); break;
    case 'rescue': r[['assign','cancel','cover'][v]]++; break;
    case 'revive': r.revives++; downAt.delete(b); break;
    case 'redeploy': r.returns++; returned.add(b); break;
    case 'cpuArmed':
      if(returned.has(a)) r.rearmed.push(v);
      else { r.armed.push(v); r.initialGun[a]=v; }
      break;
    case 'wipe': r.wipes.push([t,v]); break;
    case 'presence': if(v) entrants.add(a); break;
    case 'cpuShot': r.shots++; break;
    case 'zombieKill': r.kills++; break;
    case 'attempt': if(a<0) r.byKind[kinds[d]].attempts++; break;
    case 'rally':
      r.byKind[kinds[d]].calls++;
      r.byKind[kinds[d]].redirects+=v;
      break;
    case 'damage':
      if(a<0) { r.byKind[kinds[-d-1]].hp+=v; r.byKind[kinds[-d-1]].hits++; }
      else if(a!==b) {
        if(r.starts[a][0]===r.starts[b][0]) r.teamDamage+=v;
        else r.pvp+=v;
      }
      break;
    case 'down':
      if(a<0) r.byKind[kinds[-d-1]].downs++;
      r.down++;
      downAt.set(b,t);
      check.push(b);
      break;
    case 'death': {
      r.death++;
      const cause = d===-11 ? 'wipe' : d===-10 ? 'bleed' : a<0 ? 'infected' : 'gunOrMelee';
      if(d!==-11 && d!==-10) {
        r.finishes++;
        if(t-downAt.get(b)<=2000) r.fast++;
      }
      downAt.delete(b);
      if(t>=roundClock.exit) {
        r.exitDeaths[cause]=(r.exitDeaths[cause]||0)+1;
        deaths.push(t);
        while(t-deaths[0]>5000) deaths.shift();
        r.peakLoss5s=Math.max(r.peakLoss5s,deaths.length);
      }
      break;
    }
  }
}
function stats(values) {
  values.sort((a,b)=>a-b);
  const q=p=>values[Math.ceil(p*values.length)-1]??null;
  return {n:values.length,ms:values.reduce((a,b)=>a+b,0),p95:q(.95),p99:q(.99),max:q(1),
    over50:values.filter(t=>t>50).length};
}
async function play(){
  const game=await create({print(){},requests:[],onPact(){},channels:0,
    director:observe(report,()=>rolls,false),onSoloEvent:event,
    onCpuDecision:trace ? (...args)=>trace.push([args[0],'decision',...args.slice(1)]) : undefined,
    gap(id,leader,d,action,fallback) {
      add(r.fixed,d);
      if(clock<roundClock.run) add(r.early,d);
      if(clock>=roundClock.exit) return;
      const key=fallback ? 'horde fallback' : action;
      const last=previous[id];
      if(d>42) {
        r.farActions[key]=(r.farActions[key]||0)+1;
        if(last && last.time===clock-1000 && last.leader===leader && last.d<=42)
          r.splits[key]=(r.splits[key]||0)+1;
      }
      previous[id]={leader,d,time:clock};
    }});
  const base=path.join(folder,town+'-'+density);
  game.FS.mkdirTree('/outbreak/packages/maps');
  game.FS.writeFile('/outbreak/packages/maps/blackwood_checkpoint.cgz',fs.readFileSync(base+'.cgz'));
  game.FS.writeFile('/outbreak/checkpoint.routes',fs.readFileSync(base+'.routes'));
  assert.equal(game._game_town(+plan),1);
  assert.equal(game._match_init(0,2),1);
  game._game_bots();
  const ticks=[],spawn=[];
  for(let i=0;i<=roundClock.end/50;i++) {
    sites=false;
    const before=clock, start=performance.now();
    clock=game._match_tick();
    const ms=performance.now()-start;
    ticks.push(ms);
    if(sites) spawn.push(ms);
    const sample=clock%1000===0;
    game._game_observe(+sample);
    if(i && !sample && !check.length && clock===before+50) continue;
    game._match_snapshot(1);
    const w=game.world, players=w.players;
    if(!i) {
      assert.equal(players.length,16);
      r.starts=players.map(p=>[p.team,Math.round(p.x),Math.round(p.y)]);
      assert.equal(new Set(players.map(p=>p.team)).size,4);
    }
    // Same-tick standing squadmates. This is a distance bound, not a safe path.
    for(const id of check) {
      const p=players[id];
      const gap=Math.min(...players.filter(q=>q.team===p.team && q.id!==id && !q.life)
        .map(q=>Math.hypot(q.x-p.x,q.y-p.y,q.z-p.z)));
      if(gap<=65) r.near++;
      if(gap<=6) r.withinReach++;
    }
    check.length=0;
    if(sample && clock%30000===0 && clock===before+50) r.snapshots.push([clock,...[0,1,4,3].map(k=>players.filter(p=>p.life===k).length)]);
    if(mode==='opening' && (w.result || clock>=60000)) {
      const {town,density,seed,rolls,starts,armed,wipes,down,death,peak,snapshots}=r;
      console.log(JSON.stringify({town,density,seed,rolls,starts,armed,wipes,down,death,peak,snapshots,
        openingMs:before+50}));
      return;
    }
    if(w.result) {
      assert(w.winners<=w.seats);
      Object.assign(r,{end:before+50,seats:w.seats,winners:w.winners,entrants:entrants.size,channels:game.channels,
        work:game.work,ticks:stats(ticks),spawn:stats(spawn)});
      console.log(JSON.stringify(r));
      return;
    }
    assert.equal(clock,before+50);
  }
  throw Error('No round result');
}
play().catch(e=>{console.error(e);process.exitCode=1;});
