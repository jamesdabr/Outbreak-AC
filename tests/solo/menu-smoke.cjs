// Optional browser integration check. Pass the local launcher and static preview URLs.
const assert = require('node:assert/strict');
const {chromium} = require('playwright');
const [local, preview] = process.argv.slice(2);

async function run() {
  assert(local && preview, 'Expected a launcher URL and an exported player URL');
  const browser = await chromium.launch({
    executablePath: process.env.CHROMIUM_PATH || undefined,
    args: ['--use-gl=angle', '--use-angle=swiftshader', '--enable-unsafe-swiftshader']
  });
  const errors = [];
  async function open(url) {
    const page = await browser.newPage({viewport:{width:1280, height:800}});
    page.on('pageerror', error => errors.push(error.message));
    page.on('response', response => {
      if (response.request().method() === 'GET' && response.status() >= 400)
        errors.push(response.status() + ' ' + response.url());
    });
    page.on('console', message => {
      if (/failed to load (model|texture)/i.test(message.text())) errors.push(message.text());
    });
    page.setDefaultTimeout(60000);
    await page.goto(url);
    return page;
  }
  try {
    const host = await open(local);
    await host.selectOption('#map','desert');
    assert(!await host.isVisible('#connection'));
    await host.selectOption('#map','checkpoint');
    await host.click('#rogues');
    await host.click('#online');
    await host.fill('#nickname','Host');
    await host.click('#create');
    await host.waitForSelector('#invite');
    const guest = await open(await host.inputValue('#invite'));
    await guest.fill('#nickname','Guest');
    await guest.click('#join');
    await host.click('#lock');
    await guest.waitForFunction(() => document.querySelector('#roomStatus').textContent.includes('locked'));
    assert.equal(await guest.innerText('#roomTitle'), 'Rogues · Private');
    for (const tab of [host,guest]) {
      await tab.click('#leave');
      await tab.click('#online');
      await tab.click('#quick');
    }
    for (const tab of [host,guest]) {
      await tab.waitForFunction(() => document.querySelector('#roomStatus').textContent.includes('locks in'));
      assert.deepEqual(await tab.locator('#members li').allTextContents(), ['Host','Guest']);
    }
    await guest.close();
    await host.close();
    console.log('PASS private room and Quick Play');
    for (const [mode,counts] of [['squads','4 | 16'], ['rogues','1 | 32']]) {
      const page = await open(preview);
      assert.equal(await page.locator('#map,#online,#tour,#tracks').count(), 0);
      assert.equal(await page.inputValue('#density'),'dense');
      assert.equal(await page.inputValue('#townSeed'),'173');
      assert.equal(await page.inputValue('#startDistrict'),'0');
      assert.equal(await page.isVisible('#duo'),false);
      await page.click('#settings');
      await page.click('#logs');
      assert.equal(await page.inputValue('#log'),'No Blackwood rounds saved yet.');
      assert(await page.isDisabled('#copyLog'));
      await page.click('#history button:text("Done")');
      await page.check('#showFps');
      await page.click('#options button:text("Done")');
      await page.click('#'+mode);
      assert.equal(await page.textContent('#rosterSize'), mode==='rogues' ? 'You + 31 CPUs' : 'You + 15 CPUs');
      await page.click('#start');
      await page.waitForFunction(expected => !document.querySelector('#hud').hidden &&
        document.querySelector('#counts').textContent === expected, counts);
      const total = mode==='rogues' ? 32 : 16;
      await page.waitForFunction(n => window.OUTBREAK_DIRECTOR?.state.players.length === n, total);
      const [x,y]=await page.evaluate(()=>OUTBREAK_DIAGNOSTICS.player_position);
      assert.ok(Math.hypot(x-144,y-144)<10,'regular Blackwood must start near the skybridge');
      assert.equal(await page.evaluate(()=>!!Module.town),false,'default district is in game.data');
      const ids = await page.evaluate(() => window.OUTBREAK_DIRECTOR.state.players.map(p => p.id));
      assert.deepEqual(ids.sort((a,b) => a-b), Array.from({length:total}, (_,i) => i));
      await page.waitForFunction(()=>document.querySelector('#fpsMeter').textContent.includes('FPS'));
      await page.reload();
      await page.click('#settings');
      await page.click('#logs');
      await page.selectOption('#reportSection','graphics');
      assert.match(await page.inputValue('#log'),/GRAPHICS ·/);
      assert(await page.isEnabled('#copyLog'));
      console.log('PASS', mode, counts);
      await page.close();
    }
    for(const [mode,district,sx,sy] of [['squads',3,880,880],['rogues',3,950,936],
                                        ['squads',2,144,880],['squads',1,880,144]]){
      const page = await open(preview);
      await page.click('#'+mode);
      await page.click('#townLabel');
      await page.selectOption('#startDistrict',String(district));
      await page.click('#start');
      await page.waitForFunction(()=>window.OUTBREAK_DIRECTOR?.state.players.length &&
        window.OUTBREAK_DIAGNOSTICS?.rendered_frame_count>0);
      const [x,y]=await page.evaluate(()=>OUTBREAK_DIAGNOSTICS.player_position);
      assert.ok(Math.hypot(x-sx,y-sy)<10,mode+' district '+district+' started at '+[x,y]);
      console.log('PASS',mode,'district',district);
      await page.close();
    }
    assert.deepEqual(errors, []);
  } finally {
    await browser.close();
  }
}
run().catch(error => { console.error(error); process.exitCode = 1; });
