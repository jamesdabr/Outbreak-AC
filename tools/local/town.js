// Loopback-only Solo controls. Preserve the layout across a return to menu.
(() => {
  const seed=byId('townSeed'), density=byId('density');
  const saved=location.hash.match(/^#town(?:\/(\d{1,6})\/(open|mixed|dense))?$/);
  if(saved) {
    map.value='town';
    if(saved[1]) { seed.value=saved[1]; density.value=saved[2]; }
    map.onchange();
  }
  let current, key, imageURL;
  const stats=byId('townStats');
  function prepare() {
    if(map.value!=='town' || !seed.validity.valid) {
      if(location.hash.startsWith('#town')) history.replaceState(null,'','/');
      return;
    }
    const next='#town/'+seed.valueAsNumber+'/'+density.value;
    if(location.hash!==next) history.replaceState(null,'',next);
    if(key===next) return current;
    key=next;
    stats.textContent='Generating district…';
    current=generate(next);
    current.catch(()=>{
      if(key===next) { stats.textContent='Could not generate the district. Try another seed.'; key=null; }
    });
    return current;
  }
  for(const input of [map,seed,density]) input.addEventListener('change',prepare);
  byId('shuffleTown').onclick=()=>{
    seed.value=Math.floor(Math.random()*1000000);
    prepare();
  };

  async function generate(request) {
    const response=await fetch('/town',{method:'POST',headers:{'Content-Type':'application/json'},
      body:JSON.stringify({seed:seed.valueAsNumber,density:density.value})});
    if(!response.ok) throw Error('Town generation failed. Return to the menu and try another seed.');
    const bytes=await response.arrayBuffer(), sizes=new DataView(bytes);
    const result={};
    let start=16;
    for(const [i,name] of ['map','routes','mesh','overview'].entries()){
      const size=sizes.getUint32(i*4,true);
      result[name]=new Uint8Array(bytes,start,size);
      start+=size;
    }
    if(request!==key) return;
    const url=URL.createObjectURL(new Blob([result.overview],{type:'image/svg+xml'}));
    const radar=new Image();
    radar.src=url+'#radar';
    await radar.decode();
    if(request!==key) { URL.revokeObjectURL(url); return; }
    if(imageURL) URL.revokeObjectURL(imageURL);
    imageURL=url;
    const preview=document.createElement('canvas');
    preview.width=1248; preview.height=1200;
    preview.getContext('2d').drawImage(radar,-59*4,-57*4,4096,4096);
    byId('menu').style.setProperty('--town-art','url('+preview.toDataURL()+')');
    const count=response.headers.get('X-Town-Buildings'), cover=response.headers.get('X-Town-Coverage');
    stats.textContent=count+' buildings · '+cover+' land coverage';
    return {result,radar,url};
  }
  window.loadTown=async()=>{
    const {result,radar,url}=await prepare();
    radar.id='terrain';
    byId('terrain').replaceWith(radar);
    world.style.backgroundImage='url('+url+'#tactical)';
    return result;
  };
  if(saved) prepare();
})();
