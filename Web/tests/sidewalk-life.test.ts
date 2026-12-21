import assert from 'node:assert/strict';
import {readFileSync} from 'node:fs';
import test from 'node:test';
import {footstep,turningStep} from '../src/commuters';
import {commuterLook,outfitIndex,commuterFace} from '../src/commuter-look';
import {Scene,InstancedMesh} from 'three';
import {worldColliders} from '../src/world';
import {sidewalkWalks,walkerPose,plantingBeds,braced,SidewalkPeople} from '../src/sidewalk-life';
import {blocked} from '../src/simulation';
import {onSajikRoad} from '../src/sajik-junction';
import {heritageCourt} from '../src/uijeongbu';
import {overlapsJongno} from '../src/jongno-junction';
import {RoadIndex,projectToRoad} from '../src/road-index';
import type {MapData} from '../src/city';
import type {TreeInstance} from '../src/trees';

const data:MapData=JSON.parse(readFileSync(new URL('../public/data/gwanghwamun.json',import.meta.url),'utf8'));
const obs=worldColliders(data),roads=new RoadIndex(data.roads,0,260,440);
const sites:TreeInstance[]=['-1_0','0_0'].flatMap(k=>JSON.parse(readFileSync(new URL('../public/data/seoul/'+k+'.json',import.meta.url),'utf8')).streetTrees)
 .map(([x,z,species]:number[])=>({x,z,species,y:.3,pit:1,height:8,radius:3}));
test('Jongno pedestrians have a continuous clear path through both phases of the gait',()=>{
 const routes=sidewalkWalks(data.roads,obs,sites);
 assert.ok(routes.some(w=>w.surveyed));assert.ok(routes.some(w=>!w.surveyed));
 for(const w of routes){
  for(let i=0;i<=100;i++){
   const t=i/100,x=w.a.x+(w.b.x-w.a.x)*t,z=w.a.z+(w.b.z-w.a.z)*t;
   assert.ok(!overlapsJongno(x,z,.31)&&!blocked({x,z},.31,obs));
   assert.ok(roads.near(x,z).every(s=>projectToRoad(x,z,s).distance>=s.road.width/2+.31));
   assert.ok(!sites.some(v=>Math.hypot(v.x-x,v.z-z)<1.05));
  }
  for(const t of [0,1.7,11,47,250]){
   const p=walkerPose(w,t);
   assert.ok(Math.hypot(p.x-w.a.x,p.z-w.a.z)<=w.length+.0001&&Math.abs(p.stride)<=1);
  }
 }
});
test('visitors can use both heritage sites with clearance from the Sajik carriageway',()=>{
 const routes=sidewalkWalks(data.roads,obs,sites);
 for(const site of ['terrace','court'] as const){
  const walks=routes.filter(w=>w.site===site);
  assert.ok(walks.length>0,site);
  for(const w of walks)for(let i=0;i<=Math.ceil(w.length);i++){
   const t=i/Math.ceil(w.length),x=w.a.x+(w.b.x-w.a.x)*t,z=w.a.z+(w.b.z-w.a.z)*t;
   assert.ok(!onSajikRoad(x,z,.3));
   if(site==='court')assert.ok(blocked({x,z},0,[heritageCourt]));
  }
 }
 for(const [i,a] of heritageCourt.ring.entries()){
  const b=heritageCourt.ring[(i+1)%heritageCourt.ring.length];
  for(let j=0;j<=50;j++)assert.ok(!onSajikRoad(a.x+(b.x-a.x)*j/50,a.z+(b.z-a.z)*j/50));
 }
});
test('Jongno planting is confined to the photo row and shrub beds are clear of roads and mapped buildings',()=>{
 assert.ok(sites.filter(braced).length>=4);
 for(const t of sites.filter(braced))assert.ok(t.species===2&&t.x<0&&t.pit);
 for(const b of plantingBeds)for(const side of [-.6,.6])for(const dz of [-b.length/2,0,b.length/2]){
  const x=b.x+side,z=b.z+dz;assert.ok(!blocked({x,z},.3,obs));
  assert.ok(roads.near(x,z).every(s=>projectToRoad(x,z,s).distance>s.road.width/2+.3));
 }
});
test('people advance in play, hold position when paused, and fit the instance buffers at capacity',()=>{
 const group=new SidewalkPeople(new Scene()),routes=Array.from({length:40},(_,i)=>({a:{x:i,z:0},b:{x:i,z:12},length:12,seed:i,surveyed:false}));
 group.set(routes);const draw=(dt:number)=>group.update(dt,{x:0,z:0},()=>0,true,()=>.337);draw(0);
 const body=group.group.children[0] as InstancedMesh;assert.equal(body.count,32);
 const sample=()=>Array.from(body.instanceMatrix.array.slice(0,32*16));
 const before=sample();draw(0);assert.deepEqual(sample(),before);draw(.8);assert.notDeepEqual(sample(),before);
 for(const obj of group.group.children){const m=obj as InstancedMesh;assert.ok(m.count<=m.instanceMatrix.count);}
});

test('rain covers are created on demand and disappear when the weather clears',()=>{
 const people=new SidewalkPeople(new Scene());
 people.set(Array.from({length:8},(_,i)=>({a:{x:i,z:0},b:{x:i,z:15},length:15,seed:i,surveyed:false})));
 const weather=(rain:boolean)=>people.update(0,{x:0,z:0},()=>0,true,()=>.337,[],rain);
 weather(false);assert.equal(people.group.getObjectByName('Rain umbrellas'),undefined);
 weather(true);
 const covers=people.group.getObjectByName('Rain umbrellas')!;
 const fabric=covers.getObjectByName('Fabric umbrellas') as InstancedMesh;
 const clear=covers.getObjectByName('Clear umbrellas') as InstancedMesh;
 assert.ok(covers.visible&&fabric.count>0&&clear.count>0);
 assert.equal((people.group.children[0] as InstancedMesh).count,8);
 assert.equal(fabric.count+clear.count,6);
 weather(false);assert.equal(covers.visible,false);assert.equal(fabric.count+clear.count,0);
});

test('each planted shoe stays at the same world position while its partner returns through the air',()=>{
 for(const side of [-1,1]){
  const start=side<0?.64:0;
  const sole=footstep(start,side).z-start;
  for(let i=1;i<=63;i++){
   const distance=start+i/100,stance=footstep(distance,side);
   assert.ok(Math.abs(stance.z-distance-sole)<1e-7);
   assert.equal(stance.lift,0);assert.equal(stance.pitch,0);
   assert.ok(footstep(distance,-side).lift>0);
  }
  for(const edge of [start+.64,start+1.28]){
   const lead=footstep(edge-1e-5,side),trail=footstep(edge+1e-5,side);
   assert.ok(Math.abs(lead.z-trail.z)<.0001&&lead.lift+trail.lift<.0001);
  }
 }
});

test('the supporting foot holds its world heading throughout each turning step',()=>{
 for(const sign of [-1,1])for(let beat=0;beat<6;beat++){
  const stance=beat%2===0?1:-1,headings=[];
  for(let frame=0;frame<=25;frame++){
   const t=(beat+frame/25)/6,p=turningStep(t,stance,sign);
   const pelvis=t*t*(3-2*t)*sign*Math.PI;
   headings.push(pelvis+p.yaw);assert.equal(p.lift,0);
  }
  assert.ok(Math.max(...headings)-Math.min(...headings)<1e-8);
 }
});
test('passengers keep distinct outfit combinations across detailed and distant views',()=>{
 const ids=Array.from({length:8},(_,i)=>4457+i*13);
 const keys=ids.map(id=>{const {top,trouser,shoe}=commuterLook(id);return [outfitIndex(id),commuterFace(id),top,trouser,shoe].join('/');});
 assert.equal(new Set(keys).size,8);
 for(const id of ids){assert.equal(commuterLook(id),commuterLook(id));assert.ok(commuterFace(id)>=0&&commuterFace(id)<4);}
});
