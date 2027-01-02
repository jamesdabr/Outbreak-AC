// Four live CPU squadmates, a fresh authority per case, and no input playback.
'use strict';
const fs=require('node:fs'), path=require('node:path'), assert=require('node:assert/strict');
const {observe}=require('../../../apps/player/director.js');
const [folder,seeds,only]=process.argv.slice(2);
const create=require(path.resolve(folder,'gameplay.cjs'));
const map=fs.readFileSync(path.join(folder,'checkpoint.cgz'));
const routes=fs.readFileSync(path.join(folder,'checkpoint.routes'));
const cases={
  five:{}, dry:{dry:true}, wounded:{hurt:true}, armour:{hurt:true,armour:true},
  running:{run:true}, stalker:{special:true}, detached:{split:true},
  thirty:{pack:30}, pincer:{pack:30,flanks:true}, cabin:{pack:30,cabin:true},
  loss:{pack:30,loss:true}, break:{pack:30,pause:true}, return:{pack:30,pause:true,again:true},
  duel:{rivals:true,pack:0}, arrival:{rivals:true,pack:30},
};
const distance=(a,b)=>Math.hypot(a.x-b.x,a.y-b.y);
const round=v=>Math.round(v*10)/10;
async function run(name,seed) {
  const c=cases[name], count=c.pack??5, x=c.cabin ? 474 : 512, y=c.cabin ? 491 : 576;
  const rolls=Math.imul(seed+1,2654435761)>>>0;
  let clock=0,start=null,dt=0,scripted=false;
  Date.now=()=>1760000000000+seed*1000000+clock;
  const players=Array.from({length:4},(_,i)=>({
    id:i+3,damage:0,fleeDamage:0,shots:0,kills:0,downs:0,deaths:0,
    starts:0,fleeMs:0,clearMs:0,aloneMs:0,farMs:0,followMs:0,flips:0,
    coverMs:0,stationaryMs:0,reloadMs:0,transitions:[],
  }));
  const state=players.map(()=>({}));
  const r={case:name,seed,players,inputs:[],events:[],maxGap:0,splitMs:0,standing:4,
    retreatAt:null,escapeAt:null,regroupAt:null,clearedTogetherAt:null,
    pvpBefore:0,pvpAfter:0,coflightMs:0,alignedMs:0};
  function event(t,kind,a,b,v,d) {
    if(start===null) return;
    const p=players[a-3],q=players[b-3],at=t-start;
    if(kind==='roundFired' && p) {p.shots++;p.firstShot??=at;}
    if(kind==='zombieKill' && p) {
      p.kills++;
      if(p.escapedAt!=null && !state[a-3].fall) p.reengageAt??=at;
    }
    if(kind==='damage' && q && !scripted) {
      q.damage+=v;
      if(state[b-3].fall && !state[b-3].down) q.fleeDamage+=v;
      if(a>=7) r[at<=600?'pvpBefore':'pvpAfter']+=v;
    }
    if(kind==='down' && q) {
      q.downs++;
      state[b-3].down=true;
      q.clearMs=0;
      if(!scripted && q.starts && q.escapedAt==null) q.caught=true;
    }
    if(kind==='revive' && q) state[b-3].down=false;
    if(kind==='death' && q) q.deaths++;
    if(['damage','down','death','revive','rescue','zombieKill'].includes(kind) && (p||q))
      r.events.push([at,kind,a,b,v,d]);
  }
  function response(id,x,y,lead,near,chasing,gap,eta,hp,armour,allies,flags,gx,gy,kind,speed) {
    const ready=flags&1,unsafe=(flags>>1)&1,fall=(flags>>3)&1;
    const p=players[id-3],s=state[id-3];
    if(s.x!==undefined) {s.dx=x-s.x;s.dy=y-s.y;}
    if(dt && fall && !s.fall) {
      p.starts++;
      p.retreatAt??=dt;
      r.retreatAt??=dt;
      s.since=dt;
      p.clearMs=0;
    }
    if(dt && s.fall && !fall) {
      if(dt-s.since<=1000) p.flips++;
      s.lastExit=dt;
    }
    if(dt && fall && !s.fall && dt-s.lastExit<=1500) p.restarts=(p.restarts??0)+1;
    Object.assign(s,{x,y,lead,fall,dt});
    const key=[s.label,lead,fall,fall?gx:'',fall?gy:''].join('/');
    if(s.key!==key) {
      p.transitions.push([dt,s.label??'initial',round(x),round(y),lead,near,chasing,round(gap),
        eta,hp,armour,s.ammo??-1,allies,fall,gx,gy,ready,kind,round(speed),unsafe]);
      s.key=key;
    }
    if(!dt) return;
    if(fall) p.fleeMs+=50;
    if(flags&4) p.reloadMs+=50;
    if(s.label==='cover teammate' || s.label==='cover rescue') p.coverMs+=50;
    if(Math.hypot(s.dx,s.dy)<.025) p.stationaryMs+=50;
    p.clearMs=chasing||gap<15 ? 0 : p.clearMs+50;
    if(p.starts && p.clearMs>=3000) p.escapedAt??=dt;
    if(c.cabin && y>504) p.exitedAt??=dt;
  }
  const director=observe(()=>{},()=>rolls);
  const game=await create({print(){},printErr(m){if(!m.includes('emscripten GL emulation')) console.error(m);},
    requests:[-1,-1,-1],onPact(){},onSoloEvent:event,response,
    onCpuDecision(t,id,label,near,chasing,closest,ammo) {
      if(start!==null && state[id-3]) Object.assign(state[id-3],{label,ammo});
    },
    director:{...director,rebuilding:()=>false,crossingDue:()=>false,plan(world){director.plan(world);return 0;}}});
  game.FS.mkdirTree('/outbreak/packages/maps');
  game.FS.writeFile('/outbreak/packages/maps/blackwood_checkpoint.cgz',map);
  game.FS.writeFile('/outbreak/checkpoint.routes',routes);
  assert.equal(game._match_init(0,3),1);
  clock=game._match_tick();
  start=clock=game._response_start(+!!c.rivals,rolls);
  assert(start>0);
  for(let i=0;i<(c.rivals?8:4);i++) {
    const dx=[0,-4,4,0][i%4],dy=[0,4,4,8][i%4];
    const sx=c.split && i===3 ? x-54 : x+dx, sy=i<4 ? y+dy : y-22-dy;
    const inputs=[i+3,sx,sy,c.hurt && i<2 ? 40 : 100,
        c.armour && i<2 ? 25 : 0,+!!c.dry,50*(1+(seed+i)%3)];
    r.inputs.push(inputs);
    const style=game._response_actor(...inputs);
    assert(style>=0,name+' blocked member '+i);
    if(i===0) r.style=style;
  }
  function pack() {
    for(let i=0;i<count;i++) {
      const row=Math.floor(i/5),side=c.flanks ? row%3 : c.rivals ? 1 : 0;
      const forward=13+row*2.4,across=2.4*(i%5-2);
      const px=x+(side===0?across:side===1?forward:-forward);
      const py=y+(side===0?-forward:across);
      assert.equal(game._engage_infected(i,0,px,py),i,name+' blocked Walker '+i);
      if(c.run) assert.equal(game._trial_run(i,6000),1);
    }
    if(c.special) assert(game._engage_infected(count,1,x+9,y-17)>=0,'Stalker placement');
  }
  if(!c.rivals) pack();
  game._response_sample();
  while(dt<18000 && !players.every(p=>p.deaths)) {
    if(dt===600 && c.rivals) pack();
    if(dt===600 && c.loss) {
      r.leader=state.find(s=>s.dt===dt).lead;
      scripted=true;
      game._downed_wound(r.leader);
      scripted=false;
    }
    if(dt===3000 && c.pause) r.removed=game._response_break(count);
    if(dt===10000 && c.again) {
      // Introduce one fresh reachable visual contact near the current leader.
      const leader=state.find(s=>s.dt===dt);
      if(leader) {
        const origin=state[leader.lead-3];
        for(let i=0;i<16 && !r.contact;i++) {
          const angle=i*Math.PI/8;
          const spot={x:origin.x+15*Math.cos(angle),y:origin.y+15*Math.sin(angle)};
          if(state.some(s=>s.dt===dt && distance(s,spot)<8)) continue;
          if(game._engage_infected(count,0,spot.x,spot.y)===count) r.contact=[round(spot.x),round(spot.y)];
        }
        assert(r.contact,'no legal return site');
      }
    }
    const old=clock;
    clock=game._match_tick();
    if(players.every(p=>p.deaths)) break;
    assert.equal(clock-old,50,name+' unexpected clock jump');
    dt=clock-start;
    game._response_sample();
    const live=players.filter(p=>state[p.id-3].dt===dt);
    r.standing=live.length;
    let spread=0;
    const flight=[];
    for(const p of live) {
      const s=state[p.id-3];
      const others=live.filter(q=>q!==p).map(q=>distance(s,state[q.id-3]));
      spread=Math.max(spread,...others);
      if(s.lead!==p.id) {
        p.followMs+=50;
        if(distance(s,state[s.lead-3])>42) p.farMs+=50;
      }
      if(others.length && Math.min(...others)>42) {
        p.aloneMs+=50;
        if(s.together && (s.isolated=(s.isolated??0)+50)>=1000) p.abandoned=true;
      } else {s.isolated=0;if(others.length) s.together=true;}
      if(s.fall && Math.hypot(s.dx,s.dy)>.05) flight.push(Math.atan2(s.dy,s.dx));
    }
    if(flight.length>=2) {
      r.coflightMs+=50;
      if(Math.hypot(flight.reduce((v,a)=>v+Math.cos(a),0),
         flight.reduce((v,a)=>v+Math.sin(a),0))/flight.length>=.8) r.alignedMs+=50;
    }
    r.maxGap=Math.max(r.maxGap,spread);
    if(spread>42) {r.splitMs+=50;r.splitAt??=dt;}
    if(live.length===4 && r.retreatAt!=null && dt-r.retreatAt>=2950 && players.every(p=>p.clearMs>=3000)) {
      r.escapeAt??=dt;
      if(spread<=42) r.clearedTogetherAt??=dt;
    }
    if(live.length===4 && r.splitAt!=null && spread<=30 && live.every(p=>!state[p.id-3].fall))
      r.regroupAt??=dt;
  }
  if(players.every(p=>p.deaths)) r.standing=0;
  r.maxGap=round(r.maxGap);
  r.duration=Math.min(18000,clock-start);
  console.log(JSON.stringify(r));
}
(async()=>{
  assert(!only || Object.hasOwn(cases,only),'unknown case');
  for(const seed of seeds.split(',').map(Number))
    for(const name of only?[only]:Object.keys(cases)) await run(name,seed);
})().catch(e=>{console.error(e);process.exitCode=1;});
