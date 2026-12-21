import test from 'node:test';
import assert from 'node:assert/strict';
import {Box3,Raycaster,Vector3} from 'three';
import {seoulBus} from '../src/seoul-bus';
import {mergeTreeLocations,type TreeInstance} from '../src/trees';
test('low-floor bus touches the road and fits the traffic collision envelope',()=>{
 const bus=seoulBus('#2b6fc9'),bounds=new Box3().setFromObject(bus);
 assert.ok(Math.abs(bounds.min.y)<.001);
 assert.ok(bounds.min.z>=-5.15&&bounds.max.z<=5.15&&bounds.max.z>5);
 assert.ok(bounds.max.x<1.55&&bounds.min.x> -1.55&&bounds.max.y>3);
 assert.equal(bus.children.length,4,'coachwork, window trim, windshield and lamp reflectors each use one batch');
});
test('an oncoming driver can see through the bus windshield to the cab',()=>{
 for(const workingDoors of [false,true]){
  const bus=seoulBus('#275e94',workingDoors);bus.updateMatrixWorld(true);
  const ray=new Raycaster(new Vector3(-.57,1.99,-6),new Vector3(0,0,1));
  const hits=ray.intersectObject(bus,true);
  assert.ok(hits.length>=2);
  const pane=hits[0].object as import('three').Mesh;
  const material=pane.material as import('three').MeshPhysicalMaterial;
  assert.ok(material.transparent&&!material.depthWrite&&material.opacity<.6);
  assert.ok(hits[1].point.z> -4.3&&hits[1].point.z< -4.0,'driver is visible behind the pane');
 }
});
test('one planting pit survives overlapping tile records in either arrival order',()=>{
 const tree=(x:number,pit:number):TreeInstance=>({x,y:0,z:0,pit,species:0,height:8,radius:3});
 const mapped=[tree(31.9,1),tree(32.7,1),tree(33,0),tree(39,1),tree(45,0),tree(45.9,0)];
 for(const order of [mapped,[...mapped].reverse()]){
  assert.deepEqual(mergeTreeLocations([],order).map(t=>t.x).sort((a,b)=>a-b),[31.9,39,45,45.9]);
  assert.ok(mergeTreeLocations([tree(32.2,1)],order).every(t=>t.x===32.2||t.x>=39));
 }
});

import {inSejongJoin} from '../src/jongno-junction';
test('the aerial shows a continuous road between the carriageways north of Jongno',()=>{
 for(const [x,z] of [[17,143],[20.5,263],[18,350],[15.9,382]])assert.ok(inSejongJoin(x,z));
 assert.equal(inSejongJoin(36,350),false,'outside sidewalk remains');
 assert.equal(inSejongJoin(17,80),false,'repair is limited to the checked stretch');
});

import {distantSedan} from '../src/ambient-traffic';
test('distant traffic has an upward-facing painted roof and a sloping windscreen',()=>{
 const g=distantSedan(),p=g.getAttribute('position'),n=g.getAttribute('normal');
 let roof=false,windshield=false;
 for(let i=0;i<p.count;i++){
  if(p.getY(i)>1.5&&n.getY(i)>.95)roof=true;
  if(p.getY(i)>1.5&&n.getY(i)>.35&&n.getZ(i)<-.35)windshield=true;
 }
 assert.ok(roof&&windshield);
});

import {roadGeometry} from '../src/roads';
test('streamed lane paint yields to the traced Jongno stop line and centre divider',()=>{
 const way={id:1,name:'세종대로',kind:'primary',width:9.6,oneway:true,points:[[22.1,391],[22.9,380]]};
 const tile=roadGeometry([way],()=>0);
 assert.ok(tile.asphalt.length>0);
 assert.equal(tile.yellow.length,0);
 const pilot=roadGeometry([way],()=>0,false,true);
 assert.ok(pilot.yellow.length>0);
});

test('pilot bus opens on the kerb side and returns every door to its closed position',()=>{
 const bus=seoulBus('#275e94',true);
 const doors=bus.children.filter(p=>p.name.startsWith('Bus ')&&p.name.endsWith('door'));
 assert.equal(doors.length,4);const closed=doors.map(p=>p.position.clone());
 bus.userData.setDoors(1);assert.ok(doors.every(p=>p.position.x>0));
 assert.ok(doors.every((p,i)=>Math.abs(p.rotation.y)>1||p.position.distanceTo(closed[i])>.4));
 bus.userData.setDoors(0);assert.ok(doors.every((p,i)=>p.rotation.y===0&&p.position.equals(closed[i])));
});

test('both open bus doorways expose the full width of the vestibule',()=>{
 const bus=seoulBus('#275e94',true);
 const cast=(z:number)=>{
  bus.updateMatrixWorld(true);
  const ray=new Raycaster(new Vector3(2,1.86,z),new Vector3(-1,0,0));
  return ray.intersectObject(bus,true)[0].distance;
 };
 const front=-4.135,centre=-.06;
 bus.userData.setDoors(0);
 for(const z of [front+.16,centre+.16])assert.ok(cast(z)<1);
 bus.userData.setDoors(1);
 for(const z of [front+.16,centre+.16])assert.ok(cast(z)>3,'view should reach the opposite wall');
});

test('Sejong-daero lamps and sign supports stay behind the outer road edge through the northbound bend',async()=>{
 const {readFileSync}=await import('node:fs');
 const {boulevardVerge,SEJONG_SIGN_Z}=await import('../src/boulevard-fixtures');
 const {RoadIndex,projectToRoad}=await import('../src/road-index');
 const {overlapsJongno}=await import('../src/jongno-junction');
 const load=(name:string)=>JSON.parse(readFileSync(new URL('../public/data/'+name+'.json',import.meta.url),'utf8'));
 const core=load('gwanghwamun'),tiles=['0_0','-1_0','0_-1','-1_-1'].flatMap(id=>{const tile=load('seoul/'+id);return tile.renderRoads??tile.roads;});
 const roads=[...core.roads,...tiles],verge=boulevardVerge(roads,[]),index=new RoadIndex(roads,0,180,550,true);
 const clear=(x:number,z:number)=>!overlapsJongno(x,z,.15)&&index.near(x,z).every(s=>projectToRoad(x,z,s).distance>s.road.width/2+.15);
 assert.ok(!clear(31,235),'the previous fixed post occupied the road');
 assert.ok((verge(235,1)??0)>31);
 assert.ok(verge(SEJONG_SIGN_Z,1)!>20,'the sign has an eastern support');
 const count=new Map([[-1,0],[1,0]]);
 for(const z of [SEJONG_SIGN_Z,...Array.from({length:16},(_,i)=>-115+i*35)])for(const side of [-1,1]){
  const x=verge(z,side);if(x===undefined)continue;
  assert.ok(clear(x,z),'pole overlaps a mapped travel surface at '+[x,z]);
  count.set(side,count.get(side)!+1);
 }
 assert.ok(count.get(-1)!>=12&&count.get(1)!>=12,'both lamp rows continue along the boulevard');
});

test('nearby and distant bus models share an axle plane on a sloping street',async()=>{
 const {busRoadMatrix,distantBus}=await import('../src/bus-road');
 const {roadSurfaceLift}=await import('../src/jongno-junction');
 const {Matrix4}=await import('three');
 const height=(x:number,z:number)=>.051*x-.028*z,centre={x:300,z:600},yaw=1.17;
 const m=busRoadMatrix(new Matrix4(),centre.x,centre.z,yaw,height);
 for(const localZ of [-2.84,3])for(const x of [-1.09,1.09]){
  const point=new Vector3(x,0,localZ).applyMatrix4(m);
  assert.ok(Math.abs(point.y-height(point.x,point.z)-roadSurfaceLift(point.x,point.z))<.003);
 }
 const proxy=distantBus('#275e94',1);proxy.geometry.computeBoundingBox();
 const box=proxy.geometry.boundingBox!;
 assert.ok(Math.abs(box.min.y)<.001&&box.min.z>=-5.15&&box.max.z<=5.15&&box.max.y>3);
 assert.ok(proxy.geometry.getAttribute('position').count/3<650,'distant fleet avoids rendering seats and cab details');
});

test('bus window openings let a sightline cross the entire cabin at seated eye level',()=>{
 for(const workingDoors of [false,true]){
  const bus=seoulBus('#275e94',workingDoors);bus.updateMatrixWorld(true);
  const visiblePanes=(origin:Vector3,direction:Vector3)=>{
   const hits=new Raycaster(origin,direction).intersectObject(bus,true);
   return hits.filter(hit=>hit.distance<4.5).map(hit=>({
    transparent:((hit.object as import('three').Mesh).material as import('three').Material).transparent,
    x:hit.point.x
   }));
  };
  for(const z of [-1.93,2.23,3.75]){
   const panes=visiblePanes(new Vector3(-2.2,2.22,z),new Vector3(1,0,0));
   assert.ok(panes.some(h=>h.x< -1&&h.transparent));
   assert.ok(panes.some(h=>h.x>1&&h.transparent));
   assert.ok(panes.every(h=>h.transparent),'coachwork behind the glazing at '+z);
  }
  const head=bus.getObjectByName('Bus driver head');
  if(workingDoors){
   assert.ok(head);bus.userData.setDoors(1);assert.ok(head.rotation.y<-.3);
   bus.userData.setDoors(0);assert.equal(Math.abs(head.rotation.y),0);
  }
 }
});

test('the shipped bus heads fit their collar anchors with the hair attached',async()=>{
 const {readFile}=await import('node:fs/promises');
 const {GLTFLoader}=await import('three/addons/loaders/GLTFLoader.js');
 const data=await readFile(new URL('../public/models/bus-heads.glb',import.meta.url));
 const model=await new GLTFLoader().parseAsync(data.buffer.slice(data.byteOffset,data.byteOffset+data.byteLength),'');
 for(let i=0;i<4;i++){
  const mesh=model.scene.getObjectByName('RiderHead'+i) as import('three').Mesh;
  assert.ok(mesh.geometry.index&&mesh.geometry.hasAttribute('uv'));
  const {min,max}=new Box3().setFromObject(mesh);
  assert.ok(min.y<0&&min.y>-.03,'the neck overlaps the collar');
  assert.ok(max.y>.28&&max.y<.34,'hair fits within the seated head envelope');
 }
});
