const assert=require('node:assert/strict');
const fs=require('node:fs');
const {create,calls}=require('../../apps/player/radio.js');

for(const [id,[duration,...lines]] of Object.entries(calls)) {
  const clip=fs.readFileSync(__dirname+'/../../apps/player/radio/'+id+'.ogg');
  assert.equal(clip.toString('ascii',0,4),'OggS');
  assert(lines.every(([at,text])=>at<duration && text.length));
}

// Drive caption-only playback without waiting fifteen minutes.
let now=0;
const timers=new Map();
global.setTimeout=(fn,ms)=>{timers.set(fn,now+ms);return fn;};
global.clearTimeout=fn=>timers.delete(fn);
function advance(ms) {
  const end=now+ms;
  while(timers.size) {
    const [fn,at]=[...timers].sort((a,b)=>a[1]-b[1])[0];
    if(at>end) break;
    now=at;
    timers.delete(fn);
    fn();
  }
  now=end;
}
const caption={hidden:true};
const radio=create({value:0},caption,{duck:on=>assert(!on)});
const report=(mask,extraction)=>radio.report({players:[],timeMs:600000,extraction},mask);
function check(id) {
  const [duration,...lines]=calls[id];
  let elapsed=0;
  for(const [at,text] of lines) {
    advance(at-elapsed);
    assert.equal(caption.hidden,false);
    assert.equal(caption.textContent,text);
    elapsed=at;
  }
  advance(duration-elapsed);
  assert(caption.hidden);
}
radio.clock(0);
radio.clock(1000);
check('gather');
report(7);
report(7);
check('three');
report(5);
check('two');
const defense={boarding:660000,remainingMs:60000};
report(4,defense);
report(4,{...defense,boarding:0,paused:true});
check('confirmed');
assert.equal(timers.size,0);
report(4,defense);
check('defend');
report(4,defense);
report(4,{...defense,remainingMs:0});
check('board');
radio.clock(839999);
assert.equal(timers.size,0);
radio.clock(840000);
check('minute');
radio.clock(889999);
assert.equal(timers.size,0);
radio.clock(890000);
check('ten');
radio.clock(899999);
assert.equal(timers.size,0);
for(const state of [{phase:'Results'},{players:[{id:0,life:'extracted'}]}]) {
  const r=create({value:0},caption,{duck:on=>assert(!on)});
  r.clock(0);
  advance(300);
  r.report(state,0);
  r.clock(890000);
  assert(caption.hidden && !timers.size);
}
const threats=create({value:0},caption,{duck:on=>assert(!on)});
threats.warn('Gold',10000);
threats.warn('Gold',10001);
threats.warn('Blue',11000);
check('threatGold');
assert.equal(timers.size,0);
threats.warn('Blue',45000);
check('threatBlue');
threats.warn('Red',850000);
assert.equal(timers.size,0);
threats.betrayal();
threats.betrayal();
check('betrayal');
threats.rogue();
threats.rogue();
check('rogue');
threats.rogue();
check('rogue');
console.log('Command calls, threat cooldowns, repeated updates, mute and round end passed.');
const tasks=create({value:0},caption,{duck:on=>assert(!on)});
tasks.report({timeMs:300000,players:[]},7);
check('three');
tasks.report({timeMs:310000,players:[]},7);
check('ops');
for(const id of ['cache','intel','salvage']) {
  tasks.opportunity(id);
  tasks.opportunity(id);
  check(id);
}
assert.equal(timers.size,0);
tasks.stop();
tasks.opportunity('cache');
assert.equal(timers.size,0);
