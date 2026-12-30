// Blackwood's score follows the local survivor, never distant Director events.
const BlackwoodMusic = (() => {
  const titles = {
    menu:'Dead Air', gather:'The Empty Houses', pursuit:'Second Pulse',
    horde:'Chain Reaction', surge:'Dead Run', stalker:'In the Rafters', screamer:'Glass Throat',
    brute:'Foundry', run:'The Road In', exit:'Last Seats', apex:'The Ground Shifts',
    death:'Still Warm'
  };

  function select({state,world}) {
    const player = state.players.find(p=>p.id===0);
    if(!player || player.life==='extracted') return null;
    if(player.life==='eliminated' || state.phase==='Results') return 'death';
    const nearby = radius => a => player.position &&
      Math.hypot(a.x-player.position[0],a.y-player.position[1]) <= radius;
    const special = ['Apex','Brute','Screamer','Stalker'].find(kind=>
      world.actors.some(a=>a.kind===kind && nearby(55)(a)));
    if(special) return special.toLowerCase();
    if(state.phase==='Attempt to exit' && player.region==='Exit') return 'exit';
    const walkers = world.actors.filter(a=>(a.kind==='Walker' || a.kind==='Crawler') && !a.idle);
    if(walkers.filter(nearby(46)).length>=6) return 'horde';
    if(walkers.some(nearby(18))) return 'pursuit';
    return state.phase==='Gather'?'gather':state.phase==='Make the run'?'run':'exit';
  }

  function create(volume) {
    let ducked=false, ctx, master, source, requested, serial=0, until=0;
    const buffers=new Map();
    function level() {
      if(master) master.gain.setTargetAtTime((volume.value/100)**1.5*(ducked ? .25 : 1),ctx.currentTime,ducked ? .04 : .18);
    }
    function unlock() {
      try {
        if(!window.AudioContext) return;
        if(!ctx) {
          ctx=new AudioContext();
          master=ctx.createGain();
          master.gain.value=(volume.value/100)**1.5;
          master.connect(ctx.destination);
        }
        if(ctx.state==='suspended') ctx.resume().catch(()=>{});
        return ctx;
      } catch { /* Gameplay is independent of audio availability. */ }
    }
    async function play(id) {
      if(id===requested) return;
      requested=id;
      const token=++serial;
      if(!ctx) return;
      try {
        if(id && !buffers.has(id)) {
          const res=await fetch('score/'+id+'.ogg');
          if(!res.ok) throw Error('Missing music track '+id);
          const audio=await ctx.decodeAudioData(await res.arrayBuffer());
          if(token!==serial) return;
          // Keep at most two decoded cues outside of the game heap.
          if(buffers.size>=2) buffers.delete(buffers.keys().next().value);
          buffers.set(id,audio);
        }
        const now=ctx.currentTime;
        const fade = id==='apex' || id==='surge' ? .18 : id==='death' ? .45 : 1.25;
        if(source) {
          const gain=source.gain.gain;
          if(gain.cancelAndHoldAtTime) gain.cancelAndHoldAtTime(now);
          else {
            const current=gain.value;
            gain.cancelScheduledValues(now);
            gain.setValueAtTime(current,now);
          }
          gain.linearRampToValueAtTime(0,now+fade);
          source.node.stop(now+fade);
          source=null;
        }
        if(!id) return;
        const node=ctx.createBufferSource(), gain=ctx.createGain();
        node.buffer=buffers.get(id);
        node.loop=id!=='death' && id!=='surge';
        node.connect(gain).connect(master);
        const start=now+(id==='apex'?1.05:0);
        gain.gain.value=0;
        gain.gain.setValueAtTime(0,start);
        gain.gain.linearRampToValueAtTime(1,start+(node.loop && id!=='apex' ? fade : .04));
        node.start(start);
        source={node,gain};
        node.onended=()=>{ if(source?.node===node) source=null; };
      } catch(error) {
        if(token===serial) {
          console.warn('Music unavailable',error);
          play(null);
        }
      }
    }
    function update(report) {
      if(!ctx) return;
      const id=select(report), time=report.state.timeMs;
      // The one-shot announces a committed local wave. Let the score
      // follow the actual threat again as its tail dies away.
      if(id && id!=='death' && id!=='apex') {
        if(report.alerts?.includes(0)) {
          until=time+8000;
          play('surge');
          return;
        }
        if(requested==='surge' && time<until) return;
      }
      // Debounce proximity changes. Escalation and round outcomes take priority.
      const priority={gather:0,run:0,exit:1,pursuit:2,horde:3,brute:4,screamer:4,stalker:4,apex:5};
      if(id && time<until && priority[id]<priority[requested]) return;
      if(id!==requested) {
        until=time+(priority[id]>=2?7000:0);
        play(id);
      }
    }
    return {unlock,play,update,level,duck(on) { ducked=on; level(); }};
  }
  return {titles,select,create};
})();
if(typeof module==='object' && module.exports) module.exports=BlackwoodMusic;
