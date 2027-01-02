// Run with node tests/solo/touch-smoke.cjs <launcher or exported player URL> [webkit].
// Chromium's touch protocol also supports multiple simultaneous fingers.
'use strict';
const assert=require('node:assert/strict');
const {chromium,webkit}=require('playwright');
const [url,platform]=process.argv.slice(2);

async function run() {
  const safari=platform==='webkit';
  const browser=safari ? await webkit.launch({executablePath:process.env.WEBKIT_PATH||undefined}) :
    await chromium.launch({executablePath:process.env.CHROMIUM_PATH||undefined,
      args:['--use-gl=angle','--use-angle=swiftshader','--enable-unsafe-swiftshader']});
  try {
    const page=await browser.newPage({viewport:{width:844,height:390},isMobile:true,hasTouch:true});
    const errors=[];
    page.on('pageerror',error=>errors.push(error.message));
    page.setDefaultTimeout(60000);
    await page.addInitScript(()=>Object.defineProperty(Element.prototype,'requestPointerLock',
      {configurable:true,value:undefined}));
    await page.goto(url);
    assert(await page.isChecked('#touchEnabled'));
    assert(await page.isDisabled('#touchEnabled'),'no mouse-only mode without pointer lock');
    await page.evaluate(()=>{
      const hint=document.getElementById('hint');
      window.launchSteps=[];
      new MutationObserver(()=>launchSteps.push(hint.textContent)).observe(hint,{childList:true});
    });
    await page.tap('#start');
    await page.waitForSelector('#touchFire');
    const steps=await page.evaluate(()=>launchSteps);
    assert(steps.some(text=>/\d+ MB loaded/.test(text)),'game data progress');
    assert(steps.includes('Starting game…'),'download finished');
    assert(!await page.isVisible('#mouse'));
    await page.evaluate(()=>{
      // Observe the actual client without replacing its decisions or physics.
      const key=Module._touch_key,graphics=Module.onGraphics;
      window.inputs=[];
      window.samples=[];
      Module._touch_key=(...args)=>{inputs.push(args);key(...args);};
      Module.onGraphics=function(...args){
        samples.push([...OUTBREAK_DIAGNOSTICS.player_position,args[11],args[12]]);
        return graphics.apply(this,args);
      };
    });
    await page.waitForFunction(()=>samples.length>=3);
    const start=await page.evaluate(()=>samples.at(-1));
    await page.tap('#touchJump');
    await page.waitForFunction(z=>samples.some(p=>p[2]>z+1.5),start[2]);
    await page.waitForFunction(z=>samples.at(-1)[2]<=z+.1,start[2]);
    await page.tap('#touchCrouch');
    await page.waitForFunction(z=>samples.at(-1)[2]<z-.5,start[2]);
    await page.tap('#touchCrouch');
    await page.waitForFunction(z=>samples.at(-1)[2]>=z-.1,start[2]);
    await page.tap('#touchUse');
    await page.tap('#slots .active');
    await page.tap('#touchFire');
    const events=await page.evaluate(()=>inputs);
    for(const code of [32,99,101,51,-1]) {
      const transitions=events.filter(e=>e[0]===code).map(e=>e[1]);
      assert.deepEqual(transitions,code===99?[1,0,1,0]:[1,0],'key '+code);
    }
    if(!safari) {
      const client=await page.context().newCDPSession(page);
      const point=async(selector,id)=>{
        const b=await page.locator(selector).boundingBox();
        return {x:b.x+b.width/2,y:b.y+b.height/2,id};
      };
      const send=(type,...touchPoints)=>client.send('Input.dispatchTouchEvent',{type,touchPoints});
      const stick=await point('#movePad',1),fire=await point('#touchFire',2);
      const forward={...stick,y:stick.y-38};
      await send('touchStart',stick);
      await send('touchMove',forward);
      await send('touchStart',forward,fire);
      await send('touchMove',forward,{...fire,x:fire.x-80,y:fire.y-24});
      await page.waitForFunction(([x,y,,yaw,pitch])=>{
        const p=samples.at(-1);
        return Math.hypot(p[0]-x,p[1]-y)>2 && Math.abs(p[3]-yaw)>10 && Math.abs(p[4]-pitch)>3;
      },start);
      assert(await page.isVisible('#touchFire.pressed'));
      await send('touchCancel');
      await page.waitForFunction(()=>!document.querySelector('.pressed'));
      assert.deepEqual(await page.evaluate(()=>inputs.filter(e=>e[0]===119)),[[119,1],[119,0]]);
      await send('touchStart',forward);
      await page.evaluate(()=>window.dispatchEvent(new Event('blur')));
      await send('touchEnd');
      assert.equal(await page.locator('.pressed').count(),0);
      const stopped=await page.evaluate(()=>samples.length);
      await page.waitForFunction(n=>samples.length>n+12,stopped);
      const [first,last]=await page.evaluate(()=>[samples.at(-4),samples.at(-1)]);
      assert(Math.hypot(first[0]-last[0],first[1]-last[1])<.5,'movement stuck after focus loss');
    }
    await page.tap('#radar');
    assert(await page.isVisible('#world'));
    await page.tap('#touchClose');
    await page.tap('#touchMenuKey');
    await page.tap('#touchScore');
    assert(await page.isVisible('#roster'));
    await page.tap('#touchClose');
    await page.setViewportSize({width:390,height:780});
    await page.waitForFunction(()=>innerWidth<innerHeight);
    for(const selector of ['#movePad','#touchJump','#touchFire','#touchUse','#touchMenuKey','#slots .active']) {
      const b=await page.locator(selector).boundingBox();
      assert(b && b.width>=44 && b.height>=44 && b.x>=0 && b.y>=0 &&
        b.x+b.width<=390 && b.y+b.height<=780,'portrait bounds '+selector);
    }
    await page.setViewportSize({width:568,height:320});
    await page.waitForFunction(()=>innerWidth===568);
    // Fit the complete loadout on a small landscape phone, even when the
    // current match hasn't spawned a sniper or grenades near the player.
    const layout=await page.evaluate(()=>{
      Module.onSolo('11:00 | Gather','[Hold E] Swap Sniper for Rifle',15,4,16,144,144,0,60000,
        100,75,'AD-81 Sniper',8,24,1,15,2,1,5,3,-2);
      const slots=Array.from(document.querySelectorAll('#slots span'),e=>e.getBoundingClientRect());
      const reload=document.getElementById('touchReload').getBoundingClientRect();
      return {fits:slots.every(b=>b.width>=44 && b.height>=44 && b.right<=reload.left),
        scope:document.getElementById('touchScope').getBoundingClientRect().width,
        prompt:document.getElementById('action').textContent};
    });
    assert(layout.fits && layout.scope>=44,'full loadout clear of Reload and Scope available');
    assert.match(layout.prompt,/Hold Use/);
    assert.deepEqual(await page.evaluate(()=>OUTBREAK_DIAGNOSTICS.runtime_errors),[]);
    assert.deepEqual(errors,[]);
    console.log('PASS',safari?'WebKit touch':'Chromium multitouch');
  } finally {await browser.close();}
}
run().catch(error=>{console.error(error);process.exitCode=1;});
