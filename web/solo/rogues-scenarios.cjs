const assert=require('node:assert/strict');
const {observe}=require('./director.js');
const {create}=require('./telemetry.js');

let frame;
const director=observe(report=>frame=report,()=>7,true);
director.reset();
function tick(ms,paired) {
  director.begin(ms,0,null);
  for(let id=0;id<33;id++) {
    director.player(id,paired && id===32?4:id+4,0,100,-1,[144+id,144,0]);
    director.routes(id,15);
  }
  director.plan();
  director.finish();
}
tick(6000,false);
assert.equal(frame.state.rogues,true);
assert.equal(frame.state.players.length,33);
assert.equal(frame.state.match.left,33);
assert.equal(frame.state.match.teams,33);
assert.equal(frame.state.players[32].team,36);
const t=create();
t.report(frame);
t.event(6100,'pact',0,32,4,4);
tick(7000,true);
assert.equal(frame.state.match.teams,32);
t.report(frame);
t.event(7500,'damage',0,32,100,1);
t.event(7500,'pactBroken',0,32,4,36);
t.event(7500,'down',0,32,-2,1);
t.event(7500,'death',0,32,-2,-12);
const me=()=>t.scores().rows.find(p=>p.id===0);
assert.equal(me().points.PvP,0);
assert.equal(t.scores().rows.find(p=>p.id===32).team,36);
const log=t.summary().text;
assert.match(log,/PACTS AND EXTRACTION/);
assert.match(log,/formed a pact with CPU 32/);
assert.match(log,/broke a pact by hitting CPU 32/);
assert.match(t.summary().histories[32].text,/No partner available after down by You/);
assert.match(log,/deaths 1 \(0 finishes\)/);
t.event(27500,'redeploy',32,32,-2,0);
t.event(28000,'damage',0,32,100,1);
t.event(28000,'down',0,32,-2,1);
t.event(28000,'death',0,32,-2,-12);
assert.equal(me().points.PvP,125);
assert.equal(director.open(33,31),17);
assert.equal(director.open(1,1),17);
console.log('Rogue roster, pact grouping, friendly fire, personal score and seat lock passed.');
