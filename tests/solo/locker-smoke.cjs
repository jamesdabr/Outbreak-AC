// Usage: node tests/solo/locker-smoke.cjs <launcher or exported player URL>
'use strict';
const {chromium}=require('playwright');
const assert=require('node:assert/strict');

async function run(url) {
  const browser=await chromium.launch({executablePath:process.env.CHROMIUM_PATH || undefined,
    args:['--use-gl=angle','--use-angle=swiftshader','--enable-unsafe-swiftshader']});
  try {
    const page=await browser.newPage({viewport:{width:960,height:540}});
    const errors=[];
    page.setDefaultTimeout(60000);
    page.on('pageerror',e=>errors.push(e.message));
    page.on('console',m=>{if(/GL_INVALID|INVALID_OPERATION|failed to load (texture|model)/i.test(m.text()))errors.push(m.text());});
    await page.goto(url);
    const tab=name=>page.locator('#outfitGroups').getByRole('button',{name,exact:true}).click();
    await page.click('#openLocker');
    await page.selectOption('#look-left','Marine');
    await tab('Hood');
    await page.selectOption('#look-hood','No hood');
    assert.equal(await page.isVisible('#look-crown'),false);
    await tab('Face');
    await page.selectOption('#look-haircut','Swept');
    await tab('Rifle');
    await page.selectOption('#look-finish','Signal');
    assert.equal(await page.textContent('#dragHelp'),'Drag to rotate');
    await page.click('#saveOutfit');
    await page.reload();
    await page.click('#openLocker');
    assert.equal(await page.inputValue('#look-left'),'Marine');
    await page.click('#resetOutfit');
    await page.click('#cancelOutfit');
    const look=await page.evaluate(()=>Outfit.decode(Locker.code()));
    assert.equal(look.hood,'No hood');
    assert.equal(look.haircut,'Swept');
    assert.equal(look.finish,'Signal');

    // Check the actual body and rifle textures requested by a CPU match.
    await page.evaluate(()=>{
      window.painted={};
      for(const kind of ['body','rifle']){
        const draw=Skins[kind];
        Skins[kind]=s=>{ (painted[kind]??=[]).push(Outfit.encode(s));return draw(s); };
      }
    });
    await page.click('#start');
    await page.waitForFunction(()=>window.OUTBREAK_DIRECTOR?.state?.timeMs>=1000);
    assert.equal(await page.evaluate(()=>['body','rifle'].every(k=>
      painted[k][0]===Locker.code() && painted[k].length>1 && painted[k].length<=7)),true);
    console.log('PASS Locker persistence, cancellation, CPU round and shared texture cache');

    // Deterministic online presentation fixture. Two visible survivors, the
    // second sharing the engine team color (4 % 4) but never the actual team.
    await page.goto(url);
    await page.evaluate(()=>{
      const scene=window.scene={frames:0,slot:1,team:0};
      const graphics=Module.onGraphics;
      Module.onGraphics=(...args)=>{scene.frames++;graphics(...args);};
      Module.coop={loaded(){},pin(){},aim(){},pose(){},correction(){},rendered(){},predict(){return -1;},effects(){return 0;},
        frame(ptr,size){
          const rows=HEAPF32.subarray(ptr>>>2,(ptr>>>2)+size);
          rows.fill(0);
          rows.set([1,512,572,0,0,0,100,0,0,0,4.5,6,1,6,1,1]);
          for(let i=1;i<=2;i++)rows.set([1,510+i*4,566,0,i===1?180:0,0,100,0,0,
            i===1?scene.team:4,4.5,scene.slot===1?6:0,1,6,scene.slot,1],16*i);
          rows[size-2]=-1;
          return 1;
        }};
    });
    await page.click('#start');
    await page.waitForFunction(()=>scene.frames>5);
    await page.evaluate(()=>{document.getElementById('hint').hidden=true;});
    async function outlined(slot,team){
      await page.evaluate(state=>Object.assign(scene,state),{frames:0,slot,team});
      await page.waitForFunction(()=>scene.frames>3);
      const png=await page.screenshot();
      return page.evaluate(async b64=>{
        const image=new Image();
        image.src='data:image/png;base64,'+b64;
        await image.decode();
        const ctx=document.createElement('canvas').getContext('2d');
        ctx.canvas.width=image.width;ctx.canvas.height=image.height;ctx.drawImage(image,0,0);
        const pixels=ctx.getImageData(0,0,image.width,image.height).data;
        let count=0;
        for(let i=0;i<pixels.length;i+=4)
          if(Math.abs(pixels[i]-129)<5 && Math.abs(pixels[i+1]-236)<5 && pixels[i+2]>250)count++;
        return count;
      },png.toString('base64'));
    }
    assert.ok(await outlined(1,0)>40,'held rifle, ally outline');
    assert.ok(await outlined(2,0)>40,'slung rifle, ally outline');
    assert.equal(await outlined(2,1),0,'outline disappeared on team change');
    assert.deepEqual(errors,[]);
    console.log('PASS held and slung presentation, ally outline and team change');
  } finally { await browser.close(); }
}
run(process.argv[2]).catch(error=>{console.error(error);process.exitCode=1;});
