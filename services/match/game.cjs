'use strict';

// One authoritative Highway Gate encounter. All timers and distances are
// measured on the service. Inputs have no position, hit, health or clock fields.
const STEP = 50, DURATION = 180000, HOLD = 15000, MAX_WALKERS = 16;
const APPROACH_DELAY = 3000; // Give both players time to capture the mouse.
const distance = (a,b) => Math.hypot(a.x-b.x, a.y-b.y);
const radians = Math.PI / 180;
const neutral = () => ({forward:0, right:0, yaw:0, pitch:0, fire:false, reload:false, aid:false});

function validInput(i) {
  return i && typeof i === 'object' && Object.keys(i).length === 8 && i.type === 'input' &&
    [-1,0,1].includes(i.forward) && [-1,0,1].includes(i.right) &&
    Number.isFinite(i.yaw) && Math.abs(i.yaw) <= 360 && Number.isFinite(i.pitch) && Math.abs(i.pitch) <= 90 &&
    [i.fire,i.reload,i.aid].every(value => typeof value === 'boolean');
}

class Ground {
  constructor(data) {
    Object.assign(this, data);
    this.width = data.rows[0].length;
    this.nodes = [];
    this.id = new Map();
    for (let y=this.top+2; y<this.top+this.rows.length; y+=2) {
      for (let x=this.left+2; x<this.left+this.width; x+=2) {
        if (!this.clear(x,y,1)) continue;
        this.id.set(y*1024+x,this.nodes.length);
        this.nodes.push({x,y,edges:[]});
      }
    }
    for (const p of this.nodes) {
      for (const [dx,dy] of [[2,0],[-2,0],[0,2],[0,-2]]) {
        const j=this.id.get((p.y+dy)*1024+p.x+dx);
        if (j!==undefined && this.clear(p.x+dx/2,p.y+dy/2,1)) p.edges.push(j);
      }
    }
  }
  clear(x,y,r=0) {
    const a=Math.floor(x-r)-this.left, b=Math.floor(x+r)-this.left;
    if(a<0 || b>=this.width) return false;
    for(let j=Math.floor(y-r)-this.top; j<=Math.floor(y+r)-this.top; j++) {
      const row=this.rows[j];
      if(!row || row.slice(a,b+1).includes('#')) return false;
    }
    return true;
  }
  line(a,b,r=0) {
    const count=Math.ceil(distance(a,b)*2);
    for(let i=1;i<=count;i++)
      if(!this.clear(a.x+(b.x-a.x)*i/count,a.y+(b.y-a.y)*i/count,r)) return false;
    return true;
  }
  move(p,dx,dy) {
    if(this.clear(p.x+dx,p.y,1)) p.x+=dx;
    if(this.clear(p.x,p.y+dy,1)) p.y+=dy;
  }
  nearest(p) {
    const x=Math.round(p.x/2)*2, y=Math.round(p.y/2)*2;
    let best=Infinity, result;
    for(let j=y-2;j<=y+2;j+=2) for(let i=x-2;i<=x+2;i+=2) {
      const id=this.id.get(j*1024+i);
      if(id===undefined) continue;
      const d=distance(p,this.nodes[id]);
      if(d<best) { result=id; best=d; }
    }
    return result;
  }
  // Walker routes share the same reverse search for each survivor.
  route(p) {
    const goal=this.nearest(p);
    if(goal===undefined || p.goal===goal) return;
    const next=new Int32Array(this.nodes.length).fill(-1);
    const queue=[goal];
    next[goal]=goal;
    for(const i of queue) for(const j of this.nodes[i].edges) {
      if(next[j]!==-1) continue;
      next[j]=i;
      queue.push(j);
    }
    p.goal=goal;
    p.next=next;
  }
}

class Match {
  constructor(ground) {
    this.ground=ground;
    this.gate={x:ground.exit[0],y:ground.exit[1]};
    this.players=[-2,2].map(dx=>({
      x:ground.start[0]+dx,y:ground.start[1],yaw:0,hp:100,ammo:30,shots:0,hits:0,kills:0,
      reload:0,fireAt:0,revive:0,connected:true,moving:false,firePressed:false,reloadPressed:false,input:neutral(),updated:0
    }));
    this.walkers=[];
    this.time=this.progress=this.serial=0;
    this.nextWave=12000;
    this.result=null;
    for(const [x,y] of [[512,548],[516,548],[512,518],[512,488]]) this.spawn(x,y);
  }
  spawn(x,y) {
    const slot=this.walkers.findIndex(w=>w.deadAt && this.time-w.deadAt>2000);
    if(slot<0 && this.walkers.length>=MAX_WALKERS) return;
    const id=this.ground.nearest({x,y});
    if(id===undefined) return;
    const node=this.ground.nodes[id];
    this.walkers[slot===-1?this.walkers.length:slot]=
      {x:node.x,y:node.y,hp:54,yaw:180,moving:false,swing:0,deadAt:0,id:++this.serial};
  }
  input(slot,input) {
    const p=this.players[slot];
    if(!validInput(input) || !p.connected || this.result) return false;
    // A short press can begin and end between the same two server ticks.
    p.input={...input,fire:input.fire || p.firePressed,reload:input.reload || p.reloadPressed};
    p.firePressed=p.input.fire;
    p.reloadPressed=p.input.reload;
    p.updated=this.time;
    return true;
  }
  leave(slot) {
    const p=this.players[slot];
    p.connected=false;
    p.hp=0;
    p.input=neutral();
  }
  fire(p) {
    p.shots++; p.ammo--; p.fireAt=this.time+150;
    const a=p.yaw*radians, pitch=p.input.pitch*radians;
    const dx=Math.sin(a),dy=-Math.cos(a);
    let victim, nearest=120;
    // The camera looks along the shoulder boom, offset 1.6 units right.
    for(const w of this.walkers) if(w.hp) {
      const x=w.x-p.x,y=w.y-p.y,depth=x*dx+y*dy;
      if(depth<0 || depth>=nearest || Math.abs(x*(-dy)+y*dx-1.6)>1.45) continue;
      const z=5.6+depth*Math.tan(pitch);
      if(z<0 || z>6.1 || !this.ground.line(p,w)) continue;
      victim=w; nearest=depth;
    }
    if(victim) {
      p.hits++;
      victim.hp=Math.max(0,victim.hp-27);
      if(!victim.hp) { victim.deadAt=this.time; p.kills++; }
    }
  }
  tick() {
    if(this.result) return;
    this.time+=STEP;
    const g=this.ground;
    for(const [slot,p] of this.players.entries()) {
      p.moving=false;
      p.firePressed=p.reloadPressed=false;
      if(!p.hp) { p.revive=0; continue; }
      const i=p.input, mate=this.players[1-slot];
      if(this.time-p.updated>400) { i.forward=i.right=0; i.fire=i.aid=i.reload=false; }
      p.yaw=i.yaw;
      if(p.reload && p.reload<=this.time) { p.reload=0; p.ammo=30; }
      if((i.reload || !p.ammo) && !p.reload && p.ammo<30) p.reload=this.time+1500;
      if(i.aid && mate.connected && !mate.hp && distance(p,mate)<5 && g.line(p,mate)) {
        p.revive+=STEP;
        if(p.revive>=3000) { mate.hp=40; p.revive=0; }
        continue;
      }
      p.revive=0;
      const a=p.yaw*radians, step=.8/Math.max(1,Math.hypot(i.forward,i.right));
      p.moving=!!(i.forward||i.right);
      g.move(p,step*(i.forward*Math.sin(a)+i.right*Math.cos(a)),
               step*(i.right*Math.sin(a)-i.forward*Math.cos(a)));
      if(i.fire && p.ammo && !p.reload && p.fireAt<=this.time) this.fire(p);
    }
    const living=this.players.filter(p=>p.hp);
    if(!living.length) { this.result='overrun'; return; }
    if(this.time>=this.nextWave) {
      const lead=living.reduce((a,b)=>a.y<b.y?a:b);
      const y=Math.max(452,lead.y-30);
      for(const [x,sy] of [[504,y],[520,y],[512,Math.min(578,lead.y+26)]])
        if(living.every(p=>distance(p,{x,y:sy})>10)) this.spawn(x,sy);
      this.nextWave+=7000;
    }
    for(const w of this.walkers) if(w.hp && this.time>=APPROACH_DELAY) {
      const p=living.reduce((a,b)=>distance(a,w)<distance(b,w)?a:b);
      const range=distance(w,p);
      w.moving=false;
      if(range<3.3 && g.line(w,p)) {
        if(w.swing<=this.time) { w.swing=this.time+1050; p.hp=Math.max(0,p.hp-14); }
        continue;
      }
      let goal=p;
      if(!g.line(w,p,1)) {
        g.route(p);
        const here=g.nearest(w);
        goal=g.nodes[p.next?.[here]] || p;
      }
      const angle=Math.atan2(goal.x-w.x,w.y-goal.y);
      w.yaw=angle/radians;
      w.moving=true;
      g.move(w,.24*Math.sin(angle),-.24*Math.cos(angle));
    }
    const team=this.players.filter(p=>p.connected);
    if(!team.some(p=>p.hp)) this.result='overrun';
    else if(this.time>=DURATION) this.result='timeout';
    else if(team.every(p=>p.hp && distance(p,this.gate)<=8)) {
      this.progress+=STEP;
      if(this.progress>=HOLD) this.result='extracted';
    } else this.progress=0;
  }
  snapshot() {
    return {type:'state',time:this.time,left:DURATION-this.time,hold:HOLD-this.progress,
      players:this.players.map(({x,y,yaw,hp,ammo,shots,hits,kills,reload,revive,moving,connected})=>
        ({x,y,yaw,hp,ammo,shots,hits,kills,reload,revive,moving,connected})),
      walkers:this.walkers.map(w=>w.deadAt && this.time-w.deadAt>2000 ? null : w), result:this.result};
  }
}

module.exports={Ground,Match,STEP,DURATION,HOLD,validInput};
