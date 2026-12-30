'use strict';

const {randomInt} = require('node:crypto');
const {observe} = require('../../apps/player/director.js');
const telemetry = require('../../apps/player/telemetry.js');
const createEngine = require(process.env.OUTBREAK_ENGINE || './engine.cjs');

const STEP = 50;
const DURATION = 900000;
const buttons = ['fire','reload','aid','jump','crouch','use','drop','scope','tap'];
const allowed = new Set(['type','forward','right','yaw','pitch','slot','cycle','pact',...buttons]);
const axis = value => value===0 || value===1 || value===-1;
const round = n => Math.round(n*100)/100;
const stats = () => ({hits:0,kills:0,revives:0,connected:true});

// One modularized copy of the existing Blackwood engine and Director per room.
// Neither browser runs an independent simulation or submits outcomes.
class Match {
  static async create(mode) {
    const match=new Match();
    const rogues=mode==='rogues';
    match.mode=mode;
    match.engine=await createEngine({
      print:()=>{}, onShotSound:()=>{}, requests:[-1,-1],
      onLoadout:match.telemetry.loadout,
      director:observe(report=>{
        if(!report) return;
        for(const id of report.alerts) if(match.stats[id]) match.hordeAt[id]=report.state.timeMs;
        match.telemetry.report(report);
        match.scores=match.telemetry.scores().rows;
      },()=>randomInt(0x100000000),rogues),
      onPact:(offer,mate,id)=>{ match.offers[id]=offer; },
      onRun:data=>{ match.run=data; },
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
    if(match.engine._match_init(+rogues)!==1) throw Error('Could not start Blackwood');
    match.tick(); // Engine populates the remaining roster on the first slice.
    return match;
  }

  constructor() {
    this.stats=[stats(),stats()];
    this.hordeAt=[];
    this.telemetry=telemetry.create();
    this.scores=[];
    this.positions=[];
    this.offers=[-1,-1];
    this.inputs=[null,null];
    this.events=[];
    this.blasts=[];
    this.time=0;
    this.mask=0;
    this.sites=[];
  }

  input(id,msg) {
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
    this.engine._match_leave(id);
  }

  tick() {
    const m=this.engine;
    this.inputs.forEach((input,id)=>{
      m.requests[id]=-1;
      if(!input) return;
      const stale=this.time-input.time>350;
      m._match_input(id,stale?0:input.forward,stale?0:input.right,input.yaw,input.pitch,
        stale?0:input.mask|input.pressed,input.slot,input.cycle);
      m.requests[id]=input.pact;
      input.pressed=input.cycle=0;
      input.slot=input.pact=-1;
    });
    this.time=m._match_tick();
    m._match_snapshot();
    this.world=m.world;
    // The engine clears the physical origin on death. Keep the last
    // valid camera position until a real respawn replaces it.
    for(const p of this.world.players) {
      if(p.life<2) this.positions[p.id]={x:p.x,y:p.y,z:p.z};
      else Object.assign(p,this.positions[p.id]);
    }
    this.result=this.world.result;
  }

  snapshot(id) {
    const {players,personal,props,infected,...roundState}=this.world;
    const viewer=players[id], me=personal[id];
    const near=(x,y)=>Math.abs(x-viewer.x)<=190 && Math.abs(y-viewer.y)<=190;
    // Preserve roster IDs and life states for the scoreboard, but withhold
    // remote enemy positions and other people's inventory and recon data.
    const roster=players.map(p=>{
      const common={id:p.id,life:p.life,team:p.team,returning:p.returning,...this.stats[p.id]};
      if(p.id!==id && p.team!==viewer.team && !near(p.x,p.y)) return common;
      return {...common,...p,x:round(p.x),y:round(p.y),z:round(p.z),yaw:round(p.yaw),eye:round(p.eye)};
    });
    return {type:'state',...roundState,mode:this.mode,left:Math.max(0,DURATION-this.time),
      players:roster,me:{...me,hordeAt:this.hordeAt[id],offer:this.offers[id],score:this.scores.find(row=>row.id===id)},sites:this.sites,mask:this.mask,
      run:this.run && {...this.run,secured:me.secured},
      infected:infected.filter(w=>near(w[1],w[2])).map(w=>w.map(round)),
      props:props.filter(p=>near(p[0],p[1])).map(p=>p.map(round)),
      blasts:this.blasts.filter(p=>near(p[0],p[1])),
      events:this.events.filter(e=>e[2]===id || e[3]===id)};
  }

  sent() {
    this.events.length=this.blasts.length=0;
  }
}

module.exports={Match,STEP,DURATION};
