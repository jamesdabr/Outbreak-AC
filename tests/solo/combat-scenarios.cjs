const assert=require('node:assert/strict');
const {create}=require('../../apps/player/combat.js');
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
const c=create(feed,marker,board,{warn:team=>warnings.push(team),betrayal:()=>warnings.push('warning'),rogue:()=>warnings.push('rogue')});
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
c.event(13,'down',0,4,3,6);
assert.match(lines()[0],/Friendly fire/);
c.event(14,'betrayal',4,8,1,0);
assert.equal(lines().length,1);
c.event(15,'betrayal',0,4,1,0);
c.event(16,'rogue',0,8,2,0);
assert.deepEqual(warnings,['Gold','warning','rogue']);
assert.match(lines()[2],/declared Rogue/);
c.event(17,'revive',4,8,40,2);
assert.equal(lines().length,3);
c.event(18,'rogue',1,5,2,1);
c.event(19,'down',1,0,1,6);
assert.equal(lines()[4],'Rogue 01 downed You');
assert.equal(feed.children[4].firstChild.dataset.team,'rogue');
c.event(20,'down',3,1,-2,3);
assert.match(feed.children[4].children[2].innerHTML,/Shotgun/);
console.log('Confirmed hit markers, combat feed, reputation and radio selection passed.');

c.update({rogues:true,players:[0,1,31].map(id=>({id,team:id+4}))});
assert.equal(board.hidden,true);
c.event(21,'pact',0,31,4,4);
assert.match(lines()[4],/Pact formed .*Rogue 31/);
c.event(22,'revive',31,0,40,0);
assert.equal(lines()[4],'Rogue 31 revived You');
c.event(23,'pactBroken',0,31,4,35);
assert.match(lines()[4],/broke the pact/);
const afterSplit=lines();
c.event(24,'revive',31,1,40,0);
c.event(25,'death',1,31,-2,-12);
assert.deepEqual(lines(),afterSplit);
