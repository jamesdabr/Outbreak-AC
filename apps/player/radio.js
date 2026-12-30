// Local Command transmissions. Each recording has a duration and timed captions in ms.
const BlackwoodRadio = (() => {
  const {roundClock} = typeof module !== 'undefined' && module.exports
    ? require('./director.js') : globalThis.BlackwoodDirector;
  const calls = {
    "ops": [8166, [180, "All units. Recon station and emergency siren marked on your map."], [4486, "Work the radio for an early update on evacuation routes."]],
    "cache": [4568, [180, "Emergency supplies located. Check your map. First come, first served."]],
    "salvage": [4008, [180, "The abandoned exit still has supplies. Recover what you can."]],
    "intel": [3476, [180, "Recon received. Two sites remain. Check your map."]],
    "betrayal": [5312, [180, "Watch your fire, soldier. Another friendly casualty and you are out of the squad."]],
  "rogue": [6357, [180, "All units, be advised. A survivor has gone rogue. Gray identification. Consider them hostile."]],
    "threatRed": [5297, [180, "All units, Command here. Red squad has engaged survivors. Approach with caution."]],
  "threatBlue": [5322, [180, "All units, Command here. Blue squad has engaged survivors. Approach with caution."]],
  "threatGreen": [5418, [180, "All units, Command here. Green squad has engaged survivors. Approach with caution."]],
  "threatGold": [5347, [180, "All units, Command here. Gold squad has engaged survivors. Approach with caution."]],
    "gather": [9519, [180, "All surviving units, this is Command. Extraction is inbound."], [4106, "Location remains unconfirmed. Scavenge what you can and stay alive. Command out."]],
    "three": [4850, [180, "All units, be advised. We've identified three possible extraction sites."]],
    "two": [5963, [180, "Update from Command. We've lost one of the extraction sites."], [3803, "Two remain. Start moving, people."]],
    "confirmed": [11209, [180, "All units, evacuation is confirmed. Converge on the marked exit."], [4503, "Redeployment is no longer available. If you go down, your squad is your only way back. Good luck out there."]],
    "defend": [2947, [180, "Hold that position. We need sixty seconds."]],
    "board": [2183, [180, "We're on the ground! Move, move, move!"]],
    "minute": [3987, [180, "One minute until departure. We're leaving with or without you."]],
    "ten": [1893, [180, "Ten seconds! We're pulling out!"]]
  };

  function create(volume, caption, music) {
    const buffers = new Map(), sent = new Set(), queue = [];
    let ctx, output, active, alarm, ended = false;
    function level() {
      if(output) output.gain.setTargetAtTime(volume.value/100,ctx.currentTime,.03);
      music.duck(!!active?.source && +volume.value>0);
    }
    function init(context) {
      if(!context || output) return;
      ctx=context;
      output=ctx.createGain();
      output.connect(ctx.destination);
      level();
      for(const id of Object.keys(calls)) {
        fetch('radio/'+id+'.ogg').then(res=>{
          if(!res.ok) throw Error(id);
          return res.arrayBuffer();
        }).then(bytes=>ctx.decodeAudioData(bytes)).then(buffer=>buffers.set(id,buffer))
          .catch(()=>{}); // A missing recording still has timed subtitles.
      }
    }
    function clear() {
      if(!active) return;
      active.timers.forEach(clearTimeout);
      if(active.source) {
        active.source.onended=null;
        active.source.stop();
        active.source.disconnect();
      }
      active=null;
      caption.hidden=true;
      music.duck(false);
    }
    function play() {
      if(active || !queue.length) return;
      const id=queue.shift(), [duration,...lines]=calls[id];
      const current=active={id,timers:[]};
      function done() {
        if(active!==current) return;
        clear();
        play();
      }
      if(buffers.has(id) && ctx.state==='running' && +volume.value>0) {
        const node=ctx.createBufferSource();
        node.buffer=buffers.get(id);
        node.connect(output);
        node.onended=done;
        node.start();
        current.source=node;
        music.duck(true);
      }
      for(const [at,text] of lines) current.timers.push(setTimeout(()=>{
        caption.textContent=text;
        caption.hidden=false;
      },at));
      current.timers.push(setTimeout(done,duration+(current.source?250:0)));
    }
    function rogue() {
      if(ended || active?.id==='rogue' || queue.includes('rogue')) return;
      queue.push('rogue');
      play();
    }
    function send(id) {
      if(ended || sent.has(id)) return;
      sent.add(id);
      if(id==='ten' || id==='board') {
        queue.length=0;
        if(active?.id!=='ten' && active?.id!=='board') clear();
      }
      queue.push(id);
      play();
    }
    let lastWarning=-Infinity;
    function warn(team,time) {
      const id='threat'+team;
      if(ended || !calls[id] || sent.has(id) || time-lastWarning<30000 || time>=roundClock.end-60000) return;
      lastWarning=time;
      send(id);
    }
    // One continuous two-tone alarm per activation. The match clock owns
    // its lifetime, including early round end and the extraction boundary.
    function siren(distance) {
      if(!ctx || !output || ended) return;
      if(distance==null) {
        if(!alarm) return;
        alarm.gain.gain.setTargetAtTime(0,ctx.currentTime,.04);
        alarm.tone.stop(ctx.currentTime+.25);
        alarm.sweep.stop(ctx.currentTime+.25);
        alarm=null;
        return;
      }
      if(!alarm) {
        const gain=ctx.createGain(), tone=ctx.createOscillator(), sweep=ctx.createOscillator(), depth=ctx.createGain();
        tone.type='triangle';
        tone.frequency.value=695;
        sweep.frequency.value=.62;
        depth.gain.value=155;
        sweep.connect(depth).connect(tone.frequency);
        gain.gain.value=0;
        tone.connect(gain).connect(output);
        sweep.start();
        tone.start();
        alarm={gain,tone,sweep};
      }
      alarm.gain.gain.setTargetAtTime(.025+.16*Math.max(0,1-distance/210),ctx.currentTime,.2);
    }
    function stop() {
      siren(null);
      ended=true;
      queue.length=0;
      clear();
    }
    function clock(time) {
      if(ended || time>=roundClock.end) return;
      if(time>=roundClock.end-10000) send('ten');
      else if(time>=roundClock.end-60000) send('minute');
      else if(time<roundClock.run) send('gather');
    }
    function report(state,mask) {
      if(state.phase==='Results' || state.players.some(p=>p.id===0 && p.life==='extracted')) return stop();
      // Announce only sites the map has actually revealed to the player.
      if(mask===7) {
        send('three');
        if(state.timeMs>=roundClock.run+10000 && state.timeMs<roundClock.run+30000) send('ops');
      }
      else if(mask && (mask & (mask-1))) send('two');
      else if(mask) send('confirmed');
      const offer=state.extraction;
      if(offer?.boarding && !offer.paused) {
        if(offer.remainingMs===0) send('board');
        else if(!sent.has('minute') && state.timeMs<roundClock.end-60000) send('defend');
      } else if(queue.includes('defend')) {
        queue.splice(queue.indexOf('defend'),1);
        sent.delete('defend');
      }
    }
    return {init,level,stop,clock,report,warn,rogue,siren,opportunity:send,betrayal:()=>send('betrayal')};
  }
  return {create,calls};
})();
if(typeof module==='object' && module.exports) module.exports=BlackwoodRadio;
