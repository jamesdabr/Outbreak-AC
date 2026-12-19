const assert=require('node:assert/strict');
const {create}=require('./combat.js');
const timers=new Map(), warnings=[];
global.setTimeout=(fn,ms)=>{timers.set(fn,ms);return fn;};
global.clearTimeout=fn=>timers.delete(fn);
function element() {
  return {children:[],dataset:{},classList:{toggle(k,v){this[k]=v;}},
    get childElementCount(){return this.children.length;},
    get firstChild(){return this.children[0];},
    append(child){this.children.push(child);child.remove=()=>{this.children=this.children.filter(c=>c!==child);};}};
}
global.document={createElement:element};
const feed=element(),board=element(),marker=element();
const c=create(feed,marker,board,{warn:team=>warnings.push(team)});
c.update({players:[0,1,2,3].map(id=>({id,team:id}))});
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
assert.deepEqual(feed.children.map(c=>c.textContent),['Gold 03 downed Blue 01','Walker killed Blue 01','You killed the Apex']);
for(const f of timers.keys()) f();
assert.equal(feed.childElementCount,0);
assert(marker.hidden);
console.log('Confirmed hit markers, combat feed, reputation and radio selection passed.');
