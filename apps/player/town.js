// The standard Blackwood district ships inside game.data and the room engine.
// Optional CPU layouts come from static files or the local seed generator.
(() => {
  const {seeds,orders,districts,standard:[baseSeed,baseDensity]}=window.blackwoodTown;
  const local=!!byId('map'), density=byId('density'), options=byId('townOptions');
  const stats=byId('townStats'), menu=byId('menu');
  let seed=byId('townSeed');
  if(!local) {
    const select=document.createElement('select');
    select.id=seed.id;
    for(const n of seeds) select.add(new Option(n,n));
    seed.replaceWith(select);
    seed=select;
  }
  const saved=location.hash.match(/^#town\/(\d{1,6})\/(open|mixed|dense)$/);
  const restore=saved && (local || seeds.includes(+saved[1]));
  seed.value=restore ? +saved[1] : baseSeed;
  density.value=restore ? saved[2] : baseDensity;
  if(restore && site) site.value='3';

  let key, current, preview, imageURL;
  function showDistricts(plan) {
    const corners=['NW','NE','SW','SE'];
    orders[plan].forEach((corner,i)=>{
      const label=districts[i]+' · '+corners[corner];
      startDistrict.options[i].textContent=label;
      if(site) site.querySelector('option[value="'+(i+3)+'"]').textContent=label;
    });
  }
  function showPreview() {
    const active=options.open && map.value==='checkpoint';
    menu.classList.toggle('town',active && !!preview);
    if(active && preview) menu.style.setProperty('--town-art','url('+preview+')');
  }
  function drawPreview(radar) {
    const crop=document.createElement('canvas');
    crop.width=crop.height=1536;
    crop.getContext('2d').drawImage(radar,0,0,crop.width,crop.height);
    preview=crop.toDataURL();
    showPreview();
  }
  function prepare() {
    if(map.value!=='checkpoint' || !seed.validity.valid) {
      showPreview();
      return;
    }
    const n=Number(seed.value), d=density.value;
    const next='#town/'+n+'/'+d;
    const standard=n===baseSeed && d===baseDensity;
    if(!location.hash || location.hash.startsWith('#town')) {
      const hash=standard ? '' : next;
      if(location.hash!==hash) history.replaceState(null,'',location.pathname+location.search+hash);
    }
    byId('townLabel').textContent='Blackwood · '+d[0].toUpperCase()+d.slice(1)+' · '+n;
    if(key===next) { showPreview(); return current; }
    key=next;
    preview=null;
    showPreview();
    if(standard) {
      showDistricts(0);
      stats.textContent='98 buildings · 15.6% land coverage';
      current=null;
      terrain.decode().then(()=>{ if(key===next) drawPreview(terrain); }).catch(()=>{});
      return;
    }
    stats.textContent='Loading Blackwood…';
    current=load(n,d,next);
    current.catch(()=>{
      if(key===next) { stats.textContent='Could not load this layout. Choose another seed.'; key=null; }
    });
    return current;
  }
  async function load(n,d,request) {
    const response=local
      ? await fetch('/town',{method:'POST',headers:{'Content-Type':'application/json'},
          body:JSON.stringify({seed:n,density:d})})
      : await fetch('town-'+n+'-'+d+'.bin');
    if(!response.ok) throw Error('Could not load Blackwood. Return to the menu to retry.');
    const bytes=await response.arrayBuffer(), sizes=new DataView(bytes);
    const result={};
    let start=24;
    for(const [i,name] of ['map','routes','mesh','overview'].entries()) {
      const size=sizes.getUint32(i*4,true);
      result[name]=new Uint8Array(bytes,start,size);
      start+=size;
    }
    result.plan=sizes.getUint8(start);
    if(start+1!==bytes.byteLength || !orders[result.plan]) throw Error('Invalid district layout');
    if(request!==key) return;
    const url=URL.createObjectURL(new Blob([result.overview],{type:'image/svg+xml'}));
    const radar=new Image();
    radar.src=url+'#radar';
    try { await radar.decode(); }
    catch(error) { URL.revokeObjectURL(url); throw error; }
    if(request!==key) { URL.revokeObjectURL(url); return; }
    if(imageURL) URL.revokeObjectURL(imageURL);
    imageURL=url;
    showDistricts(result.plan);
    drawPreview(radar);
    stats.textContent=sizes.getUint32(16,true)+' buildings · '+sizes.getUint32(20,true)/10+'% land coverage';
    return {result,radar,url};
  }
  options.ontoggle=showPreview;
  for(const input of [byId('map'),seed,density]) input?.addEventListener('change',prepare);
  byId('shuffleTown').onclick=()=>{
    const others=seeds.filter(n=>n!==Number(seed.value));
    seed.value=local ? Math.floor(Math.random()*1000000) : others[Math.floor(Math.random()*others.length)];
    prepare();
  };
  window.loadTown=async()=>{
    const variant=await prepare();
    if(!variant) return;
    const {result,radar,url}=variant;
    radar.id='terrain';
    byId('terrain').replaceWith(radar);
    world.style.backgroundImage='url('+url+'#tactical)';
    return result;
  };
  prepare();
})();
