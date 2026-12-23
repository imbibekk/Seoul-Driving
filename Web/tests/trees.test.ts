import {test} from 'node:test';
import assert from 'node:assert/strict';
import * as T from 'three';
import {grateMatrix,growTree,TreePool,mergeTreeLocations} from '../src/trees';
test('species models are finite, stand on the ground and differ in silhouette',()=>{
 const shapes:number[]=[];
 for(let s=0;s<7;s++){const m=growTree(s,0);for(const g of [m.wood,m.cards]){const p=g.getAttribute('position');for(let i=0;i<p.count;i++)assert.ok(Number.isFinite(p.getX(i)+p.getY(i)+p.getZ(i)));}
  assert.ok(m.wood.boundingBox!.min.y<0&&m.wood.boundingBox!.min.y>-.5,'trunk base meets the ground');assert.ok(m.height>8&&m.height<14);shapes.push(m.radius/m.height);}
 // Ginkgo is a narrow cone; plane tree and zelkova spread much wider relative to height.
 assert.ok(shapes[0]<shapes[1]*.8&&shapes[0]<shapes[2]*.8,`ginkgo ${shapes[0].toFixed(2)} vs plane ${shapes[1].toFixed(2)} / zelkova ${shapes[2].toFixed(2)}`);
});
test('detail levels get progressively cheaper',()=>{
 for(let s=0;s<7;s++){const tris=[0,1,2].map(l=>{const m=growTree(s,l as 0|1|2);return (m.wood.index!.count+m.cards.index!.count)/3;});assert.ok(tris[0]>tris[1]&&tris[1]>tris[2],`species ${s}: ${tris}`);assert.ok(tris[2]<400);}
});
test('pool partitions trees by distance and scales them to their registered height',()=>{
 const scene=new T.Scene(),pool=new TreePool(scene);
 pool.set([{x:0,y:0,z:0,height:12,radius:3,species:0,pit:1},{x:300,y:0,z:0,height:9,radius:4,species:1,pit:0},{x:900,y:0,z:0,height:9,radius:4,species:1,pit:0}]);
 pool.focus(0,0);
 // Far trees are split by direction, so one name can cover several meshes.
 const count=(name:string)=>scene.children.filter(o=>o.name===name).reduce((n,o)=>n+(o as T.InstancedMesh).count,0);
 assert.equal(count('tree-wood-0-0'),1);assert.equal(count('tree-wood-1-1'),1);assert.equal(count('tree-wood-1-2'),1);assert.equal(count('tree-pits'),1);
 const box=new T.Box3();for(const name of ['tree-wood-0-0','tree-crown-0-0']){const mesh=scene.getObjectByName(name) as T.InstancedMesh,m=new T.Matrix4();mesh.getMatrixAt(0,m);box.union(new T.Box3().setFromBufferAttribute(mesh.geometry.getAttribute('position') as T.BufferAttribute).applyMatrix4(m));}
 assert.ok(Math.abs(box.max.y-12)<.6,`top at ${box.max.y.toFixed(1)} m`);
});

test('tree bark triangles expose their outward face to the driving camera',()=>{
 const mesh=growTree(1,0).wood, pos=mesh.getAttribute('position'), norm=mesh.getAttribute('normal');
 const [i,j,k]=mesh.index!.array;
 const at=(n:number)=>new T.Vector3().fromBufferAttribute(pos,n);
 const face=at(j).sub(at(i)).cross(at(k).sub(at(i))).normalize();
 assert.ok(face.dot(new T.Vector3().fromBufferAttribute(norm,i))>.8);
});

test('tree placement keeps the full grate behind the curb and outside intersecting streets and buildings',async()=>{
 const {TreeClearance}=await import('../src/tree-clearance');
 const {boxObstacle}=await import('../src/world');
 const road={id:1,kind:'primary',name:'',oneway:false,width:10,points:[[0,-100],[0,100]]};
 const cross={...road,width:6,points:[[-20,0],[20,0]]};
 const clearance=new TreeClearance([road,cross],[boxObstacle(8,24,2,2,5)]);
 assert.equal(clearance.allows(4,18,1),false,'trunk in the travel lane');
 assert.equal(clearance.allows(5.7,18,1),false,'trunk outside but grate overlaps the curb');
 assert.equal(clearance.allows(6.5,0,1),false,'cross street occupies the apparent sidewalk');
 assert.equal(clearance.allows(6.5,24,1),false,'grate intersects a facade');
 assert.equal(clearance.allows(6.5,18,1),true,'clear space on the same sidewalk');
});

test('registered and authored trees both respect the actual Gwanghwamun carriageway',async()=>{
 const {readFileSync}=await import('node:fs');
 const {TreeClearance}=await import('../src/tree-clearance');
 const read=(file:string)=>JSON.parse(readFileSync(new URL('../public/data/'+file+'.json',import.meta.url),'utf8'));
 const tile=read('seoul/0_0'),core=read('gwanghwamun');
 const clearance=new TreeClearance([...tile.roads,...core.roads],[]);
 const records=[[31.9,456.3],[33.9,482.3]];
 for(const [x,z] of records)assert.ok(tile.streetTrees.some(([a,b]:number[])=>a===x&&b===z));
 const scene=new T.Scene(),pool=new TreePool(scene);
 const trees=records.flatMap(([x,z])=>new T.Matrix4().makeTranslation(x,5,z).elements);
 pool.sync([{trees,trunks:records.flatMap(([x,z])=>[x,0,z,4,1,1,0])}],
  (x,z,pit)=>clearance.allows(x,z,pit),[{x:20,z:475,y:0,pit:0,species:0,height:9,radius:2}]);
 const grates=scene.getObjectByName('tree-pits') as T.InstancedMesh;
 assert.equal(grates.count,1);
 const matrix=new T.Matrix4();grates.getMatrixAt(0,matrix);
 assert.ok(Math.abs(matrix.elements[12]-33.9)<.01);
 const wood=scene.children.filter(o=>/^tree-wood-0-2(?:-alternate)?$/.test(o.name));
 assert.equal(wood.reduce((sum,o)=>sum+(o as T.InstancedMesh).count,0),1,'only the valid sidewalk tree was rendered');
});

test('grates sit flush on sloped paving and stop at gaps and curb steps',()=>{
 const m=new T.Matrix4(),slope=(x:number,z:number)=>.1+.04*x+.03*z;
 assert.ok(grateMatrix(2,4,.73,slope,m));
 for(const u of [-.62,.62])for(const v of [-.62,.62]){
  const p=new T.Vector3(u,0,v).applyMatrix4(m);
  assert.ok(Math.abs(p.y-slope(p.x,p.z)-.005)<.00001);
 }
 assert.equal(grateMatrix(0,0,0,(x,z)=>x>.5&&z>.5?undefined:.32,m),false);
 assert.equal(grateMatrix(0,0,0,x=>x>.2?.32:.10,m),false);
});
test('a registered tree in soil supersedes the inferred row while leaving the next empty stretch planted',()=>{
 const tree={x:35,z:350,y:0,species:7,height:3.1,radius:1.25,pit:0};
 const surveyed={...tree,registered:true};
 const filler={...tree,x:36,z:354,species:6,fallback:true},next={...filler,z:371};
 assert.deepEqual(mergeTreeLocations([filler,next],[surveyed]),[surveyed,next]);
});

test('Kyobo register keeps the low rose of Sharon and snowbell in the lawn beside the paved zelkova',async()=>{
 const {prepareTile}=await import('../src/tile-geometry'),{Terrain}=await import('../src/terrain');
 const {readFileSync}=await import('node:fs');
 const tile=JSON.parse(readFileSync(new URL('../public/data/seoul/0_0.json',import.meta.url),'utf8'));
 const samples=[[37.9,340.6,7],[35.5,330.4,8],[32.9,349.5,2]];
 const streetTrees=samples.map(([x,z,k])=>{
  const record=tile.streetTrees.find((r:number[])=>r[0]===x&&r[1]===z);
  assert.deepEqual(record,[x,z,k]);return record;
 });
 const terrain=new Terrain({x0:0,z0:0,step:1000,rows:2,cols:2,baseline:0,values:[0,0,0,0]});
 const prepared=prepareTile({...tile,streetTrees,bounds:[25,310,50,355],buildings:[],roads:[],renderRoads:[],trees:[]},terrain);
 const pool=new TreePool(new T.Scene());pool.sync([prepared]);
 const shrub=pool.placements.find(t=>t.species===7)!,snowbell=pool.placements.find(t=>t.species===8)!,zelkova=pool.placements.find(t=>t.species===2)!;
 assert.ok(shrub.registered&&snowbell.registered&&zelkova.registered);
 assert.equal(shrub.pit,0);assert.equal(snowbell.pit,0);assert.ok(zelkova.pit>0);
 assert.ok(shrub.height<snowbell.height&&snowbell.height<zelkova.height);
});

test('the Kyobo paving footprint agrees at all screen resolutions and a raised walk takes precedence',async()=>{
 const {kyoboForecourtHeight}=await import('../src/kyobo-entrance');
 const {readFileSync}=await import('node:fs');
 const core=JSON.parse(readFileSync(new URL('../public/data/gwanghwamun.json',import.meta.url),'utf8'));
 const apron=kyoboForecourtHeight(core.areas,.1),m=new T.Matrix4();
 assert.ok(grateMatrix(32.9,349.5,.23,apron,m));
 assert.equal(apron(37.9,340.6),undefined,'lawn');
 assert.equal(apron(28,351),undefined,'cycleway');
 assert.equal(apron(35,410),undefined,'beyond the mapped forecourt');
 assert.equal(grateMatrix(32.9,349.5,0,(x,z)=>x>33?.32:apron(x,z),m),false,'curb crosses grate');
});

test('distance switching keeps the trunk and primary limbs at the same world scale',()=>{
 const scene=new T.Scene(),pool=new TreePool(scene);
 const item={x:0,z:0,y:0,species:2,height:9,radius:4,pit:0};
 pool.set([item]);const matrices:T.Matrix4[]=[];
 for(const [distance,lod] of [[0,0],[300,1],[650,2]]){
  pool.focus(0,distance);
  const wood=scene.getObjectByName('tree-wood-2-'+lod) as T.InstancedMesh;
  const m=new T.Matrix4();wood.getMatrixAt(0,m);matrices.push(m);
 }
 assert.deepEqual(matrices[0].elements,matrices[1].elements);
 assert.deepEqual(matrices[0].elements,matrices[2].elements);
});

test('the zelkova trunk and its main limb share one connected bark surface',()=>{
 for(const lod of [0,1,2] as const){
  const wood=growTree(2,lod).wood,positions=wood.getAttribute('position'),indices=wood.index!.array;
  const edges=Array.from({length:positions.count},()=>[] as number[]);
  for(let i=0;i<indices.length;i+=3){
   for(let j=0;j<3;j++){
    const a=indices[i+j],b=indices[i+(j+1)%3];edges[a].push(b);edges[b].push(a);
   }
  }
  const root=Array.from({length:positions.count},(_,i)=>i).find(i=>positions.getY(i)<-.15)!;
  const seen=new Set([root]),stack=[root];let top=positions.getY(root);
  while(stack.length){
   const i=stack.pop()!;top=Math.max(top,positions.getY(i));
   for(const j of edges[i])if(!seen.has(j)){seen.add(j);stack.push(j);}
  }
  assert.ok(top>6,'continuous bark from the ground through the low fork');
 }
});

test('foliage stems sit on visible woody shoots at all three detail levels',()=>{
 for(const lod of [0,1,2] as const)for(let species=0;species<=10;species++)for(const variant of (species===2?[0,1,2,3]:[0,1])){
  const {wood,cards}=growTree(species,lod,variant);
  const p=wood.getAttribute('position'),uv=wood.getAttribute('uv');
  const segments:T.Line3[]=[];let previous:T.Vector3|undefined;
  // Each bark ring duplicates its first vertex at u=1 to close the UV seam.
  for(let i=0;i<p.count;){
   const centre=new T.Vector3();let j=i;
   while(uv.getX(j)<1){centre.add(new T.Vector3().fromBufferAttribute(p,j));j++;}
   centre.divideScalar(j-i);
   if(previous&&uv.getY(i)>0)segments.push(new T.Line3(previous,centre));
   previous=centre;i=j+1;
  }
  const leaves=cards.getAttribute('position'),corner=(i:number)=>new T.Vector3().fromBufferAttribute(leaves,i);
  for(let i=0;i<leaves.count;i+=4*Math.max(1,Math.floor(leaves.count/64))){
   const bottom=corner(i).lerp(corner(i+1),.5),top=corner(i+3).lerp(corner(i+2),.5),stem=bottom.lerp(top,.04);
   const nearest=new T.Vector3();
   assert.ok(segments.some(s=>s.closestPointToPoint(stem,true,nearest).distanceToSquared(stem)<1e-7),
    'detached stem for species '+species+', detail '+lod+', variant '+variant);
  }
 }
});

test('winter replaces deciduous sprays with woody shoots and keeps the pine needles',async()=>{
 const {setFoliageSeason}=await import('../src/vegetation');
 setFoliageSeason(8);
 try{
  const scene=new T.Scene(),pool=new TreePool(scene);
  pool.set([2,5].map((species,i)=>({x:i*4,z:0,y:0,species,height:9,radius:3,pit:0,tint:[.6,.95,.4] as [number,number,number]})));pool.focus(0,0);
  const crown=(s:number)=>scene.children.find(o=>o.name.startsWith('tree-crown-'+s+'-0')) as T.InstancedMesh;
  const green=crown(2).geometry,pine=crown(5).geometry;
  setFoliageSeason(1);pool.layout();
  assert.notEqual(crown(2).geometry,green);assert.equal(crown(5).geometry,pine);
  assert.equal((crown(2).material as T.MeshStandardMaterial).alphaTest,0);
  const colour=new T.Color();crown(2).getColorAt(0,colour);
  assert.equal(colour.r,colour.g);assert.equal(colour.g,colour.b);
  setFoliageSeason(8);pool.layout();assert.equal(crown(2).geometry,green);
 }finally{setFoliageSeason(8);}
});

test('Kyobo zelkovas retain four distinct branching forms when the street tile is rebuilt',()=>{
 const records=[[32.9,349.5],[33.3,336.2],[35.1,326.2],[38,325.7]];
 const row=records.map(([x,z])=>({x,z,y:0,species:2,height:10,radius:4,pit:0}));
 const scene=new T.Scene(),pool=new TreePool(scene);pool.focus(32,340);
 const snapshot=()=>scene.children.filter(obj=>obj.name.startsWith('tree-wood-2-0')).map(obj=>{
  const mesh=obj as T.InstancedMesh;assert.equal(mesh.count,1);
  const matrix=new T.Matrix4();mesh.getMatrixAt(0,matrix);
  return {name:mesh.name,pose:matrix.elements.slice()};
 }).sort((a,b)=>a.name.localeCompare(b.name));
 pool.set(row);
 const first=snapshot();assert.equal(first.length,4);
 pool.set(row.slice().reverse());
 assert.deepEqual(snapshot(),first);
});

test('registered trees in the surveyed west sidewalk get fitted pits while trees in the neighbouring soil stay bare',async()=>{
 const {prepareTile}=await import('../src/tile-geometry'),{Terrain}=await import('../src/terrain');
 const {readFileSync}=await import('node:fs');
 const {overlapsJongno}=await import('../src/jongno-junction');
 const tile=JSON.parse(readFileSync(new URL('../public/data/seoul/-1_0.json',import.meta.url),'utf8'));
 const streetTrees=tile.streetTrees.filter(([x,z]:number[])=>x>=-20&&x<-14&&z>=470&&z<515);
 const terrain=new Terrain({x0:-30,z0:460,step:60,rows:2,cols:2,baseline:0,values:[0,0,0,0]});
 const prepared=prepareTile({...tile,streetTrees,buildings:[],roads:[],trees:[],bounds:[-30,460,0,520]},terrain);
 const pool=new TreePool(new T.Scene());pool.sync([prepared]);
 const row=pool.placements.filter(t=>t.species===2&&t.z<501);
 assert.equal(row.length,5);
 for(const tree of row){
  assert.ok(tree.pit>0);
  assert.equal(overlapsJongno(tree.x,tree.z,1),false);
 }
 const lawnTree=pool.placements.find(t=>t.species===2&&Math.abs(t.z-514.2)<.01);
 assert.ok(lawnTree?.registered&&!lawnTree.pit);
});
