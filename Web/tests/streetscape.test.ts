import {test} from 'node:test';
import assert from 'node:assert/strict';
import {walkSegments} from '../src/streetscape';
import {roadGeometry} from '../src/roads';
import {inside} from '../src/simulation';
import type {Road,Building} from '../src/city';
const road:Road={id:1,name:'test',kind:'primary',width:12,points:[[-40,0],[40,0]],oneway:false};
test('raised sidewalks leave crossing carriageways open and do not enter buildings',()=>{
 const cross={...road,id:2,points:[[0,-40],[0,40]]};
 const building:Building={id:1,name:'',en:'',height:12,heightKnown:true,palace:false,type:'commercial',ring:[[15,7],[30,7],[30,20],[15,20]]};
 const pieces=walkSegments([road,cross],[building],0,0);
 assert.ok(pieces.length>20);
 for(const s of pieces)for(const t of [0,.5,1])for(const offset of [0,s.width/2,s.width]){
  const x=s.ax+(s.bx-s.ax)*t+s.nx*offset,z=s.az+(s.bz-s.az)*t+s.nz*offset;
  assert.ok(!(Math.abs(x)<6&&Math.abs(z)<40),'no paving blocks the perpendicular road');
  assert.ok(!(Math.abs(z)<6&&Math.abs(x)<40),'no paving enters the main road');
  assert.ok(!inside({x,z},building.ring.map(p=>({x:p[0],z:p[1]}))),'no paving enters a footprint');
 }
});
test('sidewalk detail stays local and excludes motorways and bridges',()=>{
 assert.equal(walkSegments([{...road,kind:'motorway'}],[],0,0).length,0);
 assert.equal(walkSegments([{...road,bridge:true} as Road],[],0,0).length,0);
 assert.equal(walkSegments([road],[],3000,3000).length,0);
 const once=walkSegments([road],[],0,0);assert.equal(walkSegments([road,road],[],0,0).length,once.length);
});
test('wide hillside road ribbons keep their height above folded terrain across their whole width',()=>{
 const h=(x:number,z:number)=>Math.abs(z)*.18+x*.08;
 const positions=roadGeometry([{...road,width:30}],h).asphalt;
 for(let i=0;i<positions.length;i+=9){const a=positions.slice(i,i+3),b=positions.slice(i+3,i+6),c=positions.slice(i+6,i+9);// Large triangles are fine as long as every point inside them keeps its exact height above the ground.
  for(const [u,v,w] of [[1/3,1/3,1/3],[.8,.1,.1],[.1,.8,.1],[.1,.1,.8],[.5,.5,0],[0,.5,.5],[.5,0,.5]]){const x=a[0]*u+b[0]*v+c[0]*w,z=a[2]*u+b[2]*v+c[2]*w,y=a[1]*u+b[1]*v+c[1]*w;assert.ok(Math.abs(y-h(x,z)-.19)<1e-6,'ribbon follows folded terrain everywhere');}}
});
test('utility poles stand on one side of narrow lanes at ~30 m spacing, never on arterials',async()=>{
 const T=await import('three');const {utilityPoles}=await import('../src/street-details');const {Batch}=await import('../src/city');const {RoadIndex}=await import('../src/road-index');
 const lane={id:7,name:'',kind:'residential',width:6,oneway:false,points:[[0,0],[40,0],[41,0],[42,0],[43,0],[200,0]]} as const;
 const artery={id:8,name:'',kind:'primary',width:20,oneway:false,points:[[0,100],[200,100]]} as const;
 const roads=[lane,artery] as any[],batch=new Batch(),wires=utilityPoles(batch,roads,new RoadIndex(roads,100,0),100,0,()=>0);
 const group=new T.Group();batch.flush(group);const poles=group.children.length;assert.ok(poles>0);
 // Concrete material bucket holds one cylinder per pole; count poles from its vertex count (CylinderGeometry 10 radial).
 const concrete=group.children.find(o=>((o as any).material.color.getHexString())==='a3a29b') as any;const per=new T.CylinderGeometry(.11,.17,10,10).toNonIndexed().getAttribute('position').count;
 const n=concrete.geometry.getAttribute('position').count/per;assert.ok(n>=5&&n<=8,`${n} poles on a 200 m lane`);
 assert.ok(wires.length>0&&wires.every(Number.isFinite));
 for(let i=0;i<wires.length;i+=3)assert.ok(wires[i+2]<60,'no wires along the arterial');
});
test('apartment-complex service drives have buried cables: no utility poles',async()=>{
 const {utilityPoles}=await import('../src/street-details');const {Batch}=await import('../src/city');const {RoadIndex}=await import('../src/road-index');
 const drive=[{id:9,name:'',kind:'service',width:6,oneway:false,points:[[0,0],[200,0]]}] as any[];
 assert.equal(utilityPoles(new Batch(),drive,new RoadIndex(drive,100,0),100,0,()=>0).length,0);
});
test('cars park along one kerb of villa lanes, never on arterials or near the ends of a way',async()=>{
 const {parkingSpots}=await import('../src/parked-cars');
 const lane={id:7,name:'',kind:'residential',width:6,oneway:false,points:[[0,0],[200,0]]},artery={id:8,name:'',kind:'primary',width:20,oneway:false,points:[[0,50],[200,50]]};
 const spots=parkingSpots([lane,artery] as any,100,0);
 assert.ok(spots.length>=6&&spots.length<=20,String(spots.length));
 assert.ok(spots.every(s=>Math.abs(s.z)>1.5&&Math.abs(s.z)<2.5&&Math.sign(s.z)===Math.sign(spots[0].z)),'one kerb, inside the lane');
 assert.ok(spots.every(s=>s.x>=12&&s.x<=188));
});
