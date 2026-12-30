// Short one-shots share the music context but have their own volume and limiter.
const Gunfire = (() => {
  const range = 120;
  const samples = new Map();
  let context, output, remoteVoices = 0;
  const volume = document.getElementById('gunVolume');
  try { volume.value = localStorage.getItem('blackwood.gunfire') ?? volume.value; } catch {}
  const level = () => (volume.value/100)**1.5;
  document.getElementById('gunLevel').value = volume.value+'%';
  volume.oninput = () => {
    document.getElementById('gunLevel').value = volume.value+'%';
    if(output) output.gain.setTargetAtTime(level(),context.currentTime,.015);
    try { localStorage.setItem('blackwood.gunfire',volume.value); } catch {}
  };

  async function load(name) {
    try {
      const response = await fetch('weapon/'+name+'.ogg');
      if(!response.ok) throw Error('Missing weapon sample '+name);
      samples.set(name,await context.decodeAudioData(await response.arrayBuffer()));
    } catch(error) { console.warn('Gunfire unavailable',error); }
  }

  function init(ctx) {
    if(context || !ctx) return;
    context = ctx;
    const limiter = ctx.createDynamicsCompressor();
    limiter.threshold.value = -10;
    limiter.ratio.value = 12;
    limiter.knee.value = 6;
    limiter.attack.value = .003;
    limiter.release.value = .15;
    output = ctx.createGain();
    output.gain.value = level();
    output.connect(limiter).connect(ctx.destination);
    for(const name of ['usp','auto','carbine','shotgun','sub','sniper','grenade_pull','grenade_throw','grenade_exp']) load(name);
  }

  function play(name,local,dx,dy,yaw) {
    const buffer = samples.get(name);
    if(!buffer || !level() || context.state!=='running') return;
    const distance = Math.hypot(dx,dy);
    if(!local && (distance>=range || remoteVoices>=16)) return;
    const source = context.createBufferSource(), gain = context.createGain();
    source.buffer = buffer;
    // Reserve headroom for overlapping automatic fire and the score.
    gain.gain.value = (name==='usp' ? .27 : .34) *
      (local ? 1 : .62*(1-distance/range)**2);
    source.connect(gain);
    if(local) gain.connect(output);
    else {
      const pan = context.createStereoPanner();
      const angle = yaw*Math.PI/180;
      pan.pan.value = .9*(dx*Math.cos(angle)+dy*Math.sin(angle))/Math.max(1,distance);
      gain.connect(pan).connect(output);
      remoteVoices++;
      source.onended = () => remoteVoices--;
    }
    source.start();
  }
  return {init,play,range};
})();
