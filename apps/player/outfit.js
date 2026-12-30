// Shared by the player and match service. The order of fields and choices
// defines version 1. Each choice is one hex digit. Never accept paths or art.
(function(root) {
  'use strict';
  const dyes={Ink:'#202630',Charcoal:'#42494b',Slate:'#657687',Chalk:'#d7d5c5',Sand:'#b9a17b',
    Moss:'#64764d',Pine:'#30594d',Copper:'#c68149',Rust:'#9d4835',Ochre:'#e2b33b',
    Marine:'#355785',Plum:'#664863',Signal:'#e15632',Ice:'#91c5c9'};
  const tones={Walnut:'#9e6042',Umber:'#663e31',Amber:'#bf8057',Olive:'#cc9368',Honey:'#dfaa7d',Rose:'#edb897'};
  const hair={Black:'#221e20',Chestnut:'#633d2c',Auburn:'#964e2d',Blond:'#d3ad6b',Silver:'#b7b6ad'};
  const colors=Object.keys(dyes), trim=['Match base',...colors], fabric=['Plain','Twill','Quilted','Camo'];
  const groups={
    Face:[
      ['face','Face',['Mara','Ellis','Reese','Idris']], ['tone','Skin tone',Object.keys(tones)],
      ['haircut','Hair',['Crop','Buzz','Swept','Shaved']], ['hairColor','Hair color',Object.keys(hair)],
      ['beard','Facial hair',['None','Stubble','Beard','Moustache']], ['detail','Detail',['None','Freckles','Scar','War paint']]
    ],
    Hood:[
      ['hood','Style',['No hood','Field','Winter']], ['hoodBase','Fabric',colors], ['hoodPattern','Pattern',fabric],
      ['crown','Crown',trim], ['seams','Piping',trim], ['collar','Collar',trim], ['lining','Lining',trim]
    ],
    Jacket:[
      ['jacket','Fabric',colors], ['jacketPattern','Pattern',fabric], ['left','Left sleeve',trim],
      ['right','Right sleeve',trim], ['yoke','Shoulders',trim], ['elbows','Elbow panels',trim]
    ],
    Vest:[
      ['vest','Carrier',colors], ['vestPattern','Pattern',fabric], ['straps','Webbing',trim],
      ['pouches','Pouches',trim], ['mark','Patch',['Peaks','Cross','Bars','None']], ['badge','Patch color',trim]
    ],
    Trousers:[
      ['pants','Fabric',colors], ['pantsPattern','Pattern',fabric], ['cargo','Cargo pockets',trim],
      ['knees','Knee pads',trim], ['cuff','Cuffs',trim], ['tab','Boot tabs',trim]
    ],
    Rifle:[
      ['finish','Finish',colors], ['riflePattern','Pattern',['Solid','Split','Camo','Stripes']],
      ['tape','Grip tape',trim], ['wrap','Stock wrap',trim], ['wear','Condition',['Worn','Factory']]
    ]
  };
  const fields=Object.values(groups).flat();
  const base=Object.fromEntries(fields.map(([key,,options])=>[key,options[0]]));
  Object.assign(base,{detail:'Freckles',hood:'Winter',hoodBase:'Moss',hoodPattern:'Twill',crown:'Ink',seams:'Chalk',
    lining:'Ink',jacket:'Moss',jacketPattern:'Quilted',left:'Chalk',yoke:'Ink',elbows:'Ink',vest:'Charcoal',
    vestPattern:'Twill',straps:'Ink',pouches:'Moss',badge:'Sand',pants:'Chalk',cargo:'Slate',knees:'Copper',
    cuff:'Ink',tab:'Copper',finish:'Copper',tape:'Rust',wrap:'Pine'});
  function encode(values) {
    return '1'+fields.map(([key,,options])=>{
      const index=options.indexOf(values[key]);
      return (index<0 ? options.indexOf(base[key]) : index).toString(16);
    }).join('');
  }
  const fallback=encode(base);
  function validate(code) {
    return typeof code==='string' && code.length===fallback.length && /^1[0-9a-f]+$/.test(code) &&
      fields.every(([, ,options],i)=>parseInt(code[i+1],16)<options.length) ? code : fallback;
  }
  function decode(code) {
    code=validate(code);
    return Object.fromEntries(fields.map(([key,,options],i)=>[key,options[parseInt(code[i+1],16)]]));
  }
  const api={groups,dyes,tones,hair,base,encode,decode,validate};
  if(typeof module!=='undefined' && module.exports) module.exports=api;
  else root.Outfit=api;
})(globalThis);
