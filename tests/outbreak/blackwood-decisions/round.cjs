// One real Blackwood room, clocked as fast as possible. No sockets or renderer.
// Use a new process for each seed so the game clock and C++ globals start fresh.
'use strict';
const assert = require('node:assert/strict');
const fs = require('node:fs');
const path = require('node:path');
const {observe, rosterSize, roundClock} = require('../../../apps/player/director.js');
const [enginePath, folder, mode, key] = process.argv.slice(2);
const seed = Number(key);
assert(['squads','rogues'].includes(mode) && Number.isSafeInteger(seed) && seed>=0 && seed<1e6);
const rogues = mode==='rogues';
const stem = path.join(folder,mode+'-'+seed);
fs.mkdirSync(folder,{recursive:true});
// Emscripten's time(NULL) seeds the engine. Director randomness is independent.
let elapsed=0;
Date.now = () => 1760000000000 + seed*1000000 + elapsed;
const create = require(path.resolve(enginePath));
const rolls = (Math.imul(seed+1,2654435761)>>>0);
const decisions=[], moments=[], events=[], waves=[], missions=[];
const tracked=new Set(['cpuAim','stance','reputation','presence','damage','down','out','revive','redeploy','board','extract',
  'pact','pactEnd','pactBroken','rogue','death','strategy','recon','siren','cache','queued','stall']);
let exit=null;
function report(r) {
  if(!r) return;
  const {state,accepted,world}=r;
  if(state.exit) exit=state.exit.slice(0,2);
  waves.push([state.timeMs,world.walkers,world.predators,accepted.length,
    accepted.filter(a=>/HORDE|OVERRUN/.test(a.event)).length]);
}
async function run(){
  const game=await create({
    print(){},onPact(){},requests:[-1,-1],director:observe(report,()=>rolls,rogues),
    onRunEvent(...args){missions.push(args);},
    onCpuDecision(...args){decisions.push(args);},
    onSoloEvent(...args){if(tracked.has(args[1])) events.push(args);}
  });
  assert.equal(game._match_init(+rogues),1);
  elapsed=game._match_tick();
  // Retire both human slots through the service's normal disconnect API.
  // No stationary humans to attract infected or lead the squad.
  game._match_leave(0);
  game._match_leave(1);
  for(let step=1;step<=roundClock.end/50;step++){
    const before=elapsed;
    elapsed=game._match_tick();
    if(elapsed<roundClock.end) assert.equal(elapsed-before,50);
    if(elapsed<roundClock.end && elapsed%1000) continue;
    game._match_snapshot();
    const w=game.world;
    assert.equal(w.players.length,rosterSize(rogues));
    const bots=w.players.slice(2).map(p=>[p.id,p.team,p.life,p.hp,p.gun,+p.x.toFixed(2),+p.y.toFixed(2),p.moving]);
    moments.push([elapsed,w.defense,w.open,bots]);
    if(elapsed%(roundClock.run/2)===0 || w.result)
      console.log(mode,key,elapsed,w.phase,'site',exit,'seats',w.seats,'out',w.winners);
    if(w.result) {
      assert.equal(w.winners,events.filter(e=>e[1]==='extract').length);
      const trace={mode,seed,rolls,exit,seats:w.seats,winners:w.winners,decisions,events,waves,moments,missions};
      fs.writeFileSync(stem+'.json',JSON.stringify(trace));
      return;
    }
  }
  throw Error('Missing round result');
}
run().catch(e=>{console.error(e);process.exitCode=1;});
