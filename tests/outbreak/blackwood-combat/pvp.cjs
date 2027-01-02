// Two crossed factors in the weapon comparison. In other cases mirror the
// CPU slots while keeping a location's geometry and facing fixed.
'use strict';
const fs=require('node:fs'), path=require('node:path'), assert=require('node:assert/strict');
const {observe}=require('../../../apps/player/director.js');
const [out,seedArg,only]=process.argv.slice(2);
const create=require(path.resolve(out,'gameplay.cjs'));
const map=fs.readFileSync(path.join(out,'checkpoint.cgz'));
const routes=fs.readFileSync(path.join(out,'checkpoint.routes'));
const pistol=1, shotgun=3, rifle=6;
const cases={
  close:{range:8}, medium:{}, far:{range:44,feud:true},
  'unprovoked-far':{range:44}, 'unprovoked-cautious':{style:1},
  'north-south':{vertical:true}, 'shotgun-ew':{gun:shotgun}, 'shotgun-ns':{gun:shotgun,vertical:true},
  ambush:{rear:true}, 'unequal':{swap:true}, pairs:{size:2}, squads:{size:4},
  door:{pads:[[474,495,180],[474,512,0]]},
  wall:{pads:[[468,495,180],[468,512,0]]},
  truck:{size:2,pads:[[490,518,90],[510,518,270]]},
  crossfire:{size:2,pads:[[502,570,90],[522,570,270],[512,554,180]]},
  infected:{size:2,pack:[[495,566],[495,570],[495,574],[529,566],[529,570],[529,574]]}
};
async function run(name,seed,mirror,swap) {
  const c=cases[name], count=c.size??1, gap=(c.range??20)/2;
  const pads=c.pads??(c.vertical?[[512,570-gap,180],[512,570+gap,0]]:
    [[512-gap,570,90],[512+gap,570,c.rear?90:270]]);
  const rolls=Math.imul(seed+1,2654435761)>>>0;
  const players=[], byId=[], labels=[], aims=[], targets=[], shots=[], positions=[];
  const record={case:name,seed,mirror,swap,players,firstLoss:null,firstDown:null,focus:0};
  let start=0, clock=0, live=false;
  Date.now=()=>1760000000000+seed*1000000+clock;
  function position(id,x,y,yaw,sight,range) {
    const p=byId[id], prev=positions[id], ms=clock-start;
    if(sight) p.firstSight??=ms;
    if(!prev) p.origin=[x,y,yaw,sight];
    else {
      const dx=x-prev.x,dy=y-prev.y;
      p.path+=Math.hypot(dx,dy);
      if(prev.sight && !sight && range && (prev.sight&range)) p.coverBreaks++;
      if(labels[id]) {
        const a=labels[id];
        p.actions[a]=(p.actions[a]??0)+50;
        if(a==='PvP'||a==='break contact'||a==='return fire'||a==='seek cover') {
          const angle=(prev.yaw-90)*Math.PI/180;
          p.lateral+=Math.abs(dx*Math.sin(angle)-dy*Math.cos(angle));
        }
      }
    }
    positions[id]={x,y,yaw,sight};
  }
  function event(t,kind,a,b,v,d) {
    if(!live) return;
    const ms=t-start, shooter=byId[a], victim=byId[b];
    if(process.env.TRACE && ['cpuAim','roundFired','damage','down','death','stance'].includes(kind))
      console.error(name,seed,mirror,swap,ms,kind,a,b,v,d);
    if(kind==='cpuAim') {
      if(shooter.firstAim==null) {
        shooter.firstAim=ms; shooter.firstRange=v; shooter.firstTarget=b;
      }
      if(targets[a]!=null && targets[a]!==b) shooter.switches++;
      targets[a]=b;
      aims[a]={ms,target:b,range:v};
      shooter.aims++;
      if(d) shooter.retaliations++;
    } else if(kind==='roundFired') {
      shooter.rounds++;
      const aim=aims[a];
      shots[a]={};
      if(!aim || ms-aim.ms>50 || aim.used) return;
      aim.used=true;
      shooter.firstShot??=ms;
      shooter.pvpRounds++;
      shooter.totalRange+=aim.range;
      if(players.some(q=>q.team===shooter.team && q!==shooter && aims[q.id]?.target===aim.target &&
        ms-aims[q.id].ms<=500)) record.focus++;
    } else if(kind==='damage') {
      if(a<0) victim.infectedHp+=v;
      else if(shooter.team===victim.team) shooter.friendlyHp+=v;
      else {
        shooter.rivalHp+=v;
        victim.firstWound??=ms;
        if(ms===shooter.firstShot) shooter.openingHp=(shooter.openingHp??0)+v;
        if(!shots[a]?.hit && d>0 && shots[a]) {
          shots[a].hit=true;
          shooter.hits++;
          if(ms===shooter.firstShot) shooter.openingHit=true;
        }
      }
    } else if(kind==='down') {
      victim.down??=ms;
      record.firstDown??=ms;
    } else if(kind==='death') {
      victim.death=ms;
      record.firstLoss??=ms;
    } else if(kind==='revive') record.revives=(record.revives??0)+1;
  }
  const director=observe(()=>{},()=>rolls);
  const game=await create({print(){},printErr(m){if(!m.includes('emscripten GL emulation')) console.error(m);},requests:[-1,-1],onPact(){},position,onSoloEvent:event,
    onCpuDecision(t,id,label,near,chasing) {
      if(!live) return;
      if(process.env.TRACE) console.error('decision',t-start,id,label,near,chasing);
      labels[id]=label;
      if(near>0) byId[id].aware??=t-start;
    },// Removing unrelated squads can induce a global Regroup beat. Hold
    // pacing neutral to isolate local perception and combat choices.
    director:{...director,rebuilding:()=>false,crossingDue:()=>false,plan(sample){director.plan(sample);return 0;}}});
  game.FS.mkdirTree('/outbreak/packages/maps');
  game.FS.writeFile('/outbreak/packages/maps/blackwood_checkpoint.cgz',map);
  game.FS.writeFile('/outbreak/checkpoint.routes',routes);
  assert.equal(game._match_init(0,2),1);
  clock=game._match_tick();
  start=clock=game._pvp_setup(pads.length,count,+!!c.feud,rolls);
  assert(start>0);
  for(let team=0;team<pads.length;++team) for(let rank=0;rank<count;++rank) {
    const side=team<2?team^mirror:team;
    const [x,y,yaw]=pads[side];
    const id=team+1+4*rank, gun=c.swap && team===swap?pistol:c.gun??rifle;
    const p={id,side,team,gun,path:0,lateral:0,actions:{},coverBreaks:0,
      rounds:0,aims:0,pvpRounds:0,totalRange:0,hits:0,rivalHp:0,friendlyHp:0,infectedHp:0,
      switches:0,retaliations:0};
    byId[id]=p; players.push(p);
    const offset=(rank-(count-1)/2)*4;
    // Same decision phase per slot across all contrasts. Interleave starts
    // over the normal decision interval so slot 1 doesn't always think first.
    const delay=50*(1+((seed+team+2*rank)%3));
    assert.equal(game._pvp_actor(id,x+(yaw%180?0:offset),y+(yaw%180?offset:0),yaw,c.style??0,gun,delay),1,
      name+' blocked slot '+id);
  }
  for(const [i,[x,y]] of (c.pack??[]).entries()) assert.equal(game._downed_walker(i,x,y),1);
  live=true;
  game._pvp_sample();
  while(clock-start<15000) {
    const old=clock;
    clock=game._match_tick();
    assert.equal(clock-old,50,'unexpected clock jump');
    game._pvp_sample();
    if(process.env.PVP_OPENING && (clock-start>=150 || players.some(p=>p.firstShot!=null))) break;
    const alive=new Set(players.filter(p=>p.death==null).map(p=>p.team));
    if(alive.size<=1) {
      record.winner=alive.size?[...alive][0]:null;
      break;
    }
  }
  if(process.env.PVP_OPENING) record.firstOnly=true;
  record.elapsed=clock-start;
  for(const p of players) {
    p.path=+p.path.toFixed(2); p.lateral=+p.lateral.toFixed(2);
    p.end=[positions[p.id].x,positions[p.id].y].map(v=>+v.toFixed(2));
  }
  console.log(JSON.stringify(record));
}
(async()=>{
  assert(!only || Object.hasOwn(cases,only),'unknown PvP case '+only);
  for(const seed of seedArg.split(',').map(Number)) for(const name of only?[only]:Object.keys(cases))
    for(const mirror of [0,1]) for(const swap of cases[name].swap?[0,1]:[0]) await run(name,seed,mirror,swap);
})().catch(e=>{console.error(e);process.exitCode=1;});
