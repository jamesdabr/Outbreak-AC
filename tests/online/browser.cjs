// Run against the combined or split deployment with Playwright and Chromium.
'use strict';
const {chromium}=require('playwright');
const assert=require('node:assert/strict');
const base=process.argv[2] || 'http://127.0.0.1:10000/';

async function until(check,description,timeout=10000) {
  const end=Date.now()+timeout;
  while(!check()) {
    if(Date.now()>end) throw Error('Timed out waiting for '+description);
    await new Promise(resolve=>setTimeout(resolve,25));
  }
}

async function run() {
  const browser=await chromium.launch({executablePath:process.env.CHROMIUM_PATH || undefined,
    args:['--use-gl=angle','--use-angle=swiftshader','--enable-unsafe-swiftshader',
          '--disable-background-timer-throttling','--disable-renderer-backgrounding']});
  const errors=[];
  async function client(name,url=base) {
    const page=await browser.newPage({viewport:{width:1152,height:720}});
    page.setDefaultTimeout(60000);
    page.on('pageerror',e=>errors.push(e.message));
    const frames=new Map();
    page.on('websocket',ws=>ws.on('framereceived',({payload})=>{
      const m=JSON.parse(payload);
      if(m.type==='state') frames.set(m.time,m);
      if(m.type==='error') errors.push(m.reason);
    }));
    await page.goto(url);
    assert.equal(await page.locator('#map,#online,#tour').count(),0);
    if(!url.includes('#')) await page.click('#duo');
    await page.fill('#duoName',name);
    return {page,frames};
  }
  try {
    const a=await client('Creator');
    await a.page.click('#duoCreate');
    await a.page.waitForSelector('#duoUrl');
    const url=await a.page.inputValue('#duoUrl');
    assert.equal(new URL(url).origin,new URL(base).origin);
    assert.match(url,/#duo\/[\w-]{24}$/);
    const b=await client('Partner',url);
    await b.page.click('#duoJoin');
    await Promise.all([a,b].map(c=>c.page.waitForSelector('#hud')));
    await b.page.bringToFront();
    await b.page.click('#canvas');
    await b.page.waitForFunction(()=>document.pointerLockElement?.id==='canvas');
    await b.page.mouse.down();
    await b.page.keyboard.down('w');
    const hasKill=()=>Array.from(a.frames.values()).find(f=>
      f.players[1].kills && f.players[1].y<565 && b.frames.has(f.time));
    await until(hasKill,'shared movement and a kill');
    await b.page.keyboard.up('w');
    await b.page.mouse.up();
    const frame=hasKill();
    assert.deepEqual(b.frames.get(frame.time),frame);
    assert.ok(frame.players[1].ammo<30);
    await b.page.waitForFunction(()=>window.OUTBREAK_DIAGNOSTICS?.player_position[1]<565);
    assert.match(await b.page.innerText('#duoTeam'),/Creator/);
    await a.page.close();
    await until(()=>Array.from(b.frames.values()).some(f=>!f.players[0].connected &&
      f.players[1].connected && f.time>frame.time && !f.result),'survivor after creator leaves');
    await b.page.waitForFunction(()=>document.getElementById('duoTeam').textContent.includes('Disconnected'));
    assert.deepEqual(errors,[]);
    console.log('PASS independent browsers, shared hits and movement, continued play after disconnect');
  } finally { await browser.close(); }
}
run().catch(error=>{console.error(error);process.exitCode=1;});
