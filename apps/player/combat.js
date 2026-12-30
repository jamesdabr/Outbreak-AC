// Only public combat events reach the feed. Squad numbers come from the
// round roster. No locations, life counts or opponent health are displayed.
const BlackwoodCombat = (() => {
  const teams=['Red','Blue','Green','Gold'];
  const levels=['Unknown','Suspicious','Hostile','Ruthless'];
  const infected=['Walker','Stalker','Screamer','Brute','Apex','Crawler'];

  // Only weapon IDs present in the Solo loadout carry a silhouette.
  const icons={
    0:['Knife','M1 9h10V7h2l18-4-5 6-13 2v2h-2v-2H1z'],
    1:['Pistol','M7 3h19v5H15l-2 7H7l2-7H7z'],
    3:['Shotgun','M1 7h6l3-2h21v2H20v1h7v2H14l-3-1-2 5H6l1-4-6 2z'],
    5:['Sniper','M1 7h10V5H9V2h10v3h-3v2h15v2H18v3h-4V9h-3l-2 5H6l1-4-6 2z'],
    6:['Rifle','M1 6h5l3 1V5h12v2h10v2H20l2 5-4 1-2-5h-4l-2 5H7l1-5-7 2z'],
    7:['Grenade','M13 1h6l4 5-2 1-3-4v2a5.5 5.5 0 1 1-5 0z']
  };
  function create(feed,marker,board,radio) {
    const roster=new Map(), names=new Map();
    const rows=teams.map(team=>{
      const row=document.createElement('div');
      row.textContent=team+' · Unknown';
      board.append(row);
      return row;
    });
    let markerTimer;
    function update(state) {
      for(const p of state.players) {
        roster.set(p.id,p.team);
        if(p.name)names.set(p.id,p.name);
      }
      board.hidden=!!state.rogues;
    }
    function label(text,team) {
      const span=document.createElement('span');
      span.textContent=text;
      if(team!==undefined) span.dataset.team=team>=4?'rogue':team;
      return span;
    }
    function name(id) {
      const team=roster.get(id);
      return label(id===0?'You':names.get(id)||(team>=4?'Rogue':teams[team]||'CPU')+' '+String(id).padStart(2,'0'),team);
    }
    function cause(id,detail) {
      if(id<0) return [infected[-detail-1]||'Infected'];
      const parts=[name(id)];
      if(icons[detail]) {
        const [title,path]=icons[detail], icon=label('');
        icon.innerHTML='<svg viewBox="0 0 32 16" role="img" aria-label="'+title+'"><path d="'+path+'"/></svg>';
        parts.push(icon);
      }
      return parts;
    }
    function post(parts,level=0) {
      const row=document.createElement('div');
      parts.forEach((part,i)=>{
        if(i) row.append(' ');
        row.append(part);
      });
      row.dataset.level=level;
      if(feed.childElementCount>=5) feed.firstChild.remove();
      feed.append(row);
      setTimeout(()=>row.remove(),8000);
    }
    function event(time,kind,actor,target,value,detail) {
      if(kind==='confirm' && actor===0) {
        marker.classList.toggle('head',!!value);
        marker.hidden=false;
        clearTimeout(markerTimer);
        markerTimer=setTimeout(()=>marker.hidden=true,value?240:150);
      } else if(['pact','pactEnd','pactBroken'].includes(kind)) {
        roster.set(actor,value);
        roster.set(target,detail);
        if(actor===0 || target===0) {
          const other=name(actor===0?target:actor);
          if(kind==='pact') post(['Pact formed /',other]);
          else if(kind==='pactBroken') post([name(actor),'broke the pact / friendly fire'],3);
          else post(['Pact ended /',other]);
        }
      } else if(kind==='betrayal') {
        if(actor===0) {
          post(['Final warning / teammate killed'],3);
          radio.betrayal();
        }
      } else if(kind==='rogue') {
        const former=name(actor);
        roster.set(actor,4+actor);
        post([former,'declared',label('Rogue',4)]);
        radio.rogue();
      } else if(kind==='reputation') {
        rows[actor].dataset.level=value;
        rows[actor].textContent=teams[actor]+' · '+levels[value];
        post([label(teams[actor],actor),'squad /',levels[value]],value);
        if(value>=2 && actor!==roster.get(0)) radio.warn(teams[actor],time);
      } else if(kind==='down' || kind==='death') {
        if(kind==='death' && detail===-12) return; // The down already appeared in the feed.
        if(kind==='down' && actor===0 && target!==actor && roster.has(0) && roster.get(0)===roster.get(target))
          post(['Friendly fire /',name(target),'down'],3);
        else if(kind==='death' && (detail===-10 || detail===-11))
          post([name(target),detail===-10?'bled out':'was lost']);
        else if(actor===target) post([name(target),kind==='down'?'went down':'died']);
        else post([...cause(actor,detail),kind==='down'?'downed':'killed',name(target)]);
      } else if(kind==='zombieKill' && detail>0 && detail<=4) {
        post([name(actor),'killed the',infected[detail]],detail===4?2:0);
      } else if(kind==='wipe') {
        post([label(teams[value],value),'squad eliminated']);
      } else if(kind==='revive' && roster.has(0) && roster.get(target)===roster.get(0)) {
        post([name(actor),'revived',name(target)]);
      }
    }
    return {update,event};
  }
  return {create};
})();
if(typeof module==='object' && module.exports) module.exports=BlackwoodCombat;
