'use strict';

// PID 1 for the combined image. Keep the public Render port on Caddy and
// give only the match process a loopback listener, even with old split settings.
const {spawn} = require('node:child_process');
const {resolve} = require('node:path');
const root=resolve(__dirname,'../..');
const port=process.env.PORT || '10000';
const internal=Number(port)===8081 ? '8082' : '8081';
const arena=process.argv[2] || resolve(root,'arena.json');
const children=new Set(), retries=new Set();
let stopping=false;

function stop(code) {
  if(stopping) return;
  stopping=true;
  process.exitCode=code;
  for(const timer of retries) clearTimeout(timer);
  for(const child of children) child.kill('SIGTERM');
  // A stuck child must not hold the whole deployment open indefinitely.
  setTimeout(()=>{
    for(const child of children) child.kill('SIGKILL');
  },5000).unref();
}
process.on('SIGTERM',()=>stop(0));
process.on('SIGINT',()=>stop(0));

function supervise(name,command,args,env,failures=0) {
  const started=Date.now();
  const child=spawn(command,args,{cwd:root,stdio:'inherit',env:{...process.env,...env}});
  children.add(child);
  child.on('error',error=>console.error(name,error.message));
  child.once('close',(code,signal)=>{
    children.delete(child);
    if(stopping) return;
    if(Date.now()-started>=30000) failures=0;
    console.error(name,'stopped unexpectedly',signal || code);
    if(failures>=4) {
      console.error(name,'failed repeatedly, stopping the container');
      stop(1);
      return;
    }
    const timer=setTimeout(()=>{
      retries.delete(timer);
      supervise(name,command,args,env,failures+1);
    },250*2**failures);
    retries.add(timer);
  });
}

supervise('match',process.execPath,['services/match/server.cjs',arena],
  {MATCH_BIND:'127.0.0.1',PORT:internal});
supervise('web','caddy',['run','--config','deploy/client/Caddyfile','--adapter','caddyfile'],
  {PORT:port,MATCH_UPSTREAM:'127.0.0.1:'+internal,OUTBREAK_COMBINED:'1'});
