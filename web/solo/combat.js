// Only public combat events reach the feed. Squad numbers come from the
// round roster. No locations, life counts or opponent health are displayed.
const BlackwoodCombat = (() => {
  const teams=['Red','Blue','Green','Gold'];
  const levels=['Unknown','Suspicious','Hostile','Ruthless'];
  const infected=['Walker','Stalker','Screamer','Brute','Apex'];

  function create(feed,marker,board,radio) {
    const roster=new Map();
    const rows=teams.map(team=>{
      const row=document.createElement('div');
      row.textContent=team+' · Unknown';
      board.append(row);
      return row;
    });
    let markerTimer;
    function update(state) {
      for(const p of state.players) roster.set(p.id,p.team);
      board.hidden=false;
    }
    function name(id) {
      if(id===0) return 'You';
      return (teams[roster.get(id)]||'CPU')+' '+String(id).padStart(2,'0');
    }
    function post(text,level=0) {
      const row=document.createElement('div');
      row.textContent=text;
      row.dataset.level=level;
      if(feed.childElementCount>=3) feed.firstChild.remove();
      feed.append(row);
      setTimeout(()=>row.remove(),4800);
    }
    function event(time,kind,actor,target,value,detail) {
      if(kind==='confirm' && actor===0) {
        marker.classList.toggle('head',!!value);
        marker.hidden=false;
        clearTimeout(markerTimer);
        markerTimer=setTimeout(()=>marker.hidden=true,value?240:150);
      } else if(kind==='reputation') {
        rows[actor].dataset.level=value;
        rows[actor].textContent=teams[actor]+' · '+levels[value];
        post(teams[actor]+' squad  /  '+levels[value],value);
        if(value>=2 && actor!==roster.get(0)) radio.warn(teams[actor],time);
      } else if(kind==='down' && actor>=0 && actor!==target) {
        post(name(actor)+' downed '+name(target));
      } else if(kind==='death') {
        if(detail===-10 || detail===-11) post(name(target)+(detail===-10?' bled out':' was lost'));
        else if(actor===target) post(name(target)+' died');
        else post((actor<0 ? infected[-detail-1]||'Infected' : name(actor))+' killed '+name(target));
      } else if(kind==='zombieKill' && detail===4) post(name(actor)+' killed the Apex',2);
    }
    return {update,event};
  }
  return {create};
})();
if(typeof module==='object' && module.exports) module.exports=BlackwoodCombat;
