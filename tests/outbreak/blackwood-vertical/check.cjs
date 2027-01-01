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
    director:{...director,plan(sample){director.plan(sample);return 0;}},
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
  assert.equal(game._block_prepare(block.highway && !block.town ? 0 : 1),block.nodes);
  if(name==='bank-back' && block.town)
    assert.equal(game._block_queries(),512,'indexed routes, shots and spawn sight must match full searches');
  function sightline(label,a,b,open){
    for(const [start,end] of [[a,b],[b,a]])
      assert.equal(game._block_sightline(...world(start),...world(end)),Number(open),label);
  }
  if(name==='parking'){
    const x=block.gap;
    sightline('bridge to landing',[0,0,16],[x+18,0,16],true);
    sightline('core screens ramp turn',[0,0,16],[x+block.garage+6,-7,16],false);
  }
  if(name==='traverse' && block.name==='DINER'){
    sightline('delivery flank',[24,-6,4.5],[12,block.depth+3,4.5],false);
    sightline('serving hatch',[21,25,4.5],[21,37,4.5],true);
  }
  if(name==='traverse' && block.name==='TOWNHOUSE'){
    sightline('upstairs street view',[36,9,16.5],[36,-9,16.5],true);
    sightline('rear approach',[24,-6,4.5],[12,block.depth+3,4.5],false);
  }
  if(name==='crossing') {
    for(const apex of [0,1])
      assert.equal(game._block_validate(apex),2*block.edges,'sweep every directed edge');
    for(const [x,y,z,end,hit] of [[0,0,4,16,11],[0,0,16,4,12],[-36,0,16,28,23],
                                  [-36,0,28,16,24],[0,12,4,28,28]])
      assert(Math.abs(game._block_ray(...world([x,y,z]),end)-hit)<.01,'sight and shot occlusion');
    console.log('Swept',block.edges,'edges both ways for Walker and Apex. Deck ray checks passed.');
  }
  assert.equal(game._block_player(...world(player)),1);
  const slots=spawns.map((point,i)=>game._block_infected(...world(point),name.startsWith('apex')?-1:i));
  assert(slots.every(slot=>slot>0),name+' failed to stage infected');
  const slot=slots[0]||0;
  if(noise) game._block_noise(...world(noise));
  function sample(){
    game._match_snapshot();
    const p=game.world.players[0],w=game.world.infected[0];
    assert.equal(game.world.infected.length,spawns.length);
    const frame={ms:ms-start,player:local(p.x,p.y,p.z),walker:w?local(w[1],w[2],w[3]):null,
                 focus:game._block_focus(slot),hp:p.hp};
    if(block.highway) {
      frame.animation=w[7];
      frame.yaw=w[4];
      frame.once=w[8];
    }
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

async function highway(){
  // The inspection lane and shelter replace two of the original stacks.
  // Use every remaining stack, with no sound or scripted target lock.
  const top=[551,523,5];
  assert(block.stacks.length>=(block.town?8:10),'missing Highway crate stacks');
  for(const [name,player,walker] of [
    ...block.stacks.map(([x,y,z])=>['pile-'+x+'-'+y,[x,y,z],[x,y-9,0]]),
    ['crate',top,[540,523,0]],
    ['stack',top,[564,523,0]],
    ['edge',[548.5,523,5],[540,523,0]],
    ['drop',[540,523,0],top],
    ['truck',[532,512,7],[545,512,0]]
  ]){
    const {frames,last,events}=await encounter(name,player,[walker]);
    assert(last.hp<100 && events.some(e=>e.kind==='damage'&&e.actor===-1&&e.target===0),
           name+' must end with a Walker hit');
    assert(frames.every(f=>Math.abs(f.player[2]-player[2])<.05),'survivor fell off cover');
    if(name==='edge'){
      assert(frames.every(f=>f.walker[2]===0),'exposed ankles are reachable from below');
      continue;
    }
    assert.equal(last.walker[2],player[2]);
    assert(frames.slice(1).every((f,i)=>Math.abs(frames[i].walker[2]-f.walker[2])<=1.25),
           name+' must move continuously');
    if(name!=='drop'){
      const pulling=frames.filter(f=>f.animation===5); // ANIM_LAND
      assert(pulling.length>=18 && pulling.every(f=>f.once && f.hp===100),'finish the pull before the strike');
    }
    if(name==='stack') assert(frames.some(f=>f.walker[2]===3),'use the lower crate');
  }
  // With both feet on the ground the crate must still block sight and damage.
  // Start opposite the middle of the crate so an idle patrol cannot
  // walk past its corner during the observation window on another seed.
  const hidden=await encounter('hidden',[560,523,0],[[546,523,0]],null,
                               f=>f.ms>=1500?'finish':null);
  assert(hidden.frames.every(f=>f.hp===100 && f.walker[2]===0 && f.focus===-1));
  // An investigation cue on the high perimeter wall must not grant wall climbing.
  const high=[432.5,446,11];
  const wall=await encounter('wall',high,[[425,446,0]],high,f=>f.ms>=2000?'finish':null);
  assert(wall.frames.every(f=>f.hp===100 && f.walker[2]===0 && f.animation!==5));
  // Highway Approach. The south face is eleven units tall. The dirt cut
  // exposes the lower courses, which can be climbed one step at a time.
  const crest=[473,598.5,11];
  for(const [name,target,start] of [
    ['bank-cut',crest,[460,594,0]],
    ['bank-slope',crest,[476,584,0]],
    ['bank-sighted',crest,[473,586,0]],
    ['bank-back',crest,[476,606,0]],
    ['bank-middle',[473,595.5,8],[476,606,0]]
  ]) {
    const {frames,last,events,slot}=await encounter(name,target,[start],name==='bank-sighted'?null:target);
    assert(last.ms<12000 && last.hp<100 &&
           events.some(e=>e.kind==='damage' && e.actor===-slot && e.target===0),name+' must reach the camper');
    assert(frames.every(f=>f.player[2]===target[2]),name+' survivor fell');
    const pull=frames.find(f=>f.animation===5);
    assert(pull && pull.walker[1]<597 && pull.walker[2]===0,name+' must use the lower face');
    if(start[1]>600) assert(frames.some(f=>f.walker[0]<467 && f.walker[2]===0),name+' must round the bank');
    assert(frames.slice(1).every((f,i)=>Math.abs(f.walker[2]-frames[i].walker[2])<=1.25),
           name+' snapped to the crest');
  }
  const pack=[[470,603,0],[473,603,0],[476,603,0],[479,603,0],
              [470,606,0],[473,606,0],[476,606,0],[479,606,0]];
  const bank=await encounter('bank-pack',crest,pack,crest);
  assert(bank.last.ms<12000 && bank.last.hp<100 && bank.last.pack.filter(p=>p[2]>0).length>=2,
         'the pack must follow the lead Walker up the bank');
  const group=[[540,523,0],[551,512,0],[551,534,0],[564,523,0],
               [542,518,0],[542,528,0],[561,516,0],[561,530,0]];
  const crowd=await encounter('surrounded',top,group);
  assert(crowd.last.hp<100 && crowd.last.pack.filter(p=>p[2]===5).length>=2,
         'Walkers must reach an occupied crate from multiple sides');
  for(const {frames} of [crowd,bank]) for(const [tick,{pack}] of frames.entries()) {
    for(const [i,[x,y,z]] of pack.entries()) {
      if(tick) assert(Math.abs(z-frames[tick-1].pack[i][2])<=2,'Walker snapped off the lip');
      for(const [u,v,h] of pack.slice(i+1))
        assert(Math.abs(h-z)>=5.95 || Math.hypot(x-u,y-v)>=1.99,'Walkers overlapped at the lip');
    }
  }
}

async function pursue(name,target,origin){
  const {last,events,slot}=await encounter(name,target,[origin],target);
  assert(last.hp<100 && Math.abs(last.walker[2]-target[2])<.05 &&
         events.some(e=>e.kind==='damage' && e.actor===-slot && e.target===0),
         block.name+' unreachable '+name);
}

async function approaches(){
  for(const [i,p] of block.approaches.entries()){
    for(const type of ['walker','apex']) await pursue(type+'-'+i,[0,0,0],p);
  }
}

async function aisle(){
  const {width:w,depth:d}=block;
  const lanes=[[[w/2-3,-3,0],[w/2-3,d+3,0],180]];
  if(block.cross) lanes.push([[-3,d/2-3,0],[w+3,d/2-3,0],90]);
  for(const [i,[start,end,yaw]] of lanes.entries()){
    const reached=({player:[x,y]})=>Math.hypot(x-end[0],y-end[1])<1.5;
    const {last}=await encounter('pass-'+i,start,[],null,f=>reached(f)?'finish':yaw);
    assert(reached(last),block.name+' obstructed entrance '+i);
    await pursue('walker-'+i,end,start);
    await pursue('apex-'+i,start,end);
  }
}

async function traverse(name,start,checkpoints){
  const path=checkpoints.slice();
  await encounter(name,start,[],null,({player:[x,y,z]})=>{
    if(Math.hypot(x-path[0][0],y-path[0][1])<=1.5){
      assert(Math.abs(z-path[0][2])<.1,'wrong level at '+path[0]);
      path.shift();
      if(!path.length) return 'finish';
    }
    return Math.atan2(path[0][0]-x,y-path[0][1])*180/Math.PI;
  });
  assert.equal(path.length,0,block.name+' blocked before '+path[0]);
}

async function service(){
  const diner=block.name==='DINER', x=block.stair;
  const front=[24,-6,0],rear=[12,block.depth+3,0];
  const flight=diner ? [[24,9,0],[x,9,0],[x,39,12],[21,39,12]]
                     : [[24,15,0],[9,15,0],[9,30,0],[39,30,12],[39,15,12],[21,15,12]];
  const kitchen=diner ? [[24,9,0],[14,9,0],[14,27,0],[13,39,0],[12,51,0]]
                      : [[24,15,0],[9,15,0],[9,45,0],[12,45,0]];
  await traverse('traverse',front,[...flight,...flight.slice(0,-1).reverse(),front]);
  await traverse('back-door',front,[...kitchen,rear]);
  for(const name of ['walker','apex']){
    await pursue(name+'-up',flight.at(-1),front);
    await pursue(name+'-rear',rear,front);
    await pursue(name+'-down',front,flight.at(-1));
  }
}

async function parkingRoute(){
  const x=block.gap,u=x+block.garage;
  const north=[u+6,32,0],turn=[u+6,-9,12],roof=[u+17,30,24],stairs=[x+29,24,24];
  await traverse('parking',north,[turn,[u+17,-9,12],roof,stairs,
    [x+29,-10,12],[x+18,-10,12],[x+18,-48,0]]);
  for(const name of ['walker','apex']){
    await pursue(name+'-ramp',turn,north);
    await pursue(name+'-roof',roof,turn);
    await pursue(name+'-street-to-roof',stairs,[x+18,-48,0]);
  }
}

async function town(){
  if(block.service) return service();
  if(block.name==='DISPATCH') await parkingRoute();
  const linked=!!block.gap;
  const bx=linked?-block.gap-block.width:0, by=linked?-24:0;
  const at=(x,y,z)=>[bx+x,by+y,z];
  const g=block.gap+18, garage=[g,-48,0], street=at(24,-9,0);
  const path=[at(24,9,0),at(9,9,0),at(9,39,12),at(21,39,12)];
  if(block.floors===3) path.push(at(21,9,12),at(9,9,12),at(9,39,24),at(21,39,24),
                               at(9,39,24),at(9,7,12),at(21,7,12),at(21,39,12));
  if(linked) path.push(at(21,24,12),[0,0,12],[g,0,12],garage);
  else if(block.name==='HAYLOFT') path.push(at(21,24,12),at(block.width+18,24,12),at(block.width+18,-12,0));
  else path.push(at(9,39,12),at(9,9,0),at(24,9,0),street);
  await traverse('traverse',street,path);
  if(block.name==='HOSPITAL'){
    const foot=at(39,block.depth+39,0),landing=at(39,block.depth+3,12);
    await traverse('courtyard',foot,[landing,at(39,block.depth-9,12),landing,foot]);
  }
  for(const [i,[,,door,exit]] of (block.wings||[]).entries()){
    const yard=at(exit+9,block.depth+block.extension+3,0);
    const room=at(door+(i?9:3),block.depth+9,12);
    await pursue('walker-wing-'+i,room,yard);
    await pursue('apex-wing-'+i,room,yard);
  }
  const hall=at(21,39,12), top=at(33,39,24);
  const cases=[['stairs',hall,street],['apex-stairs',hall,street],['down',street,hall]];
  if(block.floors===3) cases.push(['upper',top,hall],['apex-upper',top,hall],['return',hall,top]);
  if(block.name==='APARTMENTS'){
    // One cue from the top room must draw both pursuers up from the street.
    if(block.floors===3) cases.push(['street-to-top',top,street],['apex-street-to-top',top,street]);
    // A survivor standing on the mattress must still be reachable.
    const front=block.rooms[1][0]==='bedroom';
    const bed=at((front?block.width:block.rear)-6,front?6:36,13);
    cases.push(['mattress',bed,at(21,front?9:39,12)]);
  }
  if(linked){
    const under=await encounter('under',[0,0,12],[[0,0,0]],null,f=>f.ms>=800?'finish':null);
    assert(under.frames.every(f=>f.focus===-1 && f.hp===100),'deck leaked sight');
    cases.push(['skybridge',at(21,24,12),[g,0,12]],['garage',[g,0,12],garage],
               ['apex-bridge',at(21,24,12),garage]);
  }
  if(block.name==='HAYLOFT'){
    const outside=at(block.width+18,-12,0), loft=at(block.width-3,21,12);
    cases.push(['loading',loft,outside],['apex-loading',loft,outside]);
  }
  for(const c of cases) await pursue(...c);
}

async function main(){
  if(block.approaches) return approaches();
  if(block.aisle) return aisle();
  if(block.highway) return highway();
  if(block.town) return town();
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
