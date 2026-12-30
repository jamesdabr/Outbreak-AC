// The preview uses the first frame of the two game meshes. Rotation, zoom
// and light are preview-only. No second animation rig or packaged skin files.
const Locker=(()=>{
  'use strict';
  const el=id=>document.getElementById(id);
  const storage='blackwood.locker.v1';
  const outlines={'Ice blue':'#81ecff',Lime:'#caff64',Gold:'#ffca56',White:'#f5f8ff',Off:'#000000'};
  const dialog=el('locker'), canvas=el('outfitPreview'), outline=el('outlineColor');
  let saved=Outfit.encode(Outfit.base), tint='Ice blue', draft, preview, group, view, angle;
  try {
    const data=JSON.parse(localStorage.getItem(storage));
    saved=Outfit.validate(data?.code);
    if(Object.hasOwn(outlines,data?.tint))tint=data.tint;
  }catch{} // Private browsing may disable storage. Keep session choices.

  // Pick looks by stable survivor ID, independently of team and life.
  const presets=[
    {hood:'No hood',haircut:'Buzz',tone:'Amber',beard:'Stubble',jacket:'Marine',left:'Slate',pants:'Charcoal',finish:'Marine'},
    {hood:'Field',face:'Ellis',tone:'Umber',hoodBase:'Rust',jacket:'Rust',left:'Rust',pants:'Sand',knees:'Ink',mark:'Bars'},
    {face:'Idris',hoodBase:'Chalk',jacket:'Slate',jacketPattern:'Camo',vest:'Pine',pants:'Moss',finish:'Pine',riflePattern:'Camo'},
    {hood:'No hood',face:'Reese',tone:'Honey',haircut:'Swept',hairColor:'Auburn',left:'Sand',jacket:'Sand',vest:'Marine',pants:'Ink'},
    {hood:'Field',face:'Mara',tone:'Rose',hoodBase:'Pine',jacket:'Pine',left:'Ink',pants:'Slate',mark:'Cross',finish:'Sand'},
    {hood:'No hood',face:'Idris',tone:'Olive',beard:'Beard',detail:'Scar',jacket:'Ochre',left:'Ochre',pants:'Pine',vest:'Ink'}
  ].map(style=>({...Outfit.base,...style}));
  function roster(codes=[saved]){
    const looks=codes.map(Outfit.decode);
    const keys=[[],[]], start=Object.keys(Outfit.groups).filter(k=>k!=='Rifle');
    const fields=[start.flatMap(k=>Outfit.groups[k]),Outfit.groups.Rifle];
    return {
      highlight:parseInt(outlines[tint].slice(1),16),
      paint(kind,id,heap,ptr){
        const look=looks[id] || presets[id%presets.length];
        const key=fields[kind].map(([k])=>look[k]).join('/');
        const first=keys[kind].indexOf(key);
        if(first>=0)return first;
        const atlas=kind?Skins.rifle(look):Skins.body(look);
        heap.set(atlas.getContext('2d').getImageData(0,0,atlas.width,atlas.height).data,ptr);
        keys[kind][id]=key;
        return id;
      }
    };
  }

  function renderer(){
    const gl=canvas.getContext('webgl2',{alpha:true,antialias:true,preserveDrawingBuffer:true});
    if(!gl)throw Error('WebGL 2 unavailable');
    const program=gl.createProgram();
    function shader(type,source){
      const s=gl.createShader(type);
      gl.shaderSource(s,'#version 300 es\n'+source);gl.compileShader(s);
      if(!gl.getShaderParameter(s,gl.COMPILE_STATUS))throw Error(gl.getShaderInfoLog(s));
      gl.attachShader(program,s);gl.deleteShader(s);
    }
    shader(gl.VERTEX_SHADER,`
      layout(location=0) in vec3 position;
      layout(location=1) in vec2 uv;
      uniform vec3 center;
      uniform vec2 rotateZ, scale;
      out vec2 st;
      out vec3 eye;
      void main(){
        vec3 p=position-center;
        eye=vec3(dot(p.xy,vec2(-rotateZ.y,rotateZ.x)),p.z,dot(p.xy,rotateZ));
        gl_Position=vec4(eye.xy*scale, -eye.z/90.0, 1.0);
        st=uv;
      }`);
    shader(gl.FRAGMENT_SHADER,`
      precision highp float;
      uniform sampler2D atlas;
      in vec2 st;
      in vec3 eye;
      out vec4 frag;
      void main(){
        vec3 n=normalize(cross(dFdx(eye),dFdy(eye)));
        float light=.77+.37*dot(n,normalize(vec3(-.5,.8,.55)))+.12*pow(1.-abs(n.z),2.);
        frag=vec4(texture(atlas,st).rgb*light,1.);
      }`);
    gl.linkProgram(program);
    if(!gl.getProgramParameter(program,gl.LINK_STATUS))throw Error(gl.getProgramInfoLog(program));
    gl.useProgram(program);
    gl.enable(gl.DEPTH_TEST);
    const uniform=name=>gl.getUniformLocation(program,name);
    const center=uniform('center'), rotation=uniform('rotateZ'), scale=uniform('scale');
    function mesh(data,xyz=data.xyz){
      const vao=gl.createVertexArray();
      gl.bindVertexArray(vao);
      for(const [i,array] of [xyz,data.uv].entries()){
        gl.bindBuffer(gl.ARRAY_BUFFER,gl.createBuffer());
        gl.bufferData(gl.ARRAY_BUFFER,new Float32Array(array),gl.STATIC_DRAW);
        gl.enableVertexAttribArray(i);gl.vertexAttribPointer(i,3-i,gl.FLOAT,false,0,0);
      }
      gl.bindBuffer(gl.ELEMENT_ARRAY_BUFFER,gl.createBuffer());
      gl.bufferData(gl.ELEMENT_ARRAY_BUFFER,new Uint16Array(data.indices),gl.STATIC_DRAW);
      return texture=>{
        gl.bindVertexArray(vao);gl.bindTexture(gl.TEXTURE_2D,texture);
        gl.drawElements(gl.TRIANGLES,data.indices.length,gl.UNSIGNED_SHORT,0);
      };
    }
    const {body,rifle}=globalThis.lockerModels;
    const survivor=mesh(body), held=mesh(rifle), slung=mesh(rifle,rifle.slung);
    const fabric=gl.createTexture(), metal=gl.createTexture();
    function upload(texture,source){
      gl.bindTexture(gl.TEXTURE_2D,texture);
      gl.texImage2D(gl.TEXTURE_2D,0,gl.RGBA,gl.RGBA,gl.UNSIGNED_BYTE,source);
      for(const param of [gl.TEXTURE_WRAP_S,gl.TEXTURE_WRAP_T])gl.texParameteri(gl.TEXTURE_2D,param,gl.CLAMP_TO_EDGE);
      gl.generateMipmap(gl.TEXTURE_2D);
    }
    function draw(){
      const dpr=Math.min(devicePixelRatio,2);
      const w=Math.round(canvas.clientWidth*dpr), h=Math.round(canvas.clientHeight*dpr);
      if(!w||!h)return;
      if(canvas.width!==w || canvas.height!==h){canvas.width=w;canvas.height=h;}
      gl.viewport(0,Math.round(15*dpr),w,h);
      gl.clear(gl.COLOR_BUFFER_BIT|gl.DEPTH_BUFFER_BIT);
      const face=view==='faceView', gun=view==='rifleView', back=view==='backView';
      const size=face?Math.min(w/16,h/16):gun?Math.min(w/36,h/22):Math.min(w/39,h/65);
      gl.uniform3fv(center,face?[0,-3.6,24]:gun?[10,-6,12]:[-2,-2,2.5]);
      gl.uniform2f(rotation,Math.cos(angle),Math.sin(angle));
      gl.uniform2f(scale,2*size/w,2*size/h);
      if(!gun)survivor(fabric);
      if(!face)(back?slung:held)(metal);
    }
    new ResizeObserver(draw).observe(canvas);
    return {draw,update(){
      upload(fabric,Skins.body(draft));upload(metal,Skins.rifle(draft));draw();
    }};
  }

  function changeView(id){
    view=id;
    angle=({fullOutfit:-.42,faceView:-.15,backView:Math.PI+.22,rifleView:-Math.PI/2})[id];
    for(const button of dialog.querySelectorAll('.viewTools button'))button.setAttribute('aria-pressed',String(button.id===view));
    preview?.draw();
  }
  function controls(){
    const fields=el('outfitFields');
    fields.replaceChildren();
    for(const button of el('outfitGroups').children)button.setAttribute('aria-pressed',String(button.textContent===group));
    const bare=draft.hood==='No hood';
    for(const [key,label,values] of Outfit.groups[group]){
      const field=document.createElement('label'), select=document.createElement('select');
      select.id='look-'+key;
      for(const choice of values)select.add(new Option(choice,choice));
      select.value=draft[key];
      field.append(label);
      if(Outfit.dyes[values.at(-1)] || ['tone','hairColor'].includes(key)){
        const chip=document.createElement('i');
        function swatch(){
          const value=select.value;
          const base={Hood:'hoodBase',Jacket:'jacket',Vest:'vest',Trousers:'pants',Rifle:'finish'}[group];
          chip.style.background=Outfit.dyes[value]||Outfit.tones[value]||Outfit.hair[value]||Outfit.dyes[draft[base]];
        }
        swatch();field.append(chip);
        select.addEventListener('change',swatch);
      }
      field.append(select);fields.append(field);
      field.hidden=group==='Hood' && bare && key!=='hood' || key==='badge' && draft.mark==='None';
      select.onchange=()=>{
        draft[key]=select.value;
        if(['mark','hood','hoodBase','jacket','vest','pants','finish'].includes(key)){
          controls();el(select.id).focus({preventScroll:true});
        }
        preview?.update();
      };
    }
    el('outfitNote').textContent=group==='Face' && !bare?'Choose No hood under Hood to reveal your haircut.':
      group==='Hood' && bare?'Your haircut is visible. Your hood colors are saved for later.':
      group==='Rifle'?'Assault rifle only. Equip it in a match to see your finish. Dropped rifles keep their standard finish.':
      'Outfits stay the same across teams. Only you see your chosen ally outline.';
  }
  function tab(name){
    group=name;controls();
    changeView(name==='Rifle'?'rifleView':name==='Face'||name==='Hood'?'faceView':'fullOutfit');
  }
  for(const name of Object.keys(Outfit.groups)){
    const button=document.createElement('button');
    button.textContent=name;button.onclick=()=>tab(name);
    el('outfitGroups').append(button);
  }
  for(const name of Object.keys(outlines))outline.add(new Option(name,name));
  outline.onchange=()=>{outline.style.borderColor=outlines[outline.value];};
  el('openLocker').onclick=()=>{
    draft=Outfit.decode(saved);
    outline.value=tint;outline.onchange();
    dialog.showModal();
    if(!preview){
      try {preview=renderer();}
      catch(error){el('dragHelp').textContent='3D preview unavailable';console.warn(error);}
    }
    tab('Jacket');preview?.update();
  };
  el('saveOutfit').onclick=()=>{
    saved=Outfit.encode(draft);tint=outline.value;
    try {localStorage.setItem(storage,JSON.stringify({code:saved,tint}));}catch{}
    dialog.close();
  };
  el('cancelOutfit').onclick=()=>dialog.close();
  el('resetOutfit').onclick=()=>{
    draft={...Outfit.base};outline.value='Ice blue';outline.onchange();controls();preview?.update();
  };
  el('mixOutfit').onclick=()=>{
    draft={...presets[Math.floor(Math.random()*presets.length)]};
    for(const key of ['face','tone','hairColor','detail','hood','mark','riflePattern','finish']){
      const options=Object.values(Outfit.groups).flat().find(([k])=>k===key)[2];
      draft[key]=options[Math.floor(Math.random()*options.length)];
    }
    controls();preview?.update();
  };
  for(const button of dialog.querySelectorAll('.viewTools button'))button.onclick=()=>changeView(button.id);
  let drag;
  canvas.onpointerdown=e=>{canvas.setPointerCapture(e.pointerId);drag=e.clientX;};
  canvas.onpointermove=e=>{
    if(!canvas.hasPointerCapture(e.pointerId))return;
    angle+=(drag-e.clientX)*.014;drag=e.clientX;preview?.draw();
  };
  canvas.onkeydown=e=>{
    if(e.key==='ArrowLeft'||e.key==='ArrowRight'){
      e.preventDefault();angle+=e.key==='ArrowLeft'?.2:-.2;preview?.draw();
    }
  };
  return {roster,code:()=>saved};
})();
