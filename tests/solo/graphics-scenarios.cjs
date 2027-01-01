const assert=require('node:assert/strict');
const {create}=require('../../apps/player/graphics.js');
const g=create();
function frame(start,pitch=0,model='') {
  return g.frame({start,pitch,model,time:start,zone:'Gate',x:512,y:456,z:6,yaw:0,
    infected:45,models:5,rejected:80,vertices:1234,draws:23,lod:[1,2,0,1],costs:[1,1,4,1,1,1,1,0.5]});
}
assert.equal(g.summary('1280×720'),'');
frame(0);
frame(16,-20);
frame(35,-45,'gun');
frame(105);
g.reset(); // tab hidden
frame(10000,-75,'kit');
frame(10050);
const report=g.summary('1280×720');
assert.match(report,/1280×720/);
assert.match(report,/Overall · 4 frames · 25.8 FPS · mean 38.8 ms · p95 70 ms · p99 70 ms · max 70.0 ms · ≤17 ms 25.0% · >20 ms 2 · >50 ms 1/);
assert.match(report,/Level or up · 1 frame/);
assert.match(report,/Looking down 15–45° · 1 frame/);
assert.match(report,/Looking down 45°\+ · 2 frames/);
assert.match(report,/largest terrain\/sky 4.0 ms.*pitch -45°.*near aim gun/);
assert.match(report,/near aim kit/);
assert.ok(report.includes("infected submitted (full/medium/low/distant) 1.0/2.0/0.0/1.0"));
assert.ok(report.includes("aim ray 0.5 ms"));
assert.ok(report.includes("submitted by detail 1/2/0/1"));
g.reset();
frame(12000);
let text;
for(let i=1;i<=31;i++) text=frame(12000+i*1000/60)||text;
assert.match(text,/60 FPS .*16.7 ms/);
for(let i=1;i<=60;i++) frame(13000+i*1000);
assert.equal(g.summary('').split('near aim none').length-1,12);

// Attribute Director work and crowd size to the interval that follows.
const crowds=create();
function sample(start,lod,sim,actors) {
  crowds.frame({start,lod,time:start,pitch:0,x:1,y:2,z:3,yaw:0,infected:500,
    draws:1,vertices:1,models:1,rejected:0,costs:[sim,0,0,0,actors,0,0,0]});
}
sample(0,[0,0,0,0],1,0);
crowds.director({sites:[1,2]},[{kind:'Redirect'}]);
crowds.directorTiming(true,1,10,2,3,1);
crowds.director({roam:{sites:[3]}},[{kind:'Walker'},{kind:'Walker'}]);
crowds.directorTiming(false,1,0,2,0,1);
sample(15,[5,10,20,5],23,7);
sample(75,[0,0,0,7],1,2);
sample(89,[0,0,0,8],1,3);
sample(105,[0,0,0,16],1,4);
sample(122,[0,0,0,0],1,0);
crowds.director({sites:[1]},[{kind:'Walker'}]);
crowds.directorTiming(true,99,99,99,99,99);
crowds.reset();
crowds.directorTiming(true,99,99,99,99,99);
sample(2000,[0,0,0,0],2,0);
sample(2018,[0,0,0,0],1,0);
const grouped=crowds.summary('test');
assert.match(grouped,/Infected submitted 0 · 2 frames · p95 18 ms/);
assert.match(grouped,/Infected submitted 1–7 · 1 frame · p95 14 ms/);
assert.match(grouped,/Infected submitted 8–15 · 1 frame · p95 16 ms/);
assert.match(grouped,/Infected submitted 16–39 · 1 frame · p95 17 ms/);
assert.match(grouped,/Infected submitted 40\+ · 1 frame · p95 60 ms · >50 ms 1 · mean simulation\/audio 23.0 ms · characters 7.0 ms/);
assert.match(grouped,/Director offered spawn sites · 1 frame · p95 60 ms/);
assert.match(grouped,/sites 3 · spawns 2 · redirects 1/);
assert.match(grouped,/1 frame with a spawn search · mean population and routes 2.0 \| spawn search 10.0 \| wave plan 4.0 \| placement 3.0 \| report and HUD 2.0 ms/);
assert.doesNotMatch(grouped,/spawn search 99/);
crowds.director({sites:[]},[]);
crowds.directorTiming(true,1,4,1,0,1); // A scan with no legal sites still costs time.
sample(2034,[0,0,0,0],7,0);
sample(2050,[0,0,0,0],1,0);
assert.match(crowds.summary('test'),/2 frames with a spawn search · mean population and routes 1.5 \| spawn search 7.0/);
console.log('Graphics intervals, view attribution, hidden-tab reset, FPS display and bounded slow samples passed.');
