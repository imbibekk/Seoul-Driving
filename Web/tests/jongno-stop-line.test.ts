import test from 'node:test';
import assert from 'node:assert/strict';
import {appendJongnoRoad,jongnoCrossings,overlapsJongno} from '../src/jongno-junction';

test('Jongno has one continuous drivable junction, four crossings and an unobstructed western sidewalk',()=>{
 for(let z=388;z<=515;z++)assert.ok(overlapsJongno(20,z),'continuous northbound lane at '+z);
 for(const c of jongnoCrossings)assert.ok(overlapsJongno((c.a[0]+c.b[0])/2,(c.a[1]+c.b[1])/2));
 assert.equal(overlapsJongno(-16,492,1),false);
 assert.equal(overlapsJongno(-12,492,1),true,'grate would project into the approach');
 const out={asphalt:[] as number[],white:[] as number[],yellow:[] as number[],rose:[] as number[]};
 appendJongnoRoad(out,()=>0);
 for(const positions of Object.values(out)){
  assert.ok(positions.length>0 && positions.length%9===0 && positions.every(Number.isFinite));
  for(let i=0;i<positions.length;i+=9){
   const [ax,,az,bx,,bz,cx,,cz]=positions.slice(i,i+9);
   assert.ok((bz-az)*(cx-ax)-(bx-ax)*(cz-az)>0,'upward surface normal');
  }
 }
 for(let i=0;i<out.white.length;i+=3){
  const x=out.white[i],z=out.white[i+2];
  assert.ok(!(x>0&&x<25&&z>402&&z<435),'no white lane dividers in the intersection interior');
 }
});

test('northbound lane guides resume between crossings and keep the zebra stripes clear',()=>{
 const out={asphalt:[] as number[],white:[] as number[],yellow:[] as number[],rose:[] as number[]};
 appendJongnoRoad(out,()=>0);
 for(let i=0;i<out.rose.length;i+=9){
  const zs=[out.rose[i+2],out.rose[i+5],out.rose[i+8]];
  for(const crossing of [jongnoCrossings[0],jongnoCrossings[1]]){
   const low=Math.min(crossing.a[1],crossing.b[1])-crossing.depth/2;
   const high=Math.max(crossing.a[1],crossing.b[1])+crossing.depth/2;
   assert.ok(Math.max(...zs)<low||Math.min(...zs)>high);
  }
 }
 const across=out.rose.filter((_,i)=>i%3===2&&out.rose[i]>401&&out.rose[i]<436.5);
 assert.ok(across.length>=18,'three through lanes carry guidance across the junction');
});
