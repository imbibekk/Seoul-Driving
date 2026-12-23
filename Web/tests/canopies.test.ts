import test from 'node:test';
import assert from 'node:assert/strict';
import {readFileSync} from 'node:fs';
import {gunzipSync} from 'node:zlib';
import * as T from 'three';
import {Batch} from '../src/city.ts';
import {isOpenRoof,openRoof,spans,onCarriageway,waysAt} from '../src/canopies.ts';
import {unpackTile} from '../src/city-pack.ts';
const tile=(k:string)=>unpackTile(gunzipSync(readFileSync(new URL(`../public/data/city/${k}.bin`,import.meta.url)))) as any;
const bounds=(b:Batch)=>{const g=new T.Group();b.flush(g);return g.children as T.Mesh<T.BufferGeometry,T.MeshStandardMaterial>[];};
test('spans look straight across an outline whichever way it was drawn',()=>{
 const r=[[0,0],[20,0],[20,10],[0,10]];for(const ring of [r,[...r].reverse()])for(const s of spans(ring,5))assert.ok(Math.abs(s.across-(s.nx?20:10))<1e-6);
});
test('the noise tunnel over Dongbu Expressway keeps every lane free up to seven metres',()=>{
 const d=tile('6_-12'),b=d.buildings.find((x:any)=>x.id==='w1383689884-0');assert.ok(isOpenRoof(b));const batch=new Batch();openRoof(batch,b,d.roads,()=>0);const ways=waysAt(b.ring,d.roads);let low=0,verts=0;
 for(const m of bounds(batch)){const p=m.geometry.getAttribute('position');verts+=p.count;for(let i=0;i<p.count;i++){assert.ok(Number.isFinite(p.getX(i)+p.getY(i)+p.getZ(i)));if(p.getY(i)<6&&onCarriageway(p.getX(i),p.getZ(i),ways,0))low++;}}
 assert.equal(low,0);
 for(const k of ['6_-12','16_8','-8_13','3_0','-2_-1','8_3']){const t=tile(k),all=new Batch();for(const x of t.buildings)if(isOpenRoof(x)&&x.ring.length>2)openRoof(all,x,t.roads,()=>0);for(const m of bounds(all)){const n=m.geometry.getAttribute('normal');for(let i=0;i<n.count;i++)assert.ok(Math.hypot(n.getX(i),n.getY(i),n.getZ(i))>.9,`${k} ${m.material.color.getHexString()}`);}}assert.ok(verts>1000&&verts<60000,String(verts));
});
