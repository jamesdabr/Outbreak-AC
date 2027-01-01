// Profile an unmodified player export. Leave the renderer and Director running
// on the normal browser clock, including frames with no accepted spawn.
'use strict';
const assert = require('node:assert/strict');
const {chromium} = require('playwright');

function summarize(values) {
  const sorted = values.slice().sort((a,b)=>a-b);
  const quantile = p => +sorted[Math.floor((sorted.length-1)*p)].toFixed(2);
  return {samples:sorted.length,median:quantile(.5),p95:quantile(.95),max:quantile(1)};
}

async function profile(url,seconds='90') {
  assert(url && Number.isFinite(+seconds) && +seconds>=10, 'Provide the player URL and at least 10 seconds');
  const seed = process.env.DIRECTOR_SEED === undefined ? null : Number(process.env.DIRECTOR_SEED);
  assert(seed===null || (seed>>>0)===seed,'DIRECTOR_SEED must be an unsigned 32-bit integer');
  const browser = await chromium.launch({
    executablePath:process.env.CHROMIUM_PATH || undefined,
    args:process.env.SOFTWARE_GL==='1' ? ['--use-gl=angle','--use-angle=swiftshader','--enable-unsafe-swiftshader'] : []
  });
  try {
    const page = await browser.newPage({viewport:{width:1280,height:800}});
    const errors=[];
    page.on('pageerror',e=>errors.push(e.message));
    page.on('console',m=>{ if(/GL_INVALID|INVALID_OPERATION|INVALID_VALUE|out of bounds/i.test(m.text())) errors.push(m.text()); });
    await page.goto(url);
    await page.click('#squads');
    await page.evaluate(({seed,low})=>{
      if(low) document.querySelector('#high').checked=false;
      if(seed!==null) {
        const observe=BlackwoodDirector.observe;
        BlackwoodDirector.observe=(publish,_,rogues)=>observe(publish,()=>seed,rogues);
      }
      const graphics=Module.onGraphics, timing=Module.onDirectorTiming;
      let previous, scans=0, cost=0;
      const frames=window.squadsProfile=[];
      Module.onDirectorTiming=function(search,population,sites,...rest) {
        if(search) { ++scans; cost+=sites; }
        return timing.call(this,search,population,sites,...rest);
      };
      Module.onGraphics=function(...args) {
        const hook=performance.now();
        graphics.apply(this,args);
        const [start,sim]=args, report=window.OUTBREAK_DIRECTOR;
        // The next frame starts after the previous simulation, draw calls
        // and browser scheduling. Attribute that whole interval to its work.
        if(previous) frames.push({...previous,interval:start-previous.start,gap:start-previous.end});
        previous=report && {
          time:report.state.timeMs,start,end:args[7],simulation:sim-start,
          render:args[7]-sim, visibility:args[2]-sim, terrain:args[3]-args[2],
          props:args[4]-args[3],characters:args[5]-args[4],items:args[6]-args[5],hud:args[7]-args[6],
          scans,search:cost,vertices:args[14],models:args[15],walkers:report.world.walkers
        };
        // The graphics hook precedes swap and the return to the browser.
        // Sample the tail separately so a long callback isn't labelled idle.
        const frame=previous;
        if(frame) queueMicrotask(()=>{frame.tail=performance.now()-hook;});
        scans=cost=0;
      };
    },{seed,low:process.env.LOW_RES==='1'});
    await page.click('#start');
    await page.waitForFunction(ms=>window.squadsProfile.at(-1)?.time>=ms ||
      window.OUTBREAK_DIRECTOR?.state.phase==='Results' || !document.querySelector('#crashReport').hidden,
      +seconds*1000,{timeout:90000+seconds*4000});
    const {town,frames,crash,resolution}=await page.evaluate(()=>({
      town:[document.querySelector('#townSeed').value,document.querySelector('#density').value],
      resolution:[Module.canvas.width,Module.canvas.height],
      frames:window.squadsProfile,crash:!document.querySelector('#crashReport').hidden
    }));
    assert.deepEqual(errors,[]);
    assert(!crash,'Engine stopped while profiling Squads');
    const playing=frames.filter(f=>f.time>=6000), waves=playing.filter(f=>f.scans);
    assert(waves.some(f=>f.search>0) && playing.some(f=>f.walkers>0),'No timed live wave observed');
    if(process.env.FRAME_TRACE) require('node:fs').writeFileSync(process.env.FRAME_TRACE,JSON.stringify(playing));
    console.log(JSON.stringify({
      town,resolution,directorSeed:seed,browser:browser.version(),softwareRequested:process.env.SOFTWARE_GL==='1',
      throughMs:playing.at(-1).time,intervalMs:summarize(playing.map(f=>f.interval)),
      measuredFrameWorkMs:summarize(playing.map(f=>f.end-f.start)),
      betweenFramesMs:summarize(playing.map(f=>f.gap)),
      callbackTailMs:summarize(playing.map(f=>f.tail)),
      renderSubmissionMs:summarize(playing.map(f=>f.render)),
      simulationAndAudioMs:summarize(playing.map(f=>f.simulation)),
      waveSimulationAndAudioMs:summarize(waves.map(f=>f.simulation)),
      searchMs:summarize(waves.map(f=>f.search)),terrainVertices:summarize(playing.map(f=>f.vertices)),
      peakWalkers:Math.max(...playing.map(f=>f.walkers))
    },null,2));
  } finally { await browser.close(); }
}
profile(...process.argv.slice(2)).catch(e=>{console.error(e);process.exitCode=1;});
