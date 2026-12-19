const assert=require('node:assert/strict');
const {create}=require('./combat.js');
const timers=new Map(), warnings=[];
global.setTimeout=(fn,ms)=>{timers.set(fn,ms);return fn;};
global.clearTimeout=fn=>timers.delete(fn);
function element() {
  return {children:[],dataset:{},classList:{toggle(k,v){this[k]=v;}},
    get childElementCount(){return this.children.length;},
    get firstChild(){return this.children[0];},
    get textContent(){return this.text??this.children.map(c=>c.textContent).join('');},
    set textContent(value){this.text=value;},
    append(child){if(typeof child==='string')child={textContent:child};this.children.push(child);child.remove=()=>{this.children=this.children.filter(c=>c!==child);};}};
}
global.document={createElement:element};
const feed=element(),board=element(),marker=element();
const c=create(feed,marker,board,{warn:team=>warnings.push(team)});
c.update({players:[0,1,2,3,4,8].map(id=>({id,team:id%4}))});
c.event(0,'zombieKill',0,-1,18,0);
c.event(0,'damage',0,1,18,1);
assert.equal(feed.childElementCount,0);
c.event(0,'confirm',0,-1,1,1);
assert.equal(marker.hidden,false);
assert.equal(marker.classList.head,true);
c.event(1,'confirm',0,-1,0,1);
assert.equal(marker.classList.head,false);
c.event(2,'reputation',3,0,1,0);
c.event(3,'reputation',3,0,2,0);
c.event(4,'reputation',0,1,2,0);
assert.deepEqual(warnings,['Gold']);
assert.equal(board.children[3].textContent,'Gold · Hostile');
c.event(5,'down',3,1,3,6);
c.event(6,'death',-1,1,2,-1);
c.event(7,'zombieKill',0,-97,18,4);
const lines=()=>feed.children.map(c=>c.textContent.replace(/ +/g,' '));
assert.deepEqual(lines(),['Gold squad / Hostile','Red squad / Hostile','Gold 03 downed Blue 01','Walker killed Blue 01','You killed the Apex']);
assert.match(feed.children[2].children[2].innerHTML,/Rifle/);
assert.equal(feed.children[2].firstChild.dataset.team,3);
c.event(8,'revive',1,1,50,2);
assert.equal(lines()[0],'Gold squad / Hostile');
c.event(9,'revive',4,8,50,2);
c.event(10,'wipe',-1,-1,3,0);
for(const species of [1,2,3]) c.event(11,'zombieKill',0,-99,30,species);
assert.deepEqual(lines(),['Red 04 revived Red 08','Gold squad eliminated','You killed the Stalker','You killed the Screamer','You killed the Brute']);
c.event(12,'down',-1,0,3,-4);
assert.equal(lines()[4],'Brute downed You');
const expiries=[...timers].filter(([,ms])=>ms===8000);
assert.equal(expiries.length,12);
expiries[0][0]();
assert.equal(feed.childElementCount,5);
expiries[7][0]();
assert.equal(feed.childElementCount,4);
for(const f of timers.keys()) f();
assert.equal(feed.childElementCount,0);
assert(marker.hidden);
console.log('Confirmed hit markers, combat feed, reputation and radio selection passed.');
