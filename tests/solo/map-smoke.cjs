// Run with node tests/solo/map-smoke.cjs <local player URL>.
// Feed known poses and shot events to the real HUD without starting a match.
const assert = require('node:assert/strict');
const {chromium} = require('playwright');

async function run(url) {
  assert(url, 'Expected a launcher or exported player URL');
  const browser = await chromium.launch({executablePath:process.env.CHROMIUM_PATH || undefined});
  try {
    const page = await browser.newPage({viewport:{width:1280,height:720}});
    const errors = [];
    page.on('pageerror',e=>errors.push(e.message));
    await page.goto(url);
    await page.waitForSelector('canvas#terrain',{state:'attached'});
    await page.evaluate(async ()=>{
      const check=(ok,message)=>{ if(!ok) throw Error(message); };
      const ids=Array.from(document.querySelectorAll('[id]'),e=>e.id);
      check(ids.length===new Set(ids).size,'Duplicate HUD or menu ID');
      // Also check the artwork under the pins. Hiding the DOM markers alone
      // used to leave three bright green circles visible during Gather.
      const sample=(canvas,x,y)=>canvas.getContext('2d').getImageData(x,y,1,1).data.join(',');
      const map=document.createElement('canvas');
      map.width=map.height=1024;
      const image=new Image();
      image.src=getComputedStyle(byId('world')).backgroundImage.slice(5,-2);
      await image.decode();
      map.getContext('2d').drawImage(image,0,0,1024,1024);
      const sites=[[512,456],[320,504],[704,504]];
      for(const [x,y] of sites) {
        for(const layer of [map,byId('terrain')])
          check(sample(layer,x,y)!=='200,251,118,255','Static exit leaked at '+x);
      }
      check(sample(map,120,104)!==sample(byId('terrain'),120,104),'District label covers the radar');
      byId('menu').hidden=true;
      byId('game').hidden=false;
      Module.checkpoint=true;
      Module.director={};
      const pose=(x,y,yaw,time=10000)=>Module.onSolo('Gather','',15,4,16,x,y,yaw,time,100,0,'Knife',-1,0,true);
      for(const [yaw,name] of [[0,'N'],[90,'E'],[180,'S'],[270,'W'],[-45,'NW']]) {
        pose(256,768,yaw);
        check(byId('bearing').textContent===name,'Incorrect compass at '+yaw);
        for(const [id,full] of [['radarPlayer',false],['marker',true]]) {
          byId('world').hidden=!full;
          const m=new DOMMatrix(getComputedStyle(byId(id)).transform);
          check(Math.abs(m.a-Math.cos(yaw*Math.PI/180))<.001 &&
            Math.abs(m.b-Math.sin(yaw*Math.PI/180))<.001,id+' rotation at '+yaw);
        }
      }
      check(!byId('heading').style.transform,'Rotated menu title');
      check(byId('marker').style.left==='25%' && byId('marker').style.top==='75%','Full map pose');
      for(const [mask,count] of [[0,0],[7,3],[6,2],[4,1]]) {
        Field.options(mask,sites);
        pose(256,504,90);
        check(document.querySelectorAll('#world .candidate:not([hidden])').length===count,'Exit reveal');
        check(byId('exitBearing').hidden===(mask!==4),'Premature or missing exit guide');
      }
      const edge=byId('exitBearing');
      check(edge.textContent==='C' && parseFloat(edge.style.left)>80 && edge.style.top==='50%','Exit to east');
      pose(640,504,90);
      check(edge.hidden && document.querySelector('#radar .confirmed:not([hidden])'),'On-map exit');

      // A private shortlist cannot light the final zone. The same field
      // callbacks serve both network snapshots and the embedded Director.
      Module.onExitOptions(7,sites,6);
      Field.extraction(60000,false,false,8,8,false);
      check(byId('extraction').hidden && !byId('boarding').hidden,'Early defense cue');
      Module.onExitOptions(1,sites);
      Field.extraction(46000,false,false,8,8,false);
      const panel=byId('extraction');
      check(!panel.hidden && byId('boarding').hidden,'Missing confirmed exit');
      check(byId('exitName').textContent==='Highway Gate' && byId('exitSeconds').textContent==='46s','Defense status');
      check(byId('exitSeats').textContent==='8 / 8 seats left','Capacity');
      pose(512,489,0);
      check(byId('exitAction').textContent==='Reach the site' && byId('exitDistance').textContent===' · 1 u','Outside defense');
      pose(512,488,0);
      check(byId('exitAction').textContent==='Hold the area' && byId('exitDistance').textContent===' · At edge','On defense boundary');
      pose(512,480,0);
      check(byId('exitDistance').textContent===' · On site','Inside defense');
      pose(512,488,0);
      capture();
      Module.onExitMarker(0,1,32);
      for(const id of ['quit','exitMarker']) {
        check(byId(id).getBoundingClientRect().top>=panel.getBoundingClientRect().bottom,id+' overlaps the timer');
      }
      Field.extraction(46000,true,false,8,8,false);
      check(panel.dataset.phase==='paused' && byId('exitSeconds').textContent.includes('Paused'),'Empty zone');
      Field.extraction(0,false,true,6,8,false);
      check(Module.boardingOpen && byId('exitAction').textContent==='Board now','Open boarding');
      check(byId('exitSeconds').textContent==='Green flares' && byId('exitDistance').textContent===' · 32 u','Boarding distance to center');
      check(document.querySelectorAll('.confirmed.open').length===2,'Boarding markers on both maps');
      Module.onExitOptions(0,sites);
      check(!Module.boardingOpen && panel.hidden && byId('boarding').hidden,'Stale exit');

      const run={time:240000,recon:[440,234],reconSite:0,secured:false,publicAt:360000,
        siren:[452,792],sirenSite:1,sounding:0,ready:0,cache:[512,818],cacheSite:1,
        opens:270000,expiry:0,stock:0};
      const task=name=>byId('dispatch').querySelector('.'+name);
      Module.onRun(run,[{recon:384,siren:954,cache:1038}]);
      check(task('cache').textContent.includes('~1038u · Shared supplies open in 30s'),'Cache preview');
      check(task('recon').textContent.includes('~384u'),'Walking distance');
      Module.onRun({...run,time:280000,secured:true,opens:0,stock:4,expiry:360000,
        walk:{recon:0,siren:642,cache:654}});
      check(task('recon').textContent.includes('Two exits remain'),'Immediate intel');
      check(task('cache').textContent.includes('~654u · 4 items left · 80s'),'Online distance and stock');
      Module.onRun({...run,time:375000,opens:0,cache:sites[2],cacheSite:6,expiry:465000,stock:6});
      check(task('recon').hidden && task('cache').textContent.includes('Salvage'),'Salvage window');
      Module.onRun(null);
      check(byId('dispatch').hidden && !document.querySelector('.job'),'Task cleanup');

      const pings=n=>{
        for(const id of ['radar','world']) {
          const dots=byId(id).querySelectorAll('.shot');
          check(dots.length===n && [...dots].every(d=>!d.hidden),id+' expected '+n+' pings');
        }
      };
      byId('world').hidden=true;
      pose(400,400,0);
      Module.onGunfire(10000,520,400,1,400,400); // exactly at the audio cutoff
      Module.onGunfire(10000,490,490,2,400,400); // inside the square, outside the circle
      Module.onGunfire(10000,450,400,3,250,400); // distant when fired
      pose(450,400,0,10100);
      byId('world').hidden=false;
      pings(0);
      Module.onGunfire(10100,569,400,1,450,400);
      Module.onGunfire(10120,620,400,1,450,400); // no replacement by a distant shot
      pose(450,400,0,10150);
      pings(1);
      const heardX=parseFloat(byId('world').querySelector('.shot').style.left)*10.24;
      check(Math.abs(heardX-569)<.01,'Last heard location: '+heardX);
      pose(449,400,0,10200);
      pings(0);
      pose(450,400,0,10300);
      pings(0);
      Module.onGunfire(10300,480,440,2);
      pose(450,400,0,14299);
      pings(1);
      pose(450,400,0,14300);
      pings(0);
    });
    assert.deepEqual(errors,[]);
    console.log('PASS Blackwood map headings, task routes, exit guidance and local gunfire on both maps');
  } finally {
    await browser.close();
  }
}
run(process.argv[2]).catch(e=>{ console.error(e); process.exitCode=1; });
