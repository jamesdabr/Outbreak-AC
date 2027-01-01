// Run with node tests/solo/crowd-smoke.cjs <local player URL> [squads|rogues].
// Fixed online presentation snapshots exercise the actual browser renderer
// without a network match. Use Solo as well for combat and wound checks.
const assert=require('node:assert/strict');
const {chromium}=require('playwright');

async function run(url,mode='squads') {
  assert(url && ['squads','rogues'].includes(mode));
  const browser=await chromium.launch({executablePath:process.env.CHROMIUM_PATH||undefined,
    args:['--use-gl=angle','--use-angle=swiftshader','--enable-unsafe-swiftshader']});
  try {
    const page=await browser.newPage({viewport:{width:800,height:450}});
    const errors=[];
    page.on('pageerror',e=>errors.push(e.message));
    page.on('console',e=>{
      if(/GL_INVALID|INVALID_OPERATION|INVALID_VALUE|out of bounds|WebGL warning|failed to load (texture|model)/i.test(e.text()))
        errors.push(e.text());
    });
    await page.goto(url);
    await page.evaluate(()=>{
      const test=window.crowd={actors:0,range:25,clip:1,rows:[],draws:0,triangles:0,error:null};
      const graphics=Module.onGraphics;
      Module.onGraphics=(...args)=>{
        test.rows.push({lod:args.slice(19),draws:test.draws,triangles:test.triangles});
        test.draws=test.triangles=0;
        graphics(...args);
      };
      // Frozen camera with no predicted motion or impact queue. Use the
      // current onlineview::infected row including the incarnation counter.
      Module.coop={pin(){},loaded(){},rendered(){},predict(){return -1;},effects(){return 0;},frame(ptr,size){
        const data=HEAPF32.subarray(ptr>>>2,(ptr>>>2)+size);
        data.fill(0);
        data.set([1,512,572,0,0,0,100,0,0,0,4.5,test.scope?5:0,-1,-1,2,1]);
        data[size-2]=-1;
        data[size-1]=Number(!!test.scope);
        for(let i=0;i<test.actors;i++) {
          const x=512+(i%8-3.5)*1.8, y=572-test.range-Math.floor(i/8)*1.6;
          const once=Number(!test.held && (test.clip===2||test.clip===16));
          data.set([1,x,y,0,180,test.held?5:test.mixed?i%6:0,i%6,test.clip,once,54,1],32*16+i*11);
        }
        return 1;
      }};
    });
    await page.click('#'+mode);
    await page.click('#start');
    await page.waitForFunction(()=>crowd.rows.length>6,null,{timeout:90000});
    await page.evaluate(()=>{
      const flush=GLImmediate.flush;
      GLImmediate.flush=function(n,start,ptr) {
        if(this.mode===4 && n && this.stride===24 && this.liveClientAttributes.length===3) {
          const v=this.lastVertex;
          crowd.draws++;
          crowd.triangles+=n/3;
          if(this.firstVertex!==0 || v>12288 || n>65532 || n%3 || this.vertexData.length!==6*v)
            crowd.error='Invalid packed vertex range';
          const data=this.vertexData;
          for(let i=0;i<v*6;i+=6) {
            if(!Number.isFinite(data[i]+data[i+1]+data[i+2])) crowd.error='Non-finite position';
            if(!(data[i+3]>=0 && data[i+3]<=1 && data[i+4]>=0 && data[i+4]<=1))
              crowd.error='Invalid texture coordinates';
          }
          for(let i=0;i<n;i++) if(HEAPU16[(ptr>>>1)+i]>=v) crowd.error='Index outside this draw';
        }
        return flush.apply(this,arguments);
      };
    });

    async function scene(actors,range,clip=1,scope=false,mixed=false,held=false) {
      await page.evaluate(state=>{Object.assign(crowd,state,{rows:[]});},{actors,range,clip,scope,mixed,held});
      await page.waitForFunction(()=>crowd.error || crowd.rows.length>=6,null,{timeout:60000});
      const {row,error}=await page.evaluate(()=>({row:crowd.rows.at(-1),error:crowd.error}));
      assert.equal(error,null);
      assert.deepEqual(errors,[]);
      const visible=range<0?0:actors;
      assert.equal(row.lod.reduce((s,n)=>s+n,0),visible);
      const triangles=row.lod.reduce((s,n,i)=>s+n*[2824,1288,560,260][i],0);
      assert.equal(row.triangles,mode==='squads'?triangles:0);
      if(mode==='squads' && visible) assert(row.draws>0 && row.draws<visible);
      return row;
    }
    const normal=await scene(24,25);
    assert.deepEqual(normal.lod,[0,24,0,0]);
    if(mode==='squads') {
      assert.equal(normal.draws,6);
      const dense=await scene(128,25);
      assert(dense.lod[1]>0 && dense.lod[2]>0);
      assert.equal((await scene(64,25,2)).lod[0],64);
      assert.equal((await scene(48,40,2,false,false,true)).lod[0],48);
      assert.equal((await scene(24,12,16)).lod[0],24);
      assert.equal((await scene(48,25,1,true)).lod[0],48);
      await scene(24,12,1,false,true);
      assert.equal((await scene(1024,-450)).draws,0);
    } else {
      assert.deepEqual((await scene(64,25)).lod,[0,64,0,0]);
    }
    console.log('PASS',mode,'crowd draw bounds, triangle counts and model visibility');
  } finally { await browser.close(); }
}
run(...process.argv.slice(2)).catch(e=>{console.error(e);process.exitCode=1;});
