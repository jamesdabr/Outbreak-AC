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
console.log('Graphics intervals, view attribution, hidden-tab reset, FPS display and bounded slow samples passed.');
