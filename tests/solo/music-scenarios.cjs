// Run with node tests/solo/music-scenarios.cjs
const assert=require('node:assert/strict');
const {select,titles,create}=require('../../apps/player/music.js');
const {existsSync}=require('node:fs');
for(const id of Object.keys(titles)) assert.ok(existsSync(__dirname+'/../../apps/player/score/'+id+'.ogg'),id);

const survivor={id:0,life:'active',position:[100,100],region:'NW'};
const state={phase:'Gather',players:[survivor]};
const actor=(kind,x,idle=false)=>({kind,x,y:100,idle});
const music=(...actors)=>select({state,world:{actors}});
assert.equal(music(),'gather');
assert.equal(music(actor('Walker',106,true),actor('Apex',500)),'gather');
assert.equal(music(actor('Walker',110)),'pursuit');
const crowd=Array.from({length:6},(_,i)=>actor('Walker',112+i));
assert.equal(music(...crowd),'horde');
state.phase='Make the run';
assert.equal(music(),'run');
state.phase='Attempt to exit';
survivor.region='Exit';
assert.equal(music(...crowd),'exit');
for(const kind of ['Stalker','Screamer','Brute','Apex'])
  assert.equal(music(...crowd,actor(kind,155)),kind.toLowerCase());
assert.equal(music(actor('Stalker',110),actor('Brute',120),actor('Apex',130)),'apex');
survivor.life='waiting';
assert.equal(music(),'exit');
survivor.life='downed';
assert.equal(music(),'exit');
survivor.life='eliminated';
assert.equal(music(actor('Apex',110)),'death');
state.phase='Results';
survivor.life='extracted';
assert.equal(music(),null);

async function playback() {
  const played=[], levels=[];
  global.window=global;
  global.AudioContext=class {
    currentTime=0;
    createGain() {
      return {connect(){},gain:{setValueAtTime(){},linearRampToValueAtTime(){},
        cancelAndHoldAtTime(){},setTargetAtTime(v){ levels.push(v); }}};
    }
    createBufferSource() {
      return {connect(target){return target;},start(){played.push([this.buffer,this.loop]);},stop(){}};
    }
    decodeAudioData(data) {return data;}
  };
  global.fetch=async path=>({ok:true,arrayBuffer:async()=>path});
  const volume={value:100},score=create(volume);
  score.unlock();
  state.phase='Gather';
  survivor.life='active';
  const tick=async(timeMs,alerts,actors=[])=>{
    score.update({state:{...state,timeMs},world:{actors},alerts});
    await new Promise(resolve=>setImmediate(resolve));
  };
  await tick(0,[1]);
  await tick(1000,[0]);
  await tick(3000,[],crowd);
  assert.deepEqual(played,[['score/gather.ogg',true],['score/surge.ogg',false]]);
  score.duck(true);
  volume.value=0;
  score.level();
  assert.deepEqual(levels,[.25,0]);
  await tick(9000,[],crowd);
  assert.deepEqual(played.at(-1),['score/horde.ogg',true]);
  await tick(40000,[0]);
  await tick(41000,[],[actor('Apex',110)]);
  assert.deepEqual(played.at(-1),['score/apex.ogg',true]);
  survivor.life='eliminated';
  await tick(42000,[0]);
  assert.deepEqual(played.at(-1),['score/death.ogg',false]);
}
playback().then(()=>console.log('PASS '+Object.keys(titles).length+' tracks, local horde cue, volume, ducking, priority and outcomes'));
