// Original procedural art in the stock player (640 x 400) and assault world
// (256 x 128) UV layouts. The locker and game use the very same two atlases.
const Skins=(()=>{
  'use strict';
  const {dyes,tones,hair}=Outfit;
  const dark='#10161e', light='#fffae6';
  function painter(rifle) {
    const canvas=document.createElement('canvas');
    canvas.width=rifle?256:512;
    canvas.height=rifle?128:512;
    const c=canvas.getContext('2d',{willReadFrequently:true});
    if(!rifle)c.scale(canvas.width/640,canvas.height/400);
    const box=(color,x,y,w,h)=>{c.fillStyle=color;c.fillRect(x,y,w,h);};
    function path(points){
      c.beginPath();
      for(let i=0;i<points.length;i+=2)c.lineTo(points[i],points[i+1]);
    }
    function poly(color,...points){path(points);c.fillStyle=color;c.fill();}
    function line(color,width,...points){path(points);c.lineWidth=width;c.strokeStyle=color;c.stroke();}
    function oval(color,x,y,w,h){
      c.beginPath();c.ellipse(x,y,w,h,0,0,Math.PI*2);c.fillStyle=color;c.fill();
    }
    // Keep pattern placement and weathering stable across all views and clients.
    let seed=957;
    const rand=()=>((seed=Math.imul(seed,1664525)+1013904223>>>0)>>>8)/16777216;
    function panel(color,x,y,w,h,pattern){
      box(color,x,y,w,h);
      c.save();
      c.beginPath();c.rect(x,y,w,h);c.clip();
      if(pattern==='Camo'){
        for(let i=0;i<w*h/210;i++){
          const a=x+w*rand(), b=y+h*rand();
          poly([dark+'66',light+'42','#38342b66'][i%3],a-19,b-4,a-8,b-5,a,b-11,a+14,b-4,a+6,b+5,a-4,b+3,a-10,b+7);
        }
      }else if(pattern && pattern!=='Plain' && pattern!=='Solid'){
        const step=pattern==='Twill'?5:19;
        for(let i=-h;i<w+h;i+=step){
          line(dark+'44',pattern==='Stripes'?8:1.5,x+i,y,x+i-h,y+h);
          line(light+'29',1,x+i+2,y,x+i-h+2,y+h);
          if(pattern==='Quilted')line(dark+'55',2,x+i,y,x+i+h,y+h);
        }
      }
      const g=c.createLinearGradient(x,y,x+w,y);
      for(const [t,col] of [[0,dark+'70'],[.18,'#0000'],[.55,light+'17'],[1,dark+'50']])g.addColorStop(t,col);
      box(g,x,y,w,h);
      c.restore();
    }
    function stitch(x,y,w){
      line(dark+'99',2,x,y,x+w,y);
      c.setLineDash([3,3]);line(light+'80',1,x,y+1,x+w,y+1);c.setLineDash([]);
    }
    function pocket(color,x,y,w,h){
      box(dark+'99',x-2,y-1,w+4,h+5);
      panel(color,x,y,w,h);
      line(dark+'aa',3,x,y+h*.36,x+w*.5,y+h*.45,x+w,y+h*.36);
      line(light+'70',1,x,y+1,x+w,y+1);
      box(dark+'90',x+w*.43,y+h*.25,w*.14,h*.34);
      oval('#b6ae8c',x+w*.5,y+h*.35,1.7,1.5);
    }
    return {canvas,c,box,poly,line,oval,rand,panel,stitch,pocket};
  }

  function head(s,p,trim){
    const {c,box,poly,line,oval,panel,rand}=p;
    const skin=tones[s.tone], locks=hair[s.hairColor], bare=s.hood==='No hood', shaved=s.haircut==='Shaved';
    const cloth=key=>trim(key,'hoodBase');
    // Rear dome and front surround. The open face is a separate island.
    if(bare){
      box(skin,155,0,136,266);
      if(!shaved){
        const length={Buzz:68,Crop:96,Swept:111}[s.haircut];
        panel(locks,155,0,136,length);
        poly(locks,155,120,291,120,291,183,267,211,262,172,246,159,216,s.haircut==='Swept'?173:156,184,170,177,213,155,190);
        for(let i=0;i<85;i++){
          const x=162+rand()*120,y=rand()*length;
          line(light+'25',1,x,y,x+(s.haircut==='Swept'?12:2),y+6);
        }
      }
      box(dyes[s.jacket],155,249,136,20);
    }else{
      panel(dyes[s.hoodBase],155,0,136,274,s.hoodPattern);
      panel(cloth('crown'),193,0,60,163,s.hoodPattern);
      for(const x of [193,253])line(cloth('seams'),3,x,0,x,154);
      panel(cloth('collar'),155,231,136,45,s.hoodPattern);
      line(dark+'88',4,163,242,224,268,283,242);
      const edge=[202,246,182,208,175,179,195,154,222,148,250,154,270,179,263,208,241,246];
      line(dark+'99',20,...edge);
      line(cloth('seams'),15,...edge);
      line(cloth('lining'),s.hood==='Winter'?11:6,...edge);
      if(s.hood==='Winter')for(let i=0;i<68;i++){
        const a=i/67*4.7-2.35;
        oval(light+'52',223+48*Math.sin(a),196-46*Math.cos(a),2.5,3+rand()*4);
      }
    }
    box(skin,199,280,148,120);
    const beard=s.beard==='Beard'||s.beard==='Stubble';
    const whiskers=locks+(s.beard==='Beard'?'ee':'66');
    box(skin,316,248,29,34); // isolated right cheek triangle
    if(beard)poly(whiskers,316,265,345,253,345,275,316,275);
    poly(skin,211,292,238,269,310,269,332,292);
    const profile=['Mara','Ellis','Reese','Idris'].indexOf(s.face);
    const shade='#391d2059';
    for(const side of [-1,1]){
      c.save();c.translate(273,0);c.scale(side,1);
      poly(shade,35,281,71,310,72,380,31,395,48,349,36,326);
      poly(light+'25',13,329,42,325,31,343,15,341);
      poly(shade,3,309,12,341,5,348,0,344);
      const x=[23,22,26,24][profile],y=[315,312,316,314][profile];
      oval('#45222444',x,y,18,10);
      const arch=[16,12,17,14][profile];
      poly(locks,6,y-8,28,y-arch,42,y-9,27,y-arch+[4,5,3,7][profile],9,y-[4,2,6,3][profile]);
      poly('#382322',x-13,y+1,x-4,y-5,x+6,y-5,x+13,y,x,y+5);
      poly('#e5d7bd',x-11,y+1,x-3,y-3,x+6,y-3,x+10,y,x,y+4);
      oval(['#3d544c','#644233','#476476','#523325'][profile],x-1,y,4.6,4.7);
      oval('#15151a',x-1,y,2.6,3.7);
      oval(light,x-2,y-1,1,1);
      line(shade,1.5,x-7,y+6,x+6,y+6,x+10,y+4);
      if(s.detail==='Freckles')for(let i=0;i<13;i++)oval('#612e2288',11+rand()*30,325+rand()*12,1,1);
      if(s.detail==='War paint')poly('#262e2ac9',10,323,48,319,39,331,15,333);
      if(beard){
        poly(whiskers,-1,369,12,367,30,353,48,326,56,315,62,369,26,398,-1,398);
      }
      c.restore();
    }
    if(s.detail==='Scar')line('#973e37',2.4,299,290,292,307,293,322,286,335);
    if(bare && !shaved){
      poly(locks,216,289,235,268,308,268,328,291,303,284,276,s.haircut==='Swept'?297:278,246,282);
    }
    poly('#663628',264,344,267,341,273,345,280,341,282,344,273,347);
    poly(light+'44',271,326,275,329,276,340,270,340);
    if(s.beard==='Beard'||s.beard==='Moustache')poly(locks,251,365,259,354,273,350,288,355,295,365,279,359,268,359);
    poly(profile===0?'#9c4941':'#85483c',257,363,270,359,274,360,278,359,289,363,274,368);
    line('#4c2523',2,257,363,273,364,289,363);
    // The little six-sided island inside the hood closes the mouth UV seam.
    // Sample the matching opening from the face after painting lips and beard.
    c.save();
    c.translate(221,220);c.scale(18/10,21/11);c.translate(-273,-366);
    c.drawImage(p.canvas,260*.8,352*1.28,26*.8,28*1.28,260,352,26,28);
    c.restore();
  }

  function body(s){
    const p=painter(false), {canvas,box,line,poly,oval,stitch,panel,pocket,rand}=p;
    const trim=(key,base)=>dyes[s[key]] || dyes[s[base]];
    const jacket=key=>trim(key,'jacket'), vest=key=>trim(key,'vest'), pants=key=>trim(key,'pants');
    box(dark,0,0,640,400);
    // Torso, front and rear. Leave jacket visible beside the carrier.
    for(const y of [0,182]){
      panel(dyes[s.jacket],0,y,158,178,s.jacketPattern);
      panel(jacket('yoke'),0,y,158,37,s.jacketPattern);
      poly(dark+'aa',26,y+35,50,y+25,108,y+25,132,y+35,148,y+138,109,y+167,47,y+167,10,y+138);
      panel(dyes[s.vest],30,y+42,98,113,s.vestPattern);
      for(const x of [32,109]){
        panel(vest('straps'),x,y,17,121,'Twill');
        box(dark,x-2,y+49,21,12);box('#777769',x,y+51,17,4);
      }
      for(let i=0;i<3;i++)panel(vest('straps'),13,y+91+16*i,132,10);
      for(const x of [33,65,97])pocket(vest('pouches'),x,y+93,29,44);
      panel(dark,0,y+149,157,17);stitch(0,y+151,157);
      box('#827d6f',64,y+150,30,12);box(dark,68,y+153,22,6);
      if(s.mark!=='None'){
        const col=vest('badge');
        box('#141b1c',55,y+55,48,29);
        if(s.mark==='Peaks')line(col,5,60,y+77,74,y+62,89,y+77,95,y+71);
        if(s.mark==='Cross'){box(col,75,y+59,8,21);box(col,66,y+66,26,7);}
        if(s.mark==='Bars')for(let x=63;x<95;x+=12)line(col,6,x,y+78,x+7,y+61);
      }
    }
    // Left and right sleeves each occupy two UV islands.
    for(const [x,w,side] of [[355,69,'left'],[568,62,'left'],[431,67,'right'],[500,65,'right']]){
      panel(jacket(side),x,226,w,135,s.jacketPattern);
      panel(jacket('yoke'),x,226,w,25,s.jacketPattern);stitch(x,251,w);
      panel(jacket('elbows'),x,305,w,24,'Twill');stitch(x,305,w);stitch(x,327,w);
      panel(dark,x,355,w,45,'Twill');stitch(x,360,w);
      if(x===355 || x===431)pocket(jacket(side),x+13,263,31,30);
    }
    for(const [x,w] of [[292,119],[413,155]]){
      panel(dyes[s.pants],x,0,w,193,s.pantsPattern);
      panel(dark,x,0,w,20);
      for(const offset of [.08,.68])pocket(pants('cargo'),x+w*offset,40,w*.24,44);
      panel(pants('cuff'),x,160,w,34,'Twill');stitch(x,161,w);
      for(const offset of [.25,.75]){
        const cx=x+w*offset;
        for(const y of [104,130])panel(pants('knees'),cx-w*.25,y,w*.5,7);
        if(x===413){
          panel(pants('knees'),cx-21,99,42,43);
          for(let i=0;i<4;i++)stitch(cx-17,106+i*9,34);
        }
      }
      stitch(x,21,w);
    }
    for(const y of [0,109]){
      panel('#302e2b',568,y,72,111);panel(pants('tab'),588,y+9,23,19);
      for(let j=0;j<5;j++)line('#908775',2,581,y+39+9*j,620,y+33+9*j);
    }
    head(s,p,trim);
    for(let i=0;i<5700;i++)box(i%2?light+'15':dark+'28',rand()*640,rand()*400,1+rand()*3,1);
    return canvas;
  }

  function rifle(s){
    const {canvas,box,panel,line,oval,poly,rand}=painter(true);
    const finish=dyes[s.finish], tape=dyes[s.tape]||finish, wrap=dyes[s.wrap]||finish;
    panel('#343b42',0,0,256,128);
    panel('#202731',46,107,95,21);
    line('#929895',1,52,112,138,112);
    panel(finish,37,11,74,37,s.riflePattern);
    panel(finish,154,1,102,49,s.riflePattern);
    panel(finish,160,93,40,35,s.riflePattern);
    if(s.riflePattern==='Split'){
      poly(dark,37,11,98,11,69,48,37,48);poly(dark,154,1,204,1,165,49,154,49);
    }
    for(let i=0;i<10;i++)box(dark+'aa',161+i*9,5,4,10);
    for(const y of [19,34,42])line(dark+'70',2,156,y,255,y);
    panel(dark,53,22,44,7);line('#b7b9b2',1,56,28,95,28);
    for(const x of [43,91,104])oval('#141a1e',x,39,2.5,2.5);
    panel(tape,132,26,22,27,'Twill');panel(tape,203,16,22,31,'Twill');
    panel(wrap,172,94,15,33,'Twill');
    panel(dark,111,9,20,39);
    line(tape,6,113,35,133,29);
    if(s.wear==='Worn')for(let i=0;i<550;i++)box(i%2?light+'77':dark+'99',rand()*256,rand()*128,1+rand()*4,.7);
    return canvas;
  }
  return {body,rifle};
})();
