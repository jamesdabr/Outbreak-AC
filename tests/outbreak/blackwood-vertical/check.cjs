// Each case gets a fresh engine, a scripted player slot and no Director reinforcements.
'use strict';
const fs = require('node:fs');
const path = require('node:path');
const assert = require('node:assert/strict');
const {observe} = require('../../../apps/player/director.js');
const out = path.resolve(process.argv[2]);
const block = JSON.parse(fs.readFileSync(path.join(out,'block.json')));
const [X,Y] = block.origin;
const create = require(path.resolve(process.argv[3]||out,'vertical.cjs'));
const G = block.span-12; // Garage stair centerline, in the block's own coordinates.
function rotate(x,y,turns){
  for(let i=0;i<turns;i++) [x,y]=[-y,x];
  return [x,y];
}
function world([x,y,z]){
  const [u,v]=rotate(x,y,block.turns);
  return [X+u,Y+v,z];
}
const local=(x,y,z)=>[...rotate(x-X,y-Y,4-block.turns),z];
let ms=0;
Date.now=()=>1760000000000+ms;

async function encounter(name,player,spawns,noise,drive) {
  ms=0;
  const director=observe(()=>{},()=>27);
  const events=[], frames=[];
  const game=await create({print(){},requests:[-1,-1],onPact(){},
    director:{...director,plan(){director.plan();return 0;}},
    onSoloEvent(time,kind,actor,target,value){
      if(kind==='stall'||kind==='damage') events.push({time,kind,actor,target,value});
    }
  });
  game.FS.mkdirTree('/outbreak/packages/maps');
  game.FS.writeFile('/outbreak/packages/maps/blackwood_checkpoint.cgz',fs.readFileSync(path.join(out,'block.cgz')));
  game.FS.writeFile('/outbreak/checkpoint.routes',fs.readFileSync(path.join(out,'block.routes')));
  assert.equal(game._match_init(0),1);
  ms=game._match_tick();
  const start=ms;
  assert.equal(game._block_prepare(),block.nodes);
  if(name==='crossing') {
    for(const apex of [0,1])
      assert.equal(game._block_validate(apex),2*block.edges,'sweep every directed edge');
    for(const [x,y,z,end,hit] of [[0,0,4,16,11],[0,0,16,4,12],[-36,0,16,28,23],
                                  [-36,0,28,16,24],[0,12,4,28,28]])
      assert(Math.abs(game._block_ray(...world([x,y,z]),end)-hit)<.01,'sight and shot occlusion');
    console.log('Swept',block.edges,'edges both ways for Walker and Apex. Deck ray checks passed.');
  }
  assert.equal(game._block_player(...world(player)),1);
  const slots=spawns.map((point,i)=>game._block_infected(...world(point),name==='apex'?-1:i));
  assert(slots.every(slot=>slot>0),'failed to stage infected');
  const slot=slots[0]||0;
  if(noise) game._block_noise(...world(noise));
  function sample(){
    game._match_snapshot();
    const p=game.world.players[0],w=game.world.infected[0];
    assert.equal(game.world.infected.length,spawns.length);
    const frame={ms:ms-start,player:local(p.x,p.y,p.z),walker:w?local(w[1],w[2],w[3]):null,
                 focus:game._block_focus(slot),hp:p.hp};
    if(spawns.length>1) frame.pack=game.world.infected.map(z=>local(z[1],z[2],z[3]));
    if(process.env.TRACE && frame.ms%1000===0) console.log(name,frame.ms,frame.player,frame.walker,frame.focus);
    frames.push(frame);
    return frame;
  }
  let f=sample();
  for(let i=0;i<800;i++){
    const heading=drive?drive(f):null;
    if(heading==='finish'||f.hp<100) break;
    game._match_input(0,heading===null?0:1,0,(heading??0)+block.turns*90,0,0,-1,0);
    ms=game._match_tick();
    assert.equal(ms,start+(i+1)*50);
    f=sample();
  }
  fs.writeFileSync(path.join(out,name+'.json'),JSON.stringify({name,events,frames}));
  console.log(name, f.ms+' ms',f.player,f.walker);
  assert(!events.some(e=>e.kind==='stall'),name+' stalled');
  return {frames,events,last:f,slot};
}

async function main(){
  // Offset the approach to keep the two crossing times aligned as the span varies.
  const crossing=await encounter('crossing',[G-12,0,12],[[0,-7-(G-36)/3,0]],[0,18,0],
    f=>f.player[0]<=-24?'finish':270);
  assert(crossing.frames.every(f=>f.player[2]===12 && f.walker[2]===0 && f.focus===-1 && f.hp===100));
  assert(crossing.frames.some(f=>Math.hypot(f.player[0]-f.walker[0],f.player[1]-f.walker[1])<2),
         'the two bodies must pass directly over one another');
  assert(crossing.last.player[0]<=-24 && crossing.last.walker[1]>0);

  // Only keyboard movement and view direction after staging. Each checkpoint
  // has a required support height, including the return trip down both flights.
  const up=[[G,48,0],[G,0,12],[-36,0,12],[-36,-24,12],[-54,-24,12],
            [-54,12,24],[-36,12,24],[-36,0,24]];
  const targets=up.slice(1).concat(up.slice(0,-1).reverse());
  const walk=await encounter('climb',up[0],[],null,({player:[x,y,z]})=>{
    if(Math.hypot(x-targets[0][0],y-targets[0][1])<=1.6){
      assert(Math.abs(z-targets[0][2])<.1,'missed landing at '+targets[0]);
      targets.shift();
      if(!targets.length) return 'finish';
    }
    return Math.atan2(targets[0][0]-x,y-targets[0][1])*180/Math.PI;
  });
  assert.equal(targets.length,0,'survivor did not complete the round trip');
  assert(walk.frames.every(f=>f.hp===100 && f.player[2]>=0 && f.player[2]<=24.1));

  for(const [name,player,walker] of [
    ['sight',[G,15,12],[G,48,0]],
    ['garage',[G,0,12],[G,0,0]],
    ['bridge',[-36,0,12],[G,48,0]],
    ['roof',[-36,0,24],[-36,0,12]],
    ['down',[-36,0,12],[-36,0,24]],
    ['street',[G,48,0],[-36,0,12]],
    ['apex',[-36,0,12],[G,48,0]]
  ]){
    const {last,frames,events,slot}=await encounter(name,player,[walker],name==='sight'?null:player);
    if(name==='sight') assert(frames.some(f=>f.ms<=500 && f.focus===0),'must acquire by sight');
    assert(last.hp<100 && events.some(e=>e.kind==='damage'&&e.actor===-slot&&e.target===0),
           name+' must finish with a real infected hit');
    assert.equal(last.walker[2],player[2]);
    assert(frames.slice(1).every((f,i)=>Math.abs(frames[i].walker[2]-f.walker[2])<=1));
    if(name==='bridge'||name==='street'||name==='apex')
      assert(frames.some(f=>Math.abs(f.walker[0])<1 && f.walker[2]===12));
  }
  const pack=Array.from({length:8},(_,i)=>[G+(i%2?3:-3),45+3*Math.floor(i/2),0]);
  const target=[-36,0,12];
  const {last,frames}=await encounter('pack',target,pack,target);
  const midpoint=block.span/2-24;
  const crossings=pack.map((_,i)=>frames.find(f=>f.pack[i][0]<=midpoint && f.pack[i][2]===12)?.pack[i][1]);
  console.log('Midpoint offsets by first hit:',crossings.map(y=>y?.toFixed(1)).join(', '));
  assert(last.hp<100 && crossings.every(Number.isFinite),'the pack failed to cross to the clinic');
  if(block.inset){
    for(const side of [-1,1])
      assert(crossings.filter(y=>side*y>1.5).length>=2,'pack converged on a single bridge lane');
  }
}
main().catch(error=>{console.error(error);process.exitCode=1;});
