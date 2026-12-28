const assert=require('node:assert/strict');
const {observe,rosterSize}=require('../../apps/player/director.js');
const {create}=require('../../apps/player/telemetry.js');

assert.equal(rosterSize(true),32);
assert.equal(rosterSize(false),16);
let frame;
const director=observe(report=>frame=report,()=>7,true);
director.reset();
function tick(ms,paired) {
  director.begin(ms,0,null);
  for(let id=0;id<32;id++) {
    director.player(id,paired && id===31?4:id+4,0,100,-1,[144+id,144,0]);
    director.routes(id,15);
  }
  director.plan();
  director.finish();
}
tick(6000,false);
assert.equal(frame.state.rogues,true);
assert.equal(frame.state.players.length,32);
assert.equal(frame.state.match.left,32);
assert.equal(frame.state.match.teams,32);
assert.equal(frame.state.players[31].team,35);
const t=create();
t.report(frame);
t.event(6100,'pact',0,31,4,4);
tick(7000,true);
assert.equal(frame.state.match.teams,31);
t.report(frame);
t.event(7500,'damage',0,31,100,1);
t.event(7500,'pactBroken',0,31,4,35);
t.event(7500,'down',0,31,-2,1);
t.event(7500,'death',0,31,-2,-12);
const me=()=>t.scores().rows.find(p=>p.id===0);
assert.equal(me().points.PvP,0);
assert.equal(t.scores().rows.find(p=>p.id===31).team,35);
const log=t.summary().text;
assert.match(log,/PACTS AND EXTRACTION/);
assert.match(log,/32 survivors in 32 groups/);
assert.match(log,/formed a pact with CPU 31/);
assert.match(log,/broke a pact by hitting CPU 31/);
assert.match(t.summary().histories[31].text,/No partner available after down by You/);
assert.match(log,/deaths 1 \(0 finishes\)/);
t.event(27500,'redeploy',31,31,-2,0);
t.event(28000,'damage',0,31,100,1);
t.event(28000,'down',0,31,-2,1);
t.event(28000,'death',0,31,-2,-12);
assert.equal(me().points.PvP,125);
assert.equal(director.open(32,31),16);
assert.equal(director.open(1,1),16);
tick(420000,false);
assert.equal(frame.state.match.beat,'Build');
console.log('Rogue roster, pact grouping, friendly fire, personal score and seat lock passed.');
