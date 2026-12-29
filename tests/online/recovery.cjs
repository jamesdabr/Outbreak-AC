// Run inside the combined Linux test container, or pass a local supervisor PID.
// Only signal verified children of that specific Outbreak launcher.
'use strict';
const assert = require('node:assert/strict');
const fs = require('node:fs');
const {setTimeout: delay} = require('node:timers/promises');
const parent=Number(process.argv[2] || 1);
const base='http://127.0.0.1:'+process.env.PORT;
const read=file=>fs.readFileSync(file,'utf8');
assert.ok(Number.isInteger(parent) && parent>0);
assert.ok(read('/proc/'+parent+'/cmdline').split('\0').some(s=>s.endsWith('deploy/combined/start.cjs')));

function child(script) {
  const pids=read('/proc/'+parent+'/task/'+parent+'/children').trim().split(/\s+/).map(Number);
  return pids.find(pid=>{
    try { return pid>1 && read('/proc/'+pid+'/cmdline').split('\0').includes(script); }
    catch { return false; } // The previous process may have just exited.
  });
}
async function healthy() {
  const res=await fetch(base+'/healthz',{signal:AbortSignal.timeout(1000)});
  return res.ok && res.headers.get('X-Outbreak-Match')==='1' && await res.text()==='ok';
}
async function run() {
  assert.ok(await healthy());
  const match='services/match/server.cjs', web='deploy/client/Caddyfile';
  for(const script of [match,web]) {
    const before=child(script), other=script===match?web:match, sibling=child(other);
    assert.ok(before && sibling);
    process.kill(before,'SIGKILL');
    const deadline=Date.now()+10000;
    while(Date.now()<deadline) {
      await delay(100);
      if(child(script)!==before && await healthy().catch(()=>false)) break;
    }
    const after=child(script);
    assert.ok(after && after!==before && await healthy());
    assert.equal(child(other),sibling);
    console.log('PASS recovered',script,'without replacing its sibling');
  }
}
run().catch(error=>{console.error(error);process.exitCode=1;});
