import test from 'node:test';
import assert from 'node:assert/strict';
import {InstancedBufferAttribute,InstancedMesh,Matrix4,PlaneGeometry} from 'three';
import {addTaxiDisplay,addTaxiLamp,taxiStatus} from '../src/taxi-lamp';
import {plateGroups} from '../src/traffic-plates';

test('taxi displays and roof lamps follow service state when render slots move',()=>{
 const batch=(name:string)=>{
  const geometry=new PlaneGeometry(1,1);
  geometry.setAttribute('distant',new InstancedBufferAttribute(new Float32Array(3),1));
  geometry.setAttribute(name,new InstancedBufferAttribute(new Float32Array(3),1));
  return new InstancedMesh(geometry,undefined,3);
 };
 const roof=batch('available'),display=batch('reserved');
 for(const ids of [[2,8,14],[14,2,8]]){
  roof.count=display.count=0;
  for(const id of ids){
   const pose=new Matrix4().makeTranslation(id,0,0);
   addTaxiLamp(roof,pose,id);addTaxiDisplay(display,pose,id);
  }
  for(let i=0;i<ids.length;i++)assert.equal(roof.geometry.getAttribute('available').getX(i),Number(ids[i]===2));
  assert.equal(display.count,2);
  for(let i=0;i<display.count;i++){
   const mat=new Matrix4();display.getMatrixAt(i,mat);
   assert.equal(display.geometry.getAttribute('reserved').getX(i),Number(mat.elements[12]===8));
  }
 }
 assert.equal(taxiStatus(14),'occupied');
});

test('moving fleet plates retain a four-digit serial and distinct private and Seoul commercial prefixes',()=>{
 const ids=Array.from({length:200},(_,i)=>i).concat(Array.from({length:140},(_,i)=>5000+i));
 const serials=new Set<number>();
 for(const id of ids){
  const [local,a,b]=plateGroups(id,true),[privateClass,c,d]=plateGroups(id,false);
  assert.ok(local>=108&&local<116&&privateClass>=100&&privateClass<108);
  assert.deepEqual([c,d],[a,b]);assert.ok(a>=10&&a<100&&b>=0&&b<100);
  serials.add(100*a+b);
 }
 assert.equal(serials.size,ids.length);
});
