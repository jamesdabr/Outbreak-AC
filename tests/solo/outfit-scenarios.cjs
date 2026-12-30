'use strict';
const assert=require('node:assert/strict');
const Outfit=require('../../apps/player/outfit.js');

const fields=Object.values(Outfit.groups).flat(), fallback=Outfit.encode(Outfit.base);
assert.equal(fallback,'1000001251140152401111160530381870970','version 1 field order changed');
assert.equal(fallback.length,fields.length+1);
assert.deepEqual(Outfit.decode(),Outfit.base);
for(const [i,[key,,options]] of fields.entries()){
  assert.ok(options.length<=16);
  for(const choice of options){
    const outfit={...Outfit.base,[key]:choice};
    const code=Outfit.encode(outfit);
    assert.deepEqual(Outfit.decode(code),outfit);
    assert.equal(code.slice(0,i+1)+code.slice(i+2),fallback.slice(0,i+1)+fallback.slice(i+2));
  }
  if(options.length<16){
    const invalid=fallback.slice(0,i+1)+options.length.toString(16)+fallback.slice(i+2);
    assert.equal(Outfit.validate(invalid),fallback);
  }
}
for(const code of [null,[],{},false,'','2'+fallback.slice(1),fallback+'f',fallback.slice(1),
                   '1'+'f'.repeat(fields.length),'1'+'.'.repeat(fields.length),'https://example.invalid/file']){
  assert.equal(Outfit.validate(code),fallback);
}
console.log('PASS all outfit fields, version 1 compatibility and invalid outfit fallback');
