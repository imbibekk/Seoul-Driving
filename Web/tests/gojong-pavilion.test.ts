import test from 'node:test';
import assert from 'node:assert/strict';
import {readFileSync} from 'node:fs';
import {Box3,Raycaster,Vector3} from 'three';
import {gojongColliders} from '../src/gojong-layout';
import {makeGojongPavilion} from '../src/gojong-pavilion';
import {makeKyoboFacade} from '../src/kyobo-facade';
import {kyoboEntrance,KYOBO_ID} from '../src/kyobo-entrance';
import {worldColliders} from '../src/world';
import {blocked} from '../src/simulation';
import type {MapData} from '../src/city';
const data:MapData=JSON.parse(readFileSync(new URL('../public/data/gwanghwamun.json',import.meta.url),'utf8'));

test('open timber bays, a central stele and flared eaves replace the shop on the mapped footprint',()=>{
 const hall=makeGojongPavilion(data.buildings,false);hall.updateMatrixWorld(true);
 const {x,z}=hall.position;
 const ray=(dx:number,y:number)=>new Raycaster(new Vector3(x+dx,y,z+11),new Vector3(0,0,-1)).intersectObject(hall,true);
 assert.ok(ray(1.25,2.85).some(hit=>hit.distance>6&&hit.distance<8));
 assert.equal(ray(2.55,2.85).filter(h=>h.distance>6&&h.distance<15).length,0);
 assert.ok(ray(0,2.85).some(hit=>hit.distance>10&&hit.distance<11));
 const above=new Raycaster(new Vector3(x+5.4,12,z),new Vector3(0,-1,0));
 assert.ok(above.intersectObject(hall,true).some(h=>h.point.y>5.4));
 assert.ok(new Box3().setFromObject(hall).max.y>9);
});

test('the adjoining U-shaped masonry stays low and its open centre stays walkable',()=>{
 const remnant=data.buildings.find(b=>b.id===1126008677)!;
 const bounds=new Box3().setFromObject(makeGojongPavilion([remnant],false));
 assert.equal(bounds.max.y,.5);
 const obs=worldColliders(data);
 assert.ok(blocked({x:35.97,z:362},.15,obs));
 assert.equal(blocked({x:40,z:362},.45,obs),false);
 assert.ok(gojongColliders(data.buildings).some(o=>o.height===.5));
});

test('the stone gate and Kyobo west entrance columns leave the sidewalk clear',()=>{
 const obs=worldColliders(data),kyobo=data.buildings.find(b=>b.id===KYOBO_ID)!;
 const entry=kyoboEntrance(kyobo)!;
 for(const u of entry.columns)assert.ok(blocked(entry.at(u,entry.columnOffset),.15,obs));
 assert.equal(blocked(entry.at(entry.start+entry.width/10,2.5),.45,obs),false);
 assert.ok(blocked({x:45.65,z:400.05},.45,obs));
 assert.equal(blocked({x:45.65,z:402.5},.45,obs),false);
});

test('the Kyobo lobby glass is inset into the mapped wall and its covered threshold is accessible',()=>{
 const b=data.buildings.find(b=>b.id===KYOBO_ID)!,entry=kyoboEntrance(b)!;
 const mid=entry.start+entry.width*.055,probe=entry.at(mid,3),aim=entry.at(mid,-1);
 const facade=makeKyoboFacade([b],data.roads,false);facade.updateMatrixWorld(true);
 const ray=new Raycaster(new Vector3(probe.x,2.02,probe.z),new Vector3(aim.x-probe.x,0,aim.z-probe.z).normalize());
 const hits=ray.intersectObject(facade,true);
 assert.ok(hits.length&&hits[0].distance>4&&hits[0].distance<4.5);
 const obs=worldColliders(data);
 assert.equal(blocked(entry.at(mid,-.35),.40,obs),false);
 assert.ok(blocked(entry.at(mid,-1.4),.40,obs));
});

test('the west lobby has a continuous visible interior behind the closed facade',()=>{
 const b=data.buildings.find(b=>b.id===KYOBO_ID)!,e=kyoboEntrance(b)!;
 const facade=makeKyoboFacade([b],data.roads,false);facade.updateMatrixWorld(true);
 const obs=worldColliders(data);
 for(const f of [.055,.24,.37,.56,.84]){
  const u=e.start+e.width*f,o=e.at(u,3),target=e.at(u,-4);
  const ray=new Raycaster(new Vector3(o.x,5.2,o.z),new Vector3(target.x-o.x,0,target.z-o.z).normalize());
  const hits=ray.intersectObject(facade,true);
  const pane=hits[0].object as import('three').Mesh<import('three').BufferGeometry,import('three').Material>;
  assert.equal(pane.material.name,'Kyobo street glazing');
  assert.ok(pane.material.transparent&&!pane.material.depthWrite);assert.equal(pane.renderOrder,0);
  assert.ok(hits[1].distance>hits[0].distance+1.5);
  assert.ok(hits.some(h=>h.distance>17&&h.distance<20),'opaque back wall bounds the atrium');
  assert.ok(blocked(e.at(u,-e.inset-.2),.2,obs));
 }
});
