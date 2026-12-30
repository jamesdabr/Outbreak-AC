// Shared by the player and the room. A timestamp orders controls within a
// server step. Only the server clock decides how much physics to simulate.
(function(root) {
  'use strict';
  const VERSION=2, MS=5, SLICES=10, MAX_BATCH=5, HISTORY=128;
  const {roundClock}=typeof module!=='undefined' && module.exports ? require('./director.js') : root.BlackwoodDirector;
  const FIRE=1, RELOAD=2, AID=4, JUMP=8, CROUCH=16, USE=32, DROP=64, SCOPE=128, TAP=256;
  const HELD=FIRE|AID|CROUCH|USE|SCOPE;
  const integer=(n,min,max)=>Number.isSafeInteger(n) && n>=min && n<=max;
  const stamp=ms=>Math.floor(ms/MS);
  // [sequence, client slice, forward, right, yaw * 100, pitch * 100,
  //  buttons, weapon slot, wheel, pact target]. One-shot fields expire
  // after one slice, even if the actor keeps moving for the whole tick.
  const neutral=(seq=0,t=0,yaw=0,pitch=0)=>[seq,t,0,0,yaw,pitch,0,-1,0,-1];
  const held=row=>[...row.slice(0,6),row[6]&HELD,-1,0,-1];
  const valid=row=>Array.isArray(row) && row.length===10 &&
    integer(row[0],1,0x7fffffff) && integer(row[1],0,0x7fffffff) &&
    integer(row[2],-1,1) && integer(row[3],-1,1) &&
    integer(row[4],-36000,36000) && integer(row[5],-9000,9000) &&
    integer(row[6],0,511) && integer(row[7],-1,3) && integer(row[8],-1,1) && integer(row[9],-1,31);
  const fields=new Set(['type','life','seen','stamp','frames','reset','echo']);
  function validPacket(msg) {
    if(!msg || msg.type!=='controls' || !Object.keys(msg).every(k=>fields.has(k)) ||
       !integer(msg.life,0,0x7fffffff) || !integer(msg.seen,0,roundClock.end) ||
       !integer(msg.stamp,0,0x7fffffff) || !Array.isArray(msg.frames) ||
       !integer(msg.frames.length,1,MAX_BATCH) ||
       ('echo' in msg && !integer(msg.echo,0,0x7fffffff)) ||
       ('reset' in msg && msg.reset!==true))return false;
    let previous;
    for(const row of msg.frames) {
      if(!valid(row) || row[1]>msg.stamp || msg.stamp-row[1]>64 ||
         (previous && (row[0]!==previous[0]+1 || row[1]<previous[1])))return false;
      previous=row;
    }
    return !msg.reset || (msg.frames.length===1 && !previous[2] && !previous[3] &&
      !previous[6] && previous[7]===-1 && !previous[8] && previous[9]===-1);
  }

  // Consume transitions in order. A press and release in the same 5 ms
  // interval can share a position, but cannot erase the action edge.
  function consume(base,events,from,until,visit,onTrigger) {
    let at=0,row=base;
    for(let slice=from;slice<until;slice++) {
      let action=0,slot=-1,cycle=0,pact=-1,trigger=null;
      while(at<events.length && events[at][1]<=slice) {
        const next=events[at++];
        if((next[6]&FIRE) && !(row[6]&FIRE)) {
          if(!trigger)trigger=next;
          if(onTrigger)onTrigger(next);
        }
        row=next;
        action|=row[6]&~HELD;
        if(row[7]>=0)slot=row[7];
        if(row[8])cycle=row[8];
        if(row[9]>=0)pact=row[9];
      }
      visit(slice,row,action,slot,cycle,pact,trigger);
    }
    return {row:held(row),count:at};
  }

  class InputLog {
    constructor() {
      this.sequence=0;
      this.lastSend=-Infinity;
      this.reset();
    }
    reset() {
      this.history=[];
      this.sent=this.sequence;
      this.neutralize=true;
      this.resetSequence=this.sequence+1;
    }
    needsReset(me) {
      // There can always be newer packets in flight. Only wait for the
      // previous neutral sample, never the last outgoing heartbeat.
      return me.resync && !this.neutralize && me.ack>=this.resetSequence;
    }
    capture(now,forward,right,yaw,pitch,buttons,slot=-1,cycle=0,pact=-1) {
      if(this.history.length>=HISTORY)return false;
      const at=Math.max(this.history.at(-1)?.[1]||0,stamp(now));
      const row=[++this.sequence,at,forward,right,Math.round((yaw%360)*100),Math.round(Math.max(-90,Math.min(90,pitch))*100),
        buttons,slot,cycle,pact];
      this.history.push(row);
      return row;
    }
    retire(seq) {
      while(this.history.length && this.history[0][0]<=seq)this.history.shift();
    }
    flush(now,state,life,send) {
      if(now-this.lastSend<20)return;
      const current=stamp(now);
      let frames=this.history.filter(row=>row[0]>this.sent).slice(0,MAX_BATCH);
      if(!frames.length)return;
      if(current-frames[0][1]>64)return false;
      // A callback may capture another row on the next slice while waking
      // the sender. Never serialize a row dated after its packet.
      frames=frames.filter(row=>row[1]<=current);
      if(!frames.length)return;
      if(this.neutralize)frames=frames.slice(0,1);
      const packet={type:'controls',life,seen:state.time,stamp:current,frames};
      if(this.neutralize)packet.reset=true;
      if(state.echo!==undefined)packet.echo=state.echo;
      if(!send(packet))return;
      this.neutralize=false;
      this.lastSend=now;
      this.sent=frames.at(-1)[0];
      return true;
    }
  }

  // One timeline per connection. Keep receipt, retirement and application
  // separate so a queued control is never mistaken for a simulated control.
  class Timeline {
    constructor() {
      this.received=this.retired=this.applied=this.rejected=0;
      this.clear();
    }
    clear() {
      this.queue=[];
      this.base=neutral(this.retired);
      this.offset=null;
      this.through=0;
      this.lastStamp=-1;
      this.lastSeen=-1;
      this.lastInput=-Infinity;
      this.life=-1;
      this.trigger=0;
    }
    discard(requireReset=false) {
      this.rejected+=this.received-this.retired;
      this.retired=this.received;
      const yaw=this.base[4],pitch=this.base[5];
      this.clear();
      this.base=neutral(this.retired,0,yaw,pitch);
      this.resync=requireReset;
    }
    receive(msg,time,life,phase=0,expired=false) {
      if(!validPacket(msg) || msg.seen>time)return false;
      const first=msg.frames[0],last=msg.frames.at(-1);
      if(last[0]<=this.received)return true;
      if(!msg.reset && (first[0]!==this.received+1 || first[1]<this.lastStamp ||
          msg.seen<this.lastSeen))return false;
      if(msg.reset)this.discard();
      this.received=last[0];
      if(expired || this.resync || msg.life!==life || time-msg.seen>350 || this.queue.length+msg.frames.length>32) {
        this.discard(true);
        return true;
      }
      const start=stamp(time);
      const arrival=start+Math.max(0,Math.min(SLICES-1,stamp(phase)));
      if(this.offset===null)this.offset=Math.max(start-first[1],arrival-msg.stamp);
      // Do not let a stalled, forged or discontinuous browser clock
      // accumulate future movement or release old actions on recovery.
      if(Math.abs(msg.stamp+this.offset-arrival)>40) {
        this.discard(true);
        return true;
      }
      this.life=life;
      this.lastInput=time;
      this.lastStamp=last[1];
      this.lastSeen=msg.seen;
      // A late packet may contain a complete tap. Preserve its duration
      // in uncommitted slices, without revisiting any completed physics.
      const shift=Math.max(0,start-this.offset-first[1],(this.queue.at(-1)?.[1]||0)-first[1]);
      for(const row of msg.frames) {
        const copy=row.slice();
        copy[1]+=shift;
        this.queue.push(copy);
      }
      return true;
    }
    step(time,life,visit) {
      if(this.offset!==null && (life!==this.life || time-this.lastInput>=200))
        this.discard(!!(this.base[6] || this.base[2] || this.base[3] || this.queue.length));
      const from=stamp(time)-(this.offset??stamp(time));
      let buttons=0,slot=-1,cycle=0,pact=-1,shot=null;
      const rejectedTriggers=[];
      const result=consume(this.base,this.queue,from,from+SLICES,(slice,row,action,pick,wheel,mate)=>{
        buttons|=action | (row[6]&USE);
        if(pick>=0)slot=pick;
        if(wheel)cycle=wheel;
        if(mate>=0)pact=mate;
        visit(slice-from,row,action);
      },edge=>{
        this.trigger=edge[0];
        if(!shot)shot=edge;
        else rejectedTriggers.push(edge[0]);
      });
      this.base=result.row;
      if(result.count) {
        this.queue.splice(0,result.count);
        this.applied=this.retired=this.base[0];
      }
      this.through=this.offset===null?0:from+SLICES;
      buttons|=this.base[6] | (shot?FIRE:0);
      const aim=shot||this.base;
      return {buttons,slot,cycle,pact,rejectedTriggers,edge:!!shot,yaw:aim[4]/100,pitch:aim[5]/100,trigger:shot?.[0]||this.trigger};
    }
    checkpoint() {
      return {through:this.through,resync:!!this.resync,ack:this.retired,applied:this.applied,rejected:this.rejected,held:this.base};
    }
  }

  const api={VERSION,MS,SLICES,HISTORY,FIRE,RELOAD,AID,JUMP,CROUCH,USE,DROP,SCOPE,TAP,
    stamp,neutral,consume,validPacket,InputLog,Timeline};
  if(typeof module!=='undefined' && module.exports)module.exports=api;
  else root.BlackwoodNet=api;
})(globalThis);
