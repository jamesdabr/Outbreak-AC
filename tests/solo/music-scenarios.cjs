// Run with node tests/solo/music-scenarios.cjs
const assert=require('node:assert/strict');
const {select,titles}=require('../../apps/player/music.js');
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
console.log('All 11 tracks present. Phase, proximity, priority and outcome checks passed.');
