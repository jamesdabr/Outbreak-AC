// Attribute each frame interval to the view that produced it. CPU submission
// includes driver waits and is not a measurement of GPU execution time.
const BlackwoodGraphics = (() => {
  const stages=['simulation/audio','visibility','terrain/sky','props','characters','items','effects/HUD','aim ray'];
  const directorStages=['population and routes','spawn search','wave plan','placement','report and HUD'];
  const directorCosts=(values,count=1)=>directorStages.map((s,i)=>s+' '+(values[i]/count).toFixed(1)).join(' | ')+' ms';
  function bucket() {
    return {count:0,elapsed:0,within:0,slow:0,miss:0,max:0,ms:new Uint32Array(501),
      lod:new Uint32Array(4),costs:new Float64Array(stages.length),draws:0,vertices:0,models:0,rejected:0};
  }
  function add(b,dt,f) {
    b.count++;
    b.elapsed+=dt;
    if(dt<=17) b.within++; // Allow for browser timestamp rounding at 60 Hz.
    if(dt>20) b.miss++;
    if(dt>50) b.slow++;
    b.max=Math.max(b.max,dt);
    b.ms[Math.min(500,Math.round(dt))]++;
    for(let i=0;i<stages.length;i++) b.costs[i]+=f.costs[i]||0;
    if(f.lod) for(let i=0;i<4;i++) b.lod[i]+=f.lod[i]||0;
    b.draws+=f.draws;
    b.vertices+=f.vertices;
    b.models+=f.models;
    b.rejected+=f.rejected;
  }
  function percentile(b,p) {
    let remaining=Math.ceil(p*b.count);
    for(let i=0;i<b.ms.length;i++) if((remaining-=b.ms[i])<=0) return i===500?'500+':i;
  }
  function describe(name,b) {
    const avg=n=>(n/b.count).toFixed(1);
    return name+' · '+b.count+(b.count===1?' frame · ':' frames · ')+(1000*b.count/b.elapsed).toFixed(1)+' FPS · mean '+avg(b.elapsed)+
      ' ms · p95 '+percentile(b,.95)+' ms · p99 '+percentile(b,.99)+' ms · max '+b.max.toFixed(1)+
      ' ms · ≤17 ms '+(100*b.within/b.count).toFixed(1)+'% · >20 ms '+b.miss+' · >50 ms '+b.slow+'\n  '+stages.map((s,i)=>s+' '+avg(b.costs[i])).join(' | ')+
      ' ms\n  terrain draws '+avg(b.draws)+' · vertices '+avg(b.vertices)+' · models submitted '+avg(b.models)+' · outside view '+avg(b.rejected)+
      '\n  infected submitted (full/medium/low/distant) '+Array.from(b.lod,avg).join('/');
  }

  function create() {
    const all=bucket(), angles=[bucket(),bucket(),bucket()], spikes=[];
    const crowds=Array.from({length:5},bucket), offers=bucket();
    const searches={count:0,costs:new Float64Array(directorStages.length)};
    let prev=null, windowMs=0, count=0, peak=0, pending=null;
    function reset() { prev=pending=null; windowMs=count=peak=0; }
    function director(world,accepted) {
      // Multiple updates can be simulated before the next presentation.
      pending ??= {sites:0,spawns:0,redirects:0};
      pending.sites+=(world.sites?.length||0)+(world.roam?.sites?.length||0);
      for(const order of accepted) {
        if(order.kind==='Redirect') pending.redirects++;
        else pending.spawns++;
      }
    }
    function directorTiming(scanning,...costs) {
      if(!pending) return; // Hidden tab or a finished round.
      if(!pending.costs) pending.costs=costs;
      else for(let i=0;i<costs.length;i++) pending.costs[i]+=costs[i];
      pending.scanning ||= scanning;
    }
    function frame(f) {
      const old=prev;
      if(pending) { f.director=pending; pending=null; }
      prev=f;
      if(!old || f.start<=old.start) return;
      const dt=f.start-old.start;
      add(all,dt,old);
      add(angles[old.pitch<=-45?2:old.pitch<=-15?1:0],dt,old);
      if(old.lod?.length===4) {
        const n=old.lod[0]+old.lod[1]+old.lod[2]+old.lod[3];
        add(crowds[n===0?0:n<8?1:n<16?2:n<40?3:4],dt,old);
      }
      if(old.director?.sites) add(offers,dt,old);
      if(old.director?.scanning) {
        searches.count++;
        for(let i=0;i<directorStages.length;i++) searches.costs[i]+=old.director.costs[i];
      }
      // Keep the worst sample from each of twelve distinct seconds.
      if(dt>20 && (spikes.length<12 || dt>spikes[spikes.length-1].dt)) {
        const second=Math.floor(old.time/1000);
        const i=spikes.findIndex(s=>s.second===second);
        if(i<0 || dt>spikes[i].dt) {
          if(i>=0) spikes.splice(i,1);
          spikes.push({second,dt,f:old});
          spikes.sort((a,b)=>b.dt-a.dt);
          if(spikes.length>12) spikes.pop();
        }
      }
      windowMs+=dt;
      count++;
      peak=Math.max(peak,dt);
      if(windowMs>=500) {
        const fps=1000*count/windowMs;
        const text=fps.toFixed(fps<1?1:0)+' FPS  /  '+(windowMs/count).toFixed(1)+' ms  /  peak '+Math.round(peak)+' ms';
        windowMs=count=peak=0;
        return text;
      }
    }
    function summary(resolution) {
      if(!all.count) return '';
      const lines=['GRAPHICS · '+resolution+' · 60 FPS target (16.7 ms)',
        'Visible frame intervals and mean CPU stage times in ms. GPU execution is not timed.',
        describe('Overall',all)];
      angles.forEach((b,i)=>{if(b.count) lines.push(describe(['Level or up','Looking down 15–45°','Looking down 45°+'][i],b));});
      function workload(label,b) {
        if(b.count) lines.push(label+' · '+b.count+(b.count===1?' frame':' frames')+' · p95 '+percentile(b,.95)+' ms · >50 ms '+b.slow+
          ' · mean simulation/audio '+(b.costs[0]/b.count).toFixed(1)+' ms · characters '+(b.costs[4]/b.count).toFixed(1)+' ms');
      }
      crowds.forEach((b,i)=>workload('Infected submitted '+['0','1–7','8–15','16–39','40+'][i],b));
      workload('Director offered spawn sites',offers);
      if(searches.count) lines.push('Director CPU within simulation/audio · '+searches.count+
        (searches.count===1?' frame':' frames')+' with a spawn search · mean '+directorCosts(searches.costs,searches.count));
      if(spikes.length) lines.push('Slow frames by elapsed time · near aim is a model estimate, not a confirmed cause');
      for(const {second,dt,f} of spikes) {
        const i=f.costs.indexOf(Math.max(...f.costs));
        const cpu=f.costs.reduce((a,b)=>a+b,0);
        lines.push(Math.floor(second/60)+':'+String(second%60).padStart(2,'0')+' '+dt.toFixed(1)+' ms · CPU '+cpu.toFixed(1)+
          ' ms · largest '+stages[i]+' '+f.costs[i].toFixed(1)+' ms · '+f.zone+' '+[f.x,f.y,f.z].map(Math.round).join(',')+
          ' yaw '+Math.round(f.yaw)+'° pitch '+Math.round(f.pitch)+'° · '+f.draws+' terrain draws, '+f.vertices+' vertices, '+
          f.models+' models · near aim '+(f.model||'none')+' · '+f.infected+' infected · submitted by detail '+(f.lod||[]).join('/')+
          ' · simulation/audio '+f.costs[0].toFixed(1)+' ms · characters '+f.costs[4].toFixed(1)+' ms'+
          (f.director?' · sites '+f.director.sites+' · spawns '+f.director.spawns+' · redirects '+f.director.redirects:'')+
          (f.director?.costs?'\n  Director CPU within simulation/audio · '+directorCosts(f.director.costs):''));
      }
      return lines.join('\n');
    }
    return {reset,frame,director,directorTiming,summary};
  }
  return {create};
})();
if(typeof module==='object' && module.exports) module.exports=BlackwoodGraphics;
