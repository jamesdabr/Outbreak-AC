'use strict';

const {randomInt} = require('node:crypto');
const {observe,roundClock} = require('../../apps/player/director.js');
const telemetry = require('../../apps/player/telemetry.js');
const Net = require('../../apps/player/netcode.js');
const createEngine = require(process.env.OUTBREAK_ENGINE || './engine.cjs');

const STEP = 50;
const DURATION = roundClock.end;
const buttons = ['fire','reload','aid','jump','crouch','use','drop','scope','tap'];
const allowed = new Set(['type','forward','right','yaw','pitch','slot','cycle','pact',...buttons]);
const axis = value => value===0 || value===1 || value===-1;
const round = n => Math.round(n*100)/100;
const stats = () => ({hits:0,kills:0,revives:0,connected:true});

// One modularized copy of the existing Blackwood engine and Director per room.
// Neither browser runs an independent simulation or submits outcomes.
class Match {
  static async create(mode,{version=1,humans=2}={}) {
    if(!Number.isInteger(humans) || humans<2 || humans>(version===Net.VERSION ? 16 : 2))
      throw Error('Invalid player count');
    const match=new Match(humans);
    if(version===Net.VERSION) {
      match.timelines=match.inputs.map(()=>new Net.Timeline());
      match.weapons=match.inputs.map(()=>({trigger:0,count:0,last:null}));
    }
    else if(version!==1)throw Error('Unsupported Blackwood protocol');
    const rogues=mode==='rogues';
    match.mode=mode;
    match.engine=await createEngine({
      print:()=>{}, onShotSound:()=>{}, requests:match.inputs.map(()=>-1),
      slices:match.timelines?.map(()=>new Float32Array(Net.SLICES*5)),
      onAccepted:(id,gun,time,burst)=>{
        const w=match.weapons[id];
        w.last=[time,match.world.players[id].sequence,w.trigger,++w.count,gun,burst];
        match.decisions[id].push(w.last);
      },
      onImpact:match.timelines && ((time,shooter,id,generation,x,y,z,side,head,kill,px,py,shotTime)=>{
        const shot=match.weapons[shooter]?.last;
        // Attach the offset to the victim's rendered pose. A recycled slot
        // cannot receive an impact belonging to its previous occupant.
        match.impacts.push({px,py,data:[++match.effectId,time,id,generation,round(x),round(y),round(z),
          side,head,kill,shooter,shot?.[0]===shotTime?shot.slice(1,4):null]});
      }),
      onLoadout:match.telemetry.loadout,
      director:observe(report=>{
        if(!report) return;
        for(const id of report.alerts) if(match.stats[id]) match.hordeAt[id]=report.state.timeMs;
        match.telemetry.report(report);
        match.scores=match.telemetry.scores().rows;
      },()=>randomInt(0x100000000),rogues),
      onPact:(offer,mate,id)=>{ match.offers[id]=offer; },
      onRun:(data,routes)=>{ match.run=data; match.routes=routes; },
      onBlast:(x,y,z)=>match.blasts.push([x,y,z]),
      onExitOptions:(mask,sites)=>{ match.mask=mask; match.sites=sites; },
      onSoloEvent:(time,kind,actor,target,value,detail)=>{
        match.telemetry.event(time,kind,actor,target,value,detail);
        const player=match.stats[actor];
        if(player) {
          if(kind==='confirm') player.hits++;
          if(kind==='zombieKill' || kind==='death' && actor!==target) player.kills++;
          if(kind==='revive') player.revives++;
        }
        if(['confirm','down','death','revive','extract','out','queued','redeploy','rogue','pact','pactBroken','pactEnd','betrayal','damage','zombieKill'].includes(kind))
          match.events.push([time,kind,actor,target,value,detail]);
      }
    });
    if(match.engine._match_init(+rogues,humans)!==1) throw Error('Could not start Blackwood');
    match.tick(); // Engine populates the remaining roster on the first slice.
    return match;
  }

  constructor(humans) {
    this.stats=Array.from({length:humans},stats);
    this.hordeAt=[];
    this.telemetry=telemetry.create();
    this.scores=[];
    this.positions=[];
    this.offers=Array(humans).fill(-1);
    this.inputs=Array(humans).fill(null);
    this.decisions=this.inputs.map(()=>[]);
    this.impacts=[];
    this.shots=[];
    this.effectId=0;
    this.events=[];
    this.blasts=[];
    this.time=0;
    this.mask=0;
    this.sites=[];
  }

  input(id,msg,phase=0,expired=false) {
    if(!this.stats[id]?.connected || !msg)return false;
    if(this.timelines)return this.timelines[id].receive(msg,this.time,this.world.players[id].sequence,phase,expired);
    if(msg.type!=='input' || Object.keys(msg).some(k=>!allowed.has(k)) ||
       !axis(msg.forward) || !axis(msg.right) || !Number.isFinite(msg.yaw) || Math.abs(msg.yaw)>360 ||
       !Number.isFinite(msg.pitch) || Math.abs(msg.pitch)>90 ||
       buttons.some(k=>k in msg && typeof msg[k]!=='boolean') ||
       'slot' in msg && ![-1,0,1,2,3].includes(msg.slot) ||
       'cycle' in msg && !axis(msg.cycle) ||
       'pact' in msg && (!Number.isInteger(msg.pact) || msg.pact< -1 || msg.pact>31)) return false;
    const previous=this.inputs[id];
    const mask=buttons.reduce((v,k,i)=>msg[k] ? v|(1<<i) : v,0);
    // Keep a click even when a release packet arrives before the next slice.
    this.inputs[id]={...msg,time:this.time,mask,pressed:mask|(previous?.pressed||0),
      slot:msg.slot>=0?msg.slot:previous?.slot??-1, cycle:msg.cycle||previous?.cycle||0,
      pact:msg.pact>=0?msg.pact:previous?.pact??-1};
    return true;
  }

  leave(id) {
    this.stats[id].connected=false;
    this.inputs[id]=null;
    this.timelines?.[id].discard();
    this.engine._match_leave(id);
  }

  tick(deferView=false) {
    const m=this.engine;
    this.inputs.forEach((input,id)=>{
      m.requests[id]=-1;
      if(this.timelines) {
        if(!this.stats[id].connected)return;
        const controls=this.timelines[id], buffer=m.slices[id];
        const cmd=controls.step(this.time,this.world?.players[id].sequence??0,(i,row,action)=>{
          const offset=i*5;
          buffer[offset]=row[2];
          buffer[offset+1]=row[3];
          buffer[offset+2]=row[4]/100;
          buffer[offset+3]=row[5]/100;
          buffer[offset+4]=(row[6]&Net.CROUCH)|(action&Net.JUMP);
        });
        m._match_controls(id);
        const w=this.weapons[id];
        if(w.trigger!==cmd.trigger) {
          w.trigger=cmd.trigger;
          w.count=0;
          w.attempt=cmd.edge?cmd.trigger:0;
        }
        for(const seq of cmd.rejectedTriggers)
          this.decisions[id].push([this.time,this.world.players[id].sequence,seq,0]);
        if(this.world)m._match_input(id,0,0,cmd.yaw,cmd.pitch,cmd.buttons,cmd.slot,cmd.cycle);
        m.requests[id]=cmd.pact;
        return;
      }
      if(!input) return;
      const stale=this.time-input.time>350;
      m._match_input(id,stale?0:input.forward,stale?0:input.right,input.yaw,input.pitch,
        stale?0:input.mask|input.pressed,input.slot,input.cycle);
      m.requests[id]=input.pact;
      input.pressed=input.cycle=0;
      input.slot=input.pact=-1;
    });
    this.time=m._match_tick();
    this.weapons?.forEach((w,id)=>{
      if(w.attempt && !w.count)this.decisions[id].push([this.time,this.world.players[id].sequence,w.attempt,0]);
      w.attempt=0;
    });
    m._match_snapshot(+deferView);
    if(deferView && m.world.result)m._match_snapshot(0);
    this.world=m.world;
    this.rounded=new Map();
    // The engine clears the physical origin on death. Keep the last
    // valid camera position until a real respawn replaces it.
    for(const p of this.world.players) {
      if(p.life<2) this.positions[p.id]={x:p.x,y:p.y,z:p.z};
      else Object.assign(p,this.positions[p.id]);
    }
    if(this.timelines)for(const p of this.world.players) {
      if(p.shot && p.shot!==this.lastShots?.[p.id] && p.life<2)
        this.shots.push([this.time,p.id,p.sequence,p.gun,round(p.x),round(p.y),p.shot]);
    }
    this.lastShots=this.world.players.map(p=>p.shot);
    this.result=this.world.result;
  }

  eventsFor(id) {
    const viewer=this.world.players[id];
    const near=(x,y)=>Math.abs(x-viewer.x)<=190 && Math.abs(y-viewer.y)<=190;
    const updates={
      events:this.events.filter(e=>e[2]===id || e[3]===id),
      blasts:this.blasts.filter(p=>near(p[0],p[1]))
    };
    if(this.timelines) {
      updates.shots=this.shots.filter(s=>s[1]!==id && near(s[4],s[5]));
      updates.impacts=this.impacts.filter(e=>near(e.px,e.py) && (e.data[10]===id ||
        (e.px-viewer.x)**2+(e.py-viewer.y)**2<=60**2)).slice(-64).map(e=>e.data);
    }
    return updates;
  }

  snapshot(id) {
    const {players,personal,props,infected,...roundState}=this.world;
    const viewer=players[id], me=personal[id];
    const near=(x,y)=>Math.abs(x-viewer.x)<=190 && Math.abs(y-viewer.y)<=190;
    // Preserve roster IDs and life states for the scoreboard, but withhold
    // remote enemy positions and other people's inventory and recon data.
    const spatial=p=>{
      let row=this.rounded.get(p);
      if(!row) { row=p.map(round); this.rounded.set(p,row); }
      return row;
    };
    const roster=players.map(p=>{
      const common={id:p.id,life:p.life,team:p.team,returning:p.returning,...this.stats[p.id]};
      if(p.id!==id && p.team!==viewer.team && !near(p.x,p.y)) return common;
      return {...common,...p,x:round(p.x),y:round(p.y),z:round(p.z),yaw:round(p.yaw),eye:round(p.eye)};
    });
    if(this.timelines) {
      Object.assign(me,this.timelines[id].checkpoint(),{accepted:this.weapons[id].last,
        decisions:this.decisions[id].slice()});
    }
    return {type:'state',...roundState,mode:this.mode,left:Math.max(0,DURATION-this.time),
      players:roster,me:{...me,hordeAt:this.hordeAt[id],offer:this.offers[id],score:this.scores.find(row=>row.id===id)},sites:this.sites,mask:this.mask,
      run:this.run && {...this.run,secured:me.secured,walk:this.routes[id]},
      infected:infected.filter(w=>near(w[1],w[2])).map(spatial),
      props:props.filter(p=>near(p[0],p[1])).map(spatial),
      ...this.eventsFor(id)};
  }

  sent() {
    for(const list of this.decisions)list.length=0;
    this.events.length=this.blasts.length=this.impacts.length=this.shots.length=0;
  }
}

module.exports={Match,STEP,DURATION};
