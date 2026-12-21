import test from 'node:test';
import assert from 'node:assert/strict';
import {readFileSync} from 'node:fs';
import {BufferGeometry,Float32BufferAttribute,Mesh,MeshBasicMaterial,DoubleSide,Raycaster,Vector3} from 'three';
import {buildingWindowPlan,footprintLightKey} from '../src/window-lighting';
import {gateFrame,isSungnyemunPart,SUNGNYEMUN_ID} from '../src/sungnyemun-layout';
import {prepareTile} from '../src/tile-geometry';
import type {TileData} from '../src/streaming';
import {Terrain} from '../src/terrain';

const tile:TileData=JSON.parse(readFileSync(new URL('../public/data/seoul/-1_1.json',import.meta.url),'utf8'));
test('registered storeys and the same footprint keep a stable lighting grid across representations',()=>{
 const office={...tile.buildings[0],type:'office',height:40,floors:10,ring:[[2,8],[14,8],[13,20],[2,20]]};
 const plan=buildingWindowPlan(office,7,40);
 assert.equal(plan[0],footprintLightKey(8,14));
 assert.equal(plan[1],7.3);
 assert.equal(plan[2]*39.7,10);
 assert.deepEqual(buildingWindowPlan({...office,ring:[...office.ring].reverse()},7,40),plan);
 assert.equal(buildingWindowPlan({...office,type:'apartments'},7,40)[0],-plan[0]);
});
test('all mapped parts make one gate with an open arch and open lower colonnade',()=>{
 const buildings=tile.buildings.filter(b=>String(b.id)===SUNGNYEMUN_ID||isSungnyemunPart(b.id));
 assert.equal(buildings.length,7);
 const terrain=new Terrain({x0:-500,z0:1000,step:1000,cols:2,rows:2,values:[8,8,8,8],baseline:0});
 const result=prepareTile({key:tile.key,bounds:tile.bounds,roads:[],areas:[],buildings},terrain);
 assert.equal(result.walls.filter(Boolean).length,0);
 assert.equal(result.roofs.filter(Boolean).length,0);
 assert.equal(result.colliders.length,1);
 const material=new MeshBasicMaterial({side:DoubleSide});
 const meshes=result.palace.map(({geometry:g})=>{
  assert.equal(g.gateLocal?.length,g.position.length);
  const local=new BufferGeometry();local.setAttribute('position',new Float32BufferAttribute(g.gateLocal!,3));
  const mesh=new Mesh(local,material);mesh.updateMatrixWorld();return mesh;
 });
 const hit=(x:number,y:number)=>new Raycaster(new Vector3(x,y,20),new Vector3(0,0,-1)).intersectObjects(meshes).length>0;
 assert.equal(hit(0,2),false);
 assert.equal(hit(0,6.7),true);
 assert.equal(hit(gateFrame.width/2-1,2),true);
 assert.equal(hit(.82,9.8),false);
});

test('published skyline rows carry the detailed signed plan and terrain datum for this tile',()=>{
 const data=(file:string)=>JSON.parse(readFileSync(new URL('../public/data/'+file,import.meta.url),'utf8'));
 const terrain=new Terrain(data('seoul/terrain.json'));
 const index=new Map<string,number[][]>();
 for(const row of data('seoul-skyline.json') as number[][]){
  const k=row.slice(0,2).join();const bucket=index.get(k)??[];bucket.push(row);index.set(k,bucket);
 }
 let homes=0,offices=0;
 for(const b of tile.buildings){
  if(b.height<16||b.palace)continue;
  const xs=b.ring.map(p=>p[0]),zs=b.ring.map(p=>p[1]);
  const centre=[xs,zs].map(axis=>Math.round((Math.min(...axis)+Math.max(...axis))*5)/10);
  const ground=b.ring.map(([x,z])=>terrain.height(x,z)),base=Math.min(...ground);
  const [key,datum,rate]=buildingWindowPlan(b,base,b.height+Math.max(...ground)-base);
  assert.ok(index.get(centre.join())?.some(r=>r[5]===key&&Math.abs(r[6]-datum)<.00051&&Math.abs(r[7]-rate)<.00000051),String(b.id));
  if(key<0)homes++;else offices++;
 }
 assert.ok(homes>0&&offices>0);
});
