// Browser-only state. None of these poses, effects or outcomes go to the room.
(function(root) {
  'use strict';

  // Sample a small time window instead of smoothing each frame towards a
  // moving target. A gap, teleport or new generation starts a fresh track.
  class Track {
    samples=[];
    add(time,x,y,z,yaw,life) {
      const last=this.samples.at(-1);
      if(last && (life!==last.life || time-last.time>200 || time<=last.time ||
          Math.hypot(x-last.x,y-last.y,z-last.z)>12)) this.samples.length=0;
      this.samples.push({time,x,y,z,yaw,life});
      if(this.samples.length>6)this.samples.shift();
    }
    draw(time,poses,k) {
      const s=this.samples;
      let right=s.length-1;
      while(right>1 && s[right-1].time>=time)right--;
      const b=s[right],a=s[right-1]||b;
      const blend=a===b?1:Math.max(0,(Math.min(b.time+80,time)-a.time)/(b.time-a.time));
      poses[k+1]=a.x+(b.x-a.x)*blend;
      poses[k+2]=a.y+(b.y-a.y)*blend;
      poses[k+3]=a.z+(b.z-a.z)*blend;
      poses[k+4]=a.yaw+(((b.yaw-a.yaw)%360+540)%360-180)*Math.min(1,blend);
    }
  }

  // A trigger plus ordinal identifies a shot even for a held automatic.
  // The cue fires once, while the impulse can be reconstructed during replay.
  class Weapon {
    constructor(cue) {
      this.cue=cue;
      this.played=new Set();
      this.reset();
    }
    reset() {
      this.trigger=0;
      this.ordinal=0;
      this.last=-Infinity;
      this.pending=[];
      this.confirmed=0;
      this.burst=0;
    }
    announce(gun,predicted,trigger,index) {
      const key=[this.life,trigger,index].join('/');
      if(this.played.has(key))return;
      this.played.add(key);
      if(this.played.size>96)this.played.delete(this.played.values().next().value);
      this.cue(gun,predicted,trigger);
    }
    get ammo() { return Math.max(-1,this.me.ammo-this.pending.length); }
    update(self,me) {
      if(this.life!==self.sequence || this.gun!==self.gun || self.life) this.reset();
      this.life=self.sequence;
      this.gun=self.gun;
      this.me=me;
      this.delay=Math.ceil(me.delay/50)*10;
      for(const [time,life,trigger,index,gun] of me.decisions) {
        if(life!==this.life)continue;
        const pos=this.pending.findIndex(p=>p.trigger===trigger && (!index || p.index===index));
        if(pos!==-1)this.pending.splice(pos,1);
        if(index) {
          if(time<=this.confirmed)continue;
          this.announce(gun,false,trigger,index);
          this.confirmed=time;
          if(trigger===this.trigger)this.ordinal=Math.max(index,this.ordinal);
        } else if(trigger===this.trigger) {
          this.ordinal=0;
          this.last=-Infinity;
          this.burst=0;
        }
      }
      this.pending=this.pending.filter(p=>p.trigger>me.ack ||
        p.at>=me.through && (me.held[6]&1) && p.trigger===this.trigger);
      if(!me.ready || self.life)this.pending.length=0;
    }
    press(trigger,at,blocked) {
      this.trigger=trigger;
      this.ordinal=0;
      if(!blocked)this.tryShot(at);
    }
    tryShot(at) {
      const m=this.me;
      if(!this.trigger || !m.ready || this.ammo<=0 || at<m.through+Math.ceil(m.wait/5) || at-this.last<this.delay ||
         this.pending.length>=6 || ![1,3,5,6].includes(this.gun))return;
      this.burst=at-this.last<=this.delay+2?this.burst+1:1;
      this.last=at;
      this.pending.push({trigger:this.trigger,index:++this.ordinal,at,burst:this.burst});
      this.announce(this.gun,true,this.trigger,this.ordinal);
    }
    impulse(slice,from) {
      return this.pending.find(p=>Math.max(p.at,from)===slice)?.burst||0;
    }
  }

  // Keep diagnostics on this device. Durations use one clock per machine.
  class Trace {
    samples=[];
    pending=new Map();
    note(kind,...values) {
      this.samples.push([kind,...values]);
      if(this.samples.length>512)this.samples.splice(0,64);
    }
    input(row,at) {
      if(this.pending.size>=128)this.pending.delete(this.pending.keys().next().value);
      this.pending.set(row[0],{at});
    }
    sent(packet,now) {
      for(const row of packet.frames) {
        const event=this.pending.get(row[0]);
        if(event)event.sent=now;
      }
    }
    acknowledge(m,now) {
      for(const [id,e] of this.pending) if(id<=m.me.ack && !e.received) {
        e.received=now;
        this.note('ack',id,e.sent-e.at,now-e.sent,m.time,m.me.applied,m.me.rejected);
      }
      if(m.net)this.note('room',m.time,m.net);
    }
    frame(now,seq) {
      if(this.previous)this.note('frame',now-this.previous);
      this.previous=now;
      for(const [id,e] of this.pending)if(id<=seq) {
        if(!e.rendered) {
          this.note('inputFrame',id,now-e.at);
          e.rendered=true;
        }
        if(e.received) {
          this.note('confirmedFrame',id,now-e.at,now-e.received);
          this.pending.delete(id);
        }
      }
    }
  }
  const api={Track,Weapon,Trace};
  if(typeof module!=='undefined' && module.exports)module.exports=api;
  else root.BlackwoodPresentation=api;
})(globalThis);
