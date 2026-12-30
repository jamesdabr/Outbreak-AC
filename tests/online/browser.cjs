// Run against the combined or split deployment with Playwright and Chromium.
'use strict';
const {chromium}=require('playwright');
const assert=require('node:assert/strict');
const full=process.env.OUTBREAK_FULL_ROUND==='1';
const latency=Number(process.env.OUTBREAK_RTT||0);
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
  const relay=latency && await require('./link.cjs').link(base,latency);
  const errors=[];
  async function client(name,url=base) {
    const page=await browser.newPage({viewport:{width:1152,height:720}});
    page.setDefaultTimeout(90000);
    if(relay)await page.addInitScript(endpoint=>{
      const Original=window.WebSocket;
      window.WebSocket=class DelayedSocket extends Original {
        constructor(url) {super(new URL(url).pathname==='/online/v1'?endpoint:url);}
      };
    },relay.url);
    page.on('pageerror',e=>{ console.error(name,e); errors.push(e.message); });
    const frames=new Map();
    page.on('websocket',ws=>ws.on('framereceived',({payload})=>{
      const m=JSON.parse(payload);
      if(m.type==='state') {
        frames.set(m.time,m);
        if(frames.size>300)frames.delete(frames.keys().next().value);
        if(full && name==='Partner' && (m.time%60000===0 || m.result))
          console.log(m.time,m.phase,'rtt',m.net?.rtt,'ms','skipped',m.net?.skipped,'rejected',m.me.rejected);
      }
      if(m.type==='state' && full && m.players.some(p=>p.connected===false))
        errors.push('A participant disconnected');
      if(m.type==='error' || m.type==='end') { console.error(m.reason);errors.push(m.reason); }
    }));
    await page.goto(url);
    assert.equal(await page.locator('#map,#online,#tour').count(),0);
    await page.evaluate(()=>{
      // Observe the actual atlas builds after the roster locks.
      window.outfitDraws={body:[],rifle:[]};
      for(const kind of ['body','rifle']){
        const draw=Skins[kind];
        Skins[kind]=look=>{outfitDraws[kind].push(Outfit.encode(look));return draw(look);};
      }
    });
    if(!url.includes('#')) {
      await page.click('#openLocker');
      await page.locator('#outfitGroups').getByText('Hood',{exact:true}).click();
      await page.selectOption('#look-hood','No hood');
      await page.locator('#outfitGroups').getByText('Rifle',{exact:true}).click();
      await page.selectOption('#look-finish','Signal');
      await page.click('#saveOutfit');
      await page.evaluate(()=>{outfitDraws.body.length=outfitDraws.rifle.length=0;});
      if(rogues) await page.click('#rogues');
      await page.click('#duo');
    }
    await page.fill('#duoName',name);
    return {page,frames,outfit:await page.evaluate(()=>Locker.code())};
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
    await b.page.click('#duoReady');
    await a.page.click('#duoStart');
    await Promise.all([a,b].map(c=>c.page.waitForSelector('#hud')));
    assert.notEqual(a.outfit,b.outfit);
    for(const [viewer,partner] of [[a,b],[b,a]]){
      const draws=await viewer.page.evaluate(()=>outfitDraws);
      for(const kind of ['body','rifle'])assert.deepEqual(draws[kind].slice(0,2),[viewer.outfit,partner.outfit]);
    }
    await Promise.all([a,b].map(c=>c.page.waitForFunction(()=>Module.coop.diagnostics().started)));
    await b.page.bringToFront();
    await b.page.click('#canvas');
    await b.page.waitForFunction(()=>document.pointerLockElement?.id==='canvas');
    await b.page.waitForFunction(()=>!Module.coop.diagnostics().stale);
    // Dispatch both inputs together. A slow CDP round trip between commands
    // can otherwise exceed a server hold timeout on a software renderer.
    await Promise.all([b.page.mouse.down(),b.page.keyboard.down('w')]);
    const start=b.frames.values().next().value;
    assert.equal(start.players.length,rogues?32:16);
    assert.equal(start.mode,rogues?'rogues':'squads');
    assert.equal(start.phase,'Gather');
    assert.equal(start.me.name,'Knife');
    assert.equal(start.left+start.time,720000);
    const moved=()=>Array.from(b.frames.values()).find(f=>{
      const p=f.players[1], before=start.players[1];
      return p.shot && Math.hypot(p.x-before.x,p.y-before.y)>1 && a.frames.has(f.time);
    });
    try { await until(moved,'shared movement and a knife attack'); }
    catch(error) {
      console.error('movement timeout',await b.page.evaluate(()=>JSON.stringify(Module.coop.diagnostics()).slice(-1000)),errors);
      throw error;
    }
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
    const diagnostics=await b.page.evaluate(()=>Module.coop.diagnostics());
    const samples=kind=>diagnostics.samples.filter(s=>s[0]===kind);
    const errorsAtTick=samples('correction').map(r=>r[2]);
    console.log(start.mode,'corrections',errorsAtTick.length,Math.max(0,...errorsAtTick),
      'input to frame',samples('inputFrame').map(row=>Math.round(row[2])), 'RTT',frame.net.rtt,'ms');
    assert.ok(diagnostics.ack>0);
    if(full) {
      await until(()=>errors.length || [a,b].every(c=>Array.from(c.frames.values()).some(f=>f.result)),'shared results',1000000);
      assert.deepEqual(errors,[]);
      await Promise.all([a,b].map(c=>c.page.waitForSelector('#results')));
      assert.deepEqual(errors,[]);
      console.log(start.mode,'PASS through results in two browser contexts');
      return;
    }
    await a.page.close();
    await until(()=>Array.from(b.frames.values()).some(f=>!f.players[0].connected &&
      f.players[1].connected && f.time>frame.time && !f.result),'survivor after creator leaves');
    await b.page.waitForFunction(()=>document.getElementById('duoTeam').textContent.includes('Disconnected'));
    assert.deepEqual(errors,[]);
    console.log(start.mode,'PASS independent browsers, full roster, shared attacks and movement, continued play after disconnect');
  } finally { await browser.close(); if(relay)relay.close(); }
}
(process.env.OUTBREAK_MODE ? run(process.env.OUTBREAK_MODE==='rogues') : run(false).then(()=>run(true))).catch(error=>{console.error(error);process.exitCode=1;});
