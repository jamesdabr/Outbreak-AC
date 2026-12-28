// Offline Blackwood score. Run with Node and an FFmpeg build with libvorbis.
// No samples or soundfonts. Notes are MIDI numbers, times are quarter notes.
const {spawnSync} = require('node:child_process');
const path = require('node:path');
const rate = 32000, tau = 2*Math.PI;
const {sin, exp, tanh, round, min, max} = Math;
let seed, beat, length, left, right, ending;
const random = () => (seed = (Math.imul(seed,1664525)+1013904223)>>>0)/4294967296;
const hz = note => 440*2**((note-69)/12);
const fade = t => .5-.5*Math.cos(Math.PI*min(1,max(0,t)));
function voice(at, seconds, amp, pan, wave) {
  const start = round(at*beat*rate), count = round(seconds*rate);
  const l = amp*Math.sqrt(1-pan), r = amp*Math.sqrt(1+pan);
  for(let i=0;i<count;i++) {
    const j = (start+i)%length;
    if(ending && start+i>=length) break;
    const v = wave(i/rate,i/count)*min(1,i/45,(count-i)/160);
    left[j]+=l*v; right[j]+=r*v;
  }
}

// Bowed ensemble. Independent pitch drift and bow pressure per string.
function bow(at,note,beats,amp,pan=0,edge=.12) {
  const f=hz(note), dur=beats*beat;
  for(const side of [-1,1]) {
    const p=tau*random(), drift=.09+random()*.25;
    voice(at,dur,amp*.55,pan+side*.23,(t,x)=>{
      const a=tau*f*(1+side*.002)*t+.14*sin(tau*drift*t+p)+.025*sin(31*t+p);
      const pressure=.76+.24*sin(tau*.31*t+p);
      const core=sin(a)+.45*sin(2*a)+.29*sin(3*a)+edge*(sin(5*a)+.5*sin(7*a)+.3*sin(11*a));
      return fade(x*4)*fade((1-x)*3)*pressure*tanh(core*1.15);
    });
  }
}
// Felt keys, a loosely tensioned piano wire and long inharmonic decay.
function key(at,note,amp,pan=0,decay=1.45) {
  const f=hz(note), p=random()*tau;
  voice(at,decay*6,amp,pan,(t)=>{
    const a=tau*f*t+.012*sin(13*t+p);
    return (1-exp(-210*t))*exp(-t/decay)*(
      .68*sin(a)+.32*sin(1.0025*a)+.35*sin(2.001*a)*exp(-t*2)
      +.17*sin(3.009*a)*exp(-t*4)+.09*sin(6.13*a)*exp(-t*17));
  });
}
function iron(at,note,amp,pan=0,decay=.48) {
  const f=hz(note);
  for(const [ratio,gain] of [[1,.48],[1.493,.28],[2.37,.21],[3.93,.15],[5.17,.09],[7.41,.04]]) {
    voice(at,decay*6,amp*gain,pan,t=>sin(tau*f*ratio*t)*exp(-t*(.65+.34*ratio)/decay));
  }
}
// Resonant air, filtered separately on each side of the field.
function air(at,beats,f,amp,pan,q=3) {
  let low=0,band=0;
  voice(at,beats*beat,amp,pan,(t,x)=>{
    const c=tau*f/rate*(.89+.21*sin(7*x)+.06*sin(t*2));
    low+=c*band;
    band+=c*(2*random()-1-low-band/q);
    return band*fade(4*x)*fade(3*(1-x));
  });
}
function drum(at,note,amp,pan=0,d=.22) {
  const f=hz(note);
  let thump=0;
  voice(at,d*6,amp,pan,t=>{
    thump+=.2*(random()-.5-thump);
    const a=tau*(f*t+1.8*(1-exp(-38*t))+.7*(1-exp(-7*t)));
    return tanh(1.45*sin(a)+.36*sin(1.54*a)+.26*sin(2.01*a))*exp(-t/d)
      +thump*exp(-60*t);
  });
}
function heart(at,v) {
  drum(at,32,v,0,.105);
  drum(at+.21/beat,29,v*.62,-.08,.12);
}
function horn(at,note,beats,amp,drop=0) {
  const f=hz(note);
  let a=0;
  voice(at,beats*beat,amp,0,(t,x)=>{
    a+=tau*f/rate*2**((-drop*x+.14*sin(15*t))/12);
    return fade(x*14)*fade((1-x)*2)*tanh(1.8*sin(a)+.83*sin(2*a)+.56*sin(3.01*a)+.52*sin(4.99*a+.4*sin(9*t)));
  });
}
function strings(at,note,dur,amp,pan) {
  const f=hz(note);
  voice(at,dur*beat,amp,pan,(t,x)=>{
    const a=tau*f*t+.08*sin(32*t);
    return fade(x*10)*exp(-3*x)*fade((1-x)*5)*tanh(sin(a)+.56*sin(2*a)+.26*sin(3*a)+.19*sin(5*a));
  });
}
function mist(bars,v=1) {
  for(let b=0;b<bars;b+=4) {
    air(b*4,20,245,.21*v,-.65);
    air(b*4+6,13,480,.09*v,.6);
    air(b*4+9,9,1750,.019*v,-.25);
  }
}
function theme(at,up,v) {
  for(const [t,n,g,p] of [[0,62,1,-.23],[1.5,63,.63,.15],[2,57,.8,-.1],[5,53,.56,.28],[7.5,52,.39,-.3],[10,50,.76,0]])
    key(at+t,n+up,v*g,p);
}
function score(id) {
  switch(id) {
  case 'menu':
    mist(16);
    [38,34,31,33].forEach((n,i)=>{
      bow(16*i,n,20,.28); bow(16*i+1,n+12,15,.12,.35);
      bow(16*i+6,[57,53,51,52][i],10,.095,-.42);
      drum(i*16,26,.34,0,.8);
    });
    theme(1,0,.35); theme(33,12,.17);
    for(const [i,n] of [[17,58],[20,57],[21.5,53],[25,50],[27,45],[49,57],[53,60],[54,58],[57,52],[59.5,51]])
      key(i,n,.2,.22*sin(i),2.1);
    iron(30,66,.055,-.62,2); iron(47,57,.065,.6,2);
    break;
  case 'gather':
    mist(20,1.6);
    for(const [t,n,d,v] of [[0,38,26,.14],[9,45,16,.075],[22,39,17,.08],[35,26,25,.17],[39,50,15,.065],[55,34,21,.11],[71,33,14,.07]])
      bow(t,n,d,v,.38*sin(t),.04);
    for(const [t,n] of [[6,62],[8,63],[14,45],[37,57],[48,51],[51,50],[67,69]])
      key(t,n,.085,.53*Math.cos(t),2.5);
    iron(25,51,.06,.68,1.7); iron(26.6,51,.028,.42,.8);
    air(58,11,930,.022,-.47,18); air(18,7,695,.016,.57,25);
    break;
  case 'pursuit':
    mist(12);
    for(let b=0;b<12;b++) {
      const t=b*4;
      heart(t,.45); heart(t+2-(b%4)*.05,.35);
      if(b%4===0) bow(t,26,17,.25);
      if(b%4!==3) strings(t+1.5,[50,51,45][b%4],1.2,.18,-.25);
      if(b>3) { iron(t+.78,48,.055,.47,.12); iron(t+3.48,55,.073,-.45,.17); }
    }
    bow(7,63,11,.07,-.25); bow(24,57,18,.105,.22); air(32,14,910,.05,.42,9);
    break;
  case 'horde':
    for(let b=0;b<16;b++) {
      const t=b*4, root=[26,26,27,24,26,26,34,33][b%8];
      if(b===7 || b===15) { horn(t,root,2,.31,4); air(t,4,680,.24,-.2); continue; }
      for(const i of [0,1.5,3]) {
        drum(t+i,root+7,i===0?.52:.34,.14*sin(t+i),.24);
        strings(t+i,root+12,1.3,.28,.18);
      }
      iron(t+2,38,.26,-.36,.23); iron(t+2.064,44,.12,.44,.16);
      for(let j=0;j<8;j++) if((j+b)%3) air(t+j*.5,.29,3100,.065,.52*sin(j));
      if(b%4===0) horn(t,root,5,.24,1);
      if(b>=8) bow(t,root+31,5,.12,-.35,.28);
    }
    break;
  case 'stalker':
    mist(8,1.7);
    bow(0,38,21,.16); bow(16,37,19,.15);
    for(const t of [0,6,15,20,28]) {
      const pan=.66*sin(t+1);
      iron(t,66,.063,pan,.26); iron(t+.33,65,.04,-pan,.3);
      air(t+.5,2.7,1150,.037,-pan,14);
      strings(t+1,39,1.8,.23,pan);
    }
    bow(7,74,10,.031,-.3,.24); bow(9,75,9,.026,.34);
    break;
  case 'screamer':
    mist(8);
    for(const t of [0,16]) {
      bow(t,27,19,.23);
      for(const n of [57,63,69]) bow(t+1+(n-57)/3,n,11,.067,n===57?-.5:.36,.23);
      air(t+4,9,1130,.044,.42,27);
      horn(t+9,51,4,.12,5); iron(t+12,62,.13,-.3,1.6);
    }
    break;
  case 'brute':
    for(let b=0;b<8;b++) {
      const t=4*b;
      drum(t,28,.58,-.2,.38); drum(t+2.32,30,.49,.2,.42);
      iron(t+.07,35,.21,-.47,.9); iron(t+2.4,42,.18,.52,.7);
      if(b%2===0) horn(t+.22,b===4?31:26,5,.29,3);
      air(t+1,2,385,.16,-.3);
    }
    break;
  case 'run':
  case 'exit': {
    const last=id==='exit';
    mist(24);
    const roots=last?[26,27,34,33,26,29,31,27,34,31,27,33]:[26,26,34,34,31,31,33,33,26,29,27,33];
    for(let b=0;b<24;b++) {
      const t=4*b,n=roots[b>>1],power=.55+.43*(b%8)/7;
      if(!(b%2)) { bow(t,n,11,.23); bow(t+2,n+19,7,.082,.38); }
      if(b%8===7) { air(t,4,770,.14,-.32); drum(t,26,.36); continue; }
      const seq=[12,19,24,19,12,19,22,19];
      for(let j=0;j<8;j++) {
        if(!last && (j===3 || (b<8 && j%2))) continue;
        strings(t+j*.5,n+seq[j],.69,power*(j%3?.15:.25),j%2?.31:-.31);
      }
      drum(t,31,.36,0,.29); drum(t+2.5,36,.23,.23,.2);
      if(b%2) iron(t+3.5,51,.105,-.4,.45);
      if(last) {
        drum(t+1.5,38,.28,-.4); iron(t+2,42,.21,.2,.31);
        if(!(b%4)) horn(t,n,6,.24,1);
        if(b>=8) bow(t+1,[62,63,57,53,52,50,51,57][b%8],5,.14,-.35,.24);
      }
    }
    theme(1,0,.19); theme(33,0,.24); theme(65,last?12:0,.19);
    break;
  }
  case 'apex':
    for(const t of [0,16,32]) {
      const n=t===16?27:26;
      horn(t,n,8,.5,2); horn(t+.22,n+7,6,.18,2);
      bow(t+4,n+24,11,.13,.42,.25);
      for(const i of [0,.75,4,7.5,8,11]) {
        drum(t+i,29,.58,.15*sin(i),.42);
        iron(t+i+.02,34,.19,-.38,.81);
      }
      air(t+8,6,485,.17,.34); bow(t+8,63,7,.081,-.43);
    }
    break;
  case 'death':
    for(const [t,v] of [[0,.45],[1.6,.32],[3.6,.21],[6.4,.1]]) heart(t,v);
    key(.3,62,.19,-.24); key(2,51,.109,.24); key(4,50,.09);
    air(0,8,230,.13,.18); break;
  }
}
function render(id,bpm,bars,level) {
  ending=id==='death'; seed=12345+id.charCodeAt(0)*bpm;
  beat=60/bpm; length=round(rate*beat*4*bars);
  left=new Float32Array(length); right=new Float32Array(length);
  score(id);
  // Diffuse stereo room. Warm up the delays across the loop point.
  for(const [channel,other,offset] of [[left,right,0],[right,left,11]]) {
    const delays=[1297,1559,1769,2017,2423,2999].map(n=>new Float32Array(n+offset));
    const smooth=new Float64Array(delays.length);
    const dry=channel.slice();
    for(let i=ending?0:-rate*6;i<length;i++) {
      const j=(i+length)%length;
      let wet=0;
      for(let k=0;k<delays.length;k++) {
        const d=delays[k], h=(i+rate*6)%d.length;
        smooth[k]+=.41*(d[h]-smooth[k]);
        d[h]=dry[j]+other[j]*.19+.81*smooth[k];
        wet+=smooth[k];
      }
      if(i>=0) channel[i]=dry[j]+wet*.105;
    }
  }
  const samples=new Float32Array(length*2);
  let sum=0;
  for(let i=0;i<length;i++) sum+=left[i]**2+right[i]**2;
  const scale=level/Math.sqrt(sum/(2*length));
  for(let i=0;i<length;i++) {
    const envelope=ending?fade((length-i)/(4*rate)):1;
    samples[2*i]=.88*tanh(left[i]*scale)*envelope;
    samples[2*i+1]=.88*tanh(right[i]*scale)*envelope;
  }
  const res=spawnSync(process.env.FFMPEG||'ffmpeg',['-loglevel','error','-y','-f','f32le','-ar',String(rate),'-ac','2','-i','-','-c:a','libvorbis','-q:a','3',path.join(__dirname,id+'.ogg')],{input:Buffer.from(samples.buffer)});
  if(res.error || res.status) throw res.error||Error(String(res.stderr));
  console.log(id,length/rate);
}
for(const spec of [
  ['menu',64,16,.114],['gather',60,20,.077],['pursuit',96,12,.122],
  ['horde',128,16,.154],['stalker',72,8,.10],['screamer',80,8,.11],
  ['brute',72,8,.136],['run',112,24,.125],['exit',128,24,.144],
  ['apex',80,12,.16],['death',60,3,.094]
]) render(...spec);
