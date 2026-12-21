import test from 'node:test';
import assert from 'node:assert/strict';
import fs from 'node:fs';
import {createDraper} from '../src/drape';
import {Terrain} from '../src/terrain';
import {prepareTile} from '../src/tile-geometry';
import {makeAnchorRoofs,ROOF_ANCHORS} from '../src/anchor-roofs';
import {Traffic,sample} from '../src/traffic';
import * as T from 'three';
import type {TileData} from '../src/streaming';
const read=(file:string)=>JSON.parse(fs.readFileSync(new URL('../public/data/'+file,import.meta.url),'utf8'));
const terrain=new Terrain(read('seoul/terrain.json'));
test('draped triangle interiors lie exactly on shared sloped terrain, across negative cells',()=>{const drape=createDraper((x,z)=>terrain.height(x,z));let triangles=0;drape.triangle([-1155,-4256],[-934,-4217],[-1087,-4022],(a,b,c)=>{const heights=[a,b,c].map(p=>terrain.height(p[0],p[1]));for(const weights of [[.2,.3,.5],[.6,.2,.2]]){const x=a[0]*weights[0]+b[0]*weights[1]+c[0]*weights[2],z=a[1]*weights[0]+b[1]*weights[1]+c[1]*weights[2],y=heights.reduce((s,h,i)=>s+h*weights[i],0);assert.ok(Math.abs(y-terrain.height(x,z))<1e-7);}triangles++;});assert.ok(triangles>20);});
test('tile geometry builds without DOM and survives the worker transfer protocol',()=>{const data=read('seoul/0_0.json') as TileData;const prepared=prepareTile(data,terrain);assert.ok(prepared.roads.asphalt instanceof Float32Array);assert.ok(prepared.roads.asphalt.length>0);assert.ok(prepared.walls.some(Boolean));assert.ok(prepared.colliders.length>0);const buffers=new Set<ArrayBuffer>();const visit=(v:unknown)=>{if(ArrayBuffer.isView(v))buffers.add(v.buffer as ArrayBuffer);else if(v&&typeof v==='object')Object.values(v).forEach(visit);};visit(prepared);const clone=structuredClone(prepared,{transfer:[...buffers]});for(const b of buffers)assert.equal(b.byteLength,0);for(const wall of clone.walls)if(wall)assert.ok(wall.position.every(Number.isFinite));assert.ok(clone.roads.asphalt.every(Number.isFinite));});
test('six mapped anchor buildings receive finite authored roof geometry',()=>{const buildings=read('gwanghwamun.json').buildings;for(const id of Object.keys(ROOF_ANCHORS)){const b=buildings.find((b:any)=>String(b.id)===id);assert.ok(b,id);const group=makeAnchorRoofs([b]);assert.ok(group.children.length>0,id);for(const mesh of group.children as any[])assert.ok(mesh.geometry.getAttribute('position').array.every(Number.isFinite));}});
test('northbound traffic continues onto a shared-node outlet past the palace approach',()=>{const data=read('seoul-corridor.json');const route=data.routes.find((r:any)=>r.busStop);assert.ok(route.points.at(-1)[0]<-500);const edges=new Map(data.edges.map((e:any)=>[e.id,e]));for(let i=1;i<route.edges.length;i++)assert.equal((edges.get(route.edges[i-1]) as any).end,(edges.get(route.edges[i]) as any).start);const sim=new Traffic(data),car=sim.agents.find(a=>a.route.id===route.id&&!a.bus)!;sim.agents=[car];car.distance=900;car.pose=sample(car.route,car.distance);for(let i=0;i<90*60;i++)sim.tick(1/60,[],()=>true,()=>true);assert.ok(car.pose.x<-300);assert.ok(car.active);});

test('failed tile workers stay stopped until retry, then recover without leaking pending jobs',async()=>{
 const {TileWorkerPool}=await import('../src/tile-workers');
 const original=globalThis.Worker;
 class FakeWorker {
  static instances:FakeWorker[]=[];onmessage:any;onerror:any;terminated=false;messages:any[]=[];
  constructor(){FakeWorker.instances.push(this);}
  postMessage(m:any){this.messages.push(m);}
  terminate(){this.terminated=true;}
 }
 globalThis.Worker=FakeWorker as any;
 try {
  const pool=new TileWorkerPool(terrain.data),first=FakeWorker.instances[0];
  const failed=pool.build(read('seoul/0_0.json'));first.onerror();
  await assert.rejects(failed,/worker failed/);assert.equal(first.terminated,true);assert.equal(FakeWorker.instances.length,1);
  const retry=pool.build(read('seoul/0_0.json')),second=FakeWorker.instances[1];
  second.onmessage({data:{id:second.messages[1].id,prepared:{},ms:2}});
  assert.equal((await retry).ms,2);
  const abandoned=pool.build(read('seoul/0_0.json'));pool.dispose();await assert.rejects(abandoned,/disposed/);assert.equal(second.terminated,true);
 } finally {globalThis.Worker=original;}
});

test('styled materials preserve different original shader cache keys',async()=>{
 const T=await import('three'),{styleMaterial}=await import('../src/world-style');
 const road=new T.MeshStandardMaterial(),paving=new T.MeshStandardMaterial();
 road.onBeforeCompile=s=>{s.fragmentShader+='road';};
 paving.onBeforeCompile=s=>{s.fragmentShader+='paving';};
 styleMaterial(road,{surface:true});styleMaterial(paving,{surface:true});
 assert.notEqual(road.customProgramCacheKey(),paving.customProgramCacheKey());
});
test('stream preparation falls back after worker failure and stays usable',async()=>{
 const {CityStream}=await import('../src/streaming'),T=await import('three');
 const atlas=read('seoul/manifest.json');const stream=new CityStream(new T.Scene(),atlas,terrain);
 let disposed=false;(stream as any).workers={build:async()=>{throw Error('blocked module worker');},dispose:()=>{disposed=true;}};
 const result=await stream.prepare(read('seoul/0_0.json'));
 assert.ok(disposed);assert.equal((stream as any).workers,undefined);assert.ok(result.prepared.walls.some(Boolean));
 const next=await stream.prepare(read('seoul/0_0.json'));assert.ok(next.prepared.roads.asphalt.length);
});
test('every streamed tree stands on a trunk that reaches from the ground into its crown; street trees get a pit grate',()=>{
 const p=prepareTile(read('seoul/5_7.json') as TileData,terrain) as ReturnType<typeof prepareTile>&{trunks:Float32Array};
 const n=p.trees.length/16;assert.equal(p.trunks.length/7,n,'one trunk per crown');let pits=0;
 for(let i=0;i<n;i++){const m=new T.Matrix4().fromArray(p.trees,i*16),pos=new T.Vector3(),sc=new T.Vector3();m.decompose(pos,new T.Quaternion(),sc);
  const [x,g,z,h,,pit]=p.trunks.slice(i*7,i*7+7);if(pit)pits++;
  assert.ok(Math.hypot(pos.x-x,pos.z-z)<.01,'trunk under crown');
  const crownBottom=pos.y-.55*sc.y;assert.ok(crownBottom-g>1.8&&crownBottom-g<7,`crown starts ${(crownBottom-g).toFixed(1)} m up`);
  assert.ok(g+h>crownBottom+.3,'trunk reaches into the crown');}
 assert.ok(pits>500,`${pits} street-tree pits`);
});
