'use strict';

// Run in its own process. Reproduce a room's clock and Director seed without
// allowing a browser to select either. Use performance.now() for elapsed work.
const assert = require('node:assert/strict');
const crypto = require('node:crypto');
const [mode='squads', seconds='120', seed='1', count='2', protocol='2'] = process.argv.slice(2);
const humans=Number(count), version=Number(protocol);
assert.ok(['squads','rogues'].includes(mode));
assert.ok(Number.isInteger(+seconds) && seconds>0 && seconds<=900);
assert.ok(Number.isSafeInteger(+seed) && seed>=0 && seed<=1000000);
let now=0;
Date.now=()=>1760000000000+Number(seed)*1000000+now;
const randomInt=crypto.randomInt;
crypto.randomInt=max=>{
  assert.equal(max,0x100000000);
  return Math.imul(Number(seed)+1,2654435761)>>>0;
};
const {Match,STEP}=require('../../services/match/game.cjs');
crypto.randomInt=randomInt;
const percentile=(list,p)=>list[Math.ceil(list.length*p)-1];
const round=v=>Math.round(v*100)/100;
function report(rows) {
  const times=rows.map(r=>r.total).sort((a,b)=>a-b);
  const worst=rows.reduce((a,b)=>a.total>b.total?a:b);
  return {ticks:rows.length,median:round(percentile(times,.5)),p95:round(percentile(times,.95)),
    p99:round(percentile(times,.99)),max:round(worst.total),worstAt:worst.time,
    overBudget:times.filter(t=>t>STEP).length,over100:times.filter(t=>t>100).length,
    peakInfected:Math.max(...rows.map(r=>r.infected)),
    bytesPerSecondPerClient:Math.round(rows.reduce((n,r)=>n+r.bytes,0)*1000/(rows.length*STEP*humans))};
}

(async()=>{
  const game=await Match.create(mode,{version,humans});
  const yaw=game.world.players.slice(0,humans).map(p=>p.yaw);
  const trace=crypto.createHash('sha256');
  const steps=[],phases=new Map();
  now=game.time;
  while(now<seconds*1000 && !game.result) {
    const n=steps.length;
    const start=performance.now();
    for(let id=0;id<humans;id++) {
      const angle=(yaw[id]+360+Math.floor(n/90)*47)%360;
      const buttons=Number(n%20<8)+(n%20===1?32:0);
      const stamp=n*10+2000;
      assert.ok(game.input(id,version===1?{type:'input',forward:1,right:0,yaw:angle,
        pitch:0,fire:n%20<8,use:n%20===1}:{type:'controls',life:game.world.players[id].sequence,
        seen:now,stamp,frames:[[n+1,stamp,1,0,Math.round(angle*100),0,buttons,-1,0,-1]]}));
    }
    game.tick();
    const views=game.stats.map((_,id)=>JSON.stringify(game.snapshot(id)));
    const bytes=views.reduce((sum,v)=>sum+Buffer.byteLength(v),0);
    game.sent();
    const total=performance.now()-start;
    now=game.time;
    const row={time:now,infected:game.world.infected.length,total,bytes};
    steps.push(row);
    if(!phases.has(game.world.phase))phases.set(game.world.phase,[]);
    phases.get(game.world.phase).push(row);
    // Exclude the test's trace comparison from room time. Include every actor,
    // even those outside both players' visibility radii.
    trace.update(JSON.stringify(game.world));
    for(const view of views)trace.update(view);
  }
  if(+seconds===900)assert.equal(game.result,true);
  console.log(JSON.stringify({mode,humans,version,seed:Number(seed),elapsed:now,stepMs:STEP,
    total:report(steps),phases:Object.fromEntries([...phases].map(([k,v])=>[k,report(v)])),
    digest:trace.digest('hex')},null,2));
})().catch(e=>{console.error(e);process.exitCode=1});
