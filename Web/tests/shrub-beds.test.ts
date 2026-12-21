import {test} from 'node:test';
import assert from 'node:assert/strict';
import {Batch,shrubBeds} from '../src/city';
test('small mapped gardens get boxwood edging and azalea mounds; lawns and large parks do not',()=>{
 const bed={kind:'garden',ring:[[0,0],[12,0],[12,8],[0,8]] as [number,number][]};
 const count=(areas:any[])=>{const b=new Batch() as any;let n=0;const add=b.add.bind(b);b.add=(g:any,m:any)=>{n++;return add(g,m);};shrubBeds(b,areas,()=>0);return n;};
 assert.ok(count([bed])>30);assert.equal(count([{...bed,kind:'grass'}]),0);
 assert.equal(count([{kind:'garden',ring:[[0,0],[100,0],[100,100],[0,100]]}]),0,'large gardens are parks, not beds');
 assert.ok(count(Array.from({length:200},()=>bed))<=1400,'capped per tile');
});
