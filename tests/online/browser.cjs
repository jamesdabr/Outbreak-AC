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

async function run(rogues) {
  const browser=await chromium.launch({executablePath:process.env.CHROMIUM_PATH || undefined,
    args:['--use-gl=angle','--use-angle=swiftshader','--enable-unsafe-swiftshader',
          '--disable-background-timer-throttling','--disable-renderer-backgrounding']});
  const errors=[];
  async function client(name,url=base) {
    const page=await browser.newPage({viewport:{width:1152,height:720}});
    page.setDefaultTimeout(60000);
    page.on('pageerror',e=>{ console.error(name,e); errors.push(e.message); });
    const frames=new Map();
    page.on('websocket',ws=>ws.on('framereceived',({payload})=>{
      const m=JSON.parse(payload);
      if(m.type==='state') frames.set(m.time,m);
      if(m.type==='error') errors.push(m.reason);
    }));
    await page.goto(url);
    assert.equal(await page.locator('#map,#online,#tour').count(),0);
    if(!url.includes('#')) {
      if(rogues) await page.click('#rogues');
      await page.click('#duo');
    }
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
    const start=b.frames.values().next().value;
    assert.equal(start.players.length,rogues?32:16);
    assert.equal(start.mode,rogues?'rogues':'squads');
    assert.equal(start.phase,'Gather');
    assert.equal(start.me.name,'Knife');
    assert.equal(start.left+start.time,900000);
    const moved=()=>Array.from(b.frames.values()).find(f=>{
      const p=f.players[1], before=start.players[1];
      return p.shot && Math.hypot(p.x-before.x,p.y-before.y)>1 && a.frames.has(f.time);
    });
    await until(moved,'shared movement and a knife attack');
    await b.page.keyboard.up('w');
    await b.page.mouse.up();
    const frame=moved();
    const creator=a.frames.get(frame.time);
    assert.ok(frame.items.length>0);
    assert.deepEqual(creator.items,frame.items);
    if(!rogues) assert.deepEqual(creator.players[1],frame.players[1]);
    else assert.notEqual(creator.players[0].team,frame.players[1].team);
    assert.equal(await b.page.textContent('#weapon'),'Knife');
    assert.match(await b.page.textContent('#clock'),/Gather/);
    await b.page.keyboard.down('Tab');
    await b.page.waitForSelector('#counts');
    assert.match(await b.page.innerText('#counts'),rogues?/1 \| 32/:/4 \| 16/);
    await b.page.keyboard.up('Tab');
    assert.match(await b.page.textContent('#duoTeam'),/Creator/);
    await a.page.close();
    await until(()=>Array.from(b.frames.values()).some(f=>!f.players[0].connected &&
      f.players[1].connected && f.time>frame.time && !f.result),'survivor after creator leaves');
    await b.page.waitForFunction(()=>document.getElementById('duoTeam').textContent.includes('Disconnected'));
    assert.deepEqual(errors,[]);
    console.log(start.mode,'PASS independent browsers, full roster, shared attacks and movement, continued play after disconnect');
  } finally { await browser.close(); }
}
run(false).then(()=>run(true)).catch(error=>{console.error(error);process.exitCode=1;});
