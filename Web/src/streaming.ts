import {sungnyemunMaterial} from './sungnyemun-lighting';
import {heritageCourt} from './uijeongbu';
import {terraceVehicleBarrier} from './woldae';
import {onSajikRoad} from './sajik-junction';
import {makeMapoLandmarks} from './mapo-landmarks';
import {isDeckRoad} from './bridge-kind';
import * as T from 'three';
import {prepareTile,type PreparedTile,type PackedGeometry} from './tile-geometry';
import {TileWorkerPool} from './tile-workers';
import {urbanGround} from './materials';
import {drawAerial,aerialEnabled} from './aerial';
import {foliageMaterial,autumnTint} from './vegetation';
import {ForestPool} from './forest';
import {makeRoadDetails} from './roads';
import {Terrain} from './terrain';
import {TreePool,type TreeInstance} from './trees';
import {overlapsJongno} from './jongno-junction';
import {TreeClearance} from './tree-clearance';
import {treeCanopy,facadeTexture,giwa,GIWA_KEY,DDP_KEY,type Ring,type Road,type Building} from './city';
import {inside,distanceSegment,type Obstacle,type Point} from './simulation';
export type TileData={walks?:number[][];zebras?:number[][];renderRoads?:Road[];key:string;bounds:number[];buildings:Building[];roads:(Road&{bridge?:boolean})[];areas:{ring:Ring;holes?:Ring[];kind:string}[]};
export type Atlas={tileSize:number;bounds:number[];boundary:Ring[];tiles:Record<string,{bytes:number;buildings:number;roads:number}>;counts:Record<string,number>;districts:{name:string;center:number[];ring:Ring}[];roads:Road[];areas:{ring:Ring;kind:string}[]};
export const tileKey=(p:Point,size=1000)=>`${Math.floor(p.x/size)}_${Math.floor(p.z/size)}`;
export function neighbourhood(p:Point,size=1000){const x=Math.floor(p.x/size),z=Math.floor(p.z/size);const keys:string[]=[];for(let dz=-1;dz<=1;dz++)for(let dx=-1;dx<=1;dx++)keys.push(`${x+dx}_${z+dz}`);return keys.sort((a,b)=>{const dist=(k:string)=>{const [xx,zz]=k.split('_').map(Number);return (xx-x)**2+(zz-z)**2;};return dist(a)-dist(b);});}
let mats:T.MeshStandardMaterial[]=[];
// Roof colours come per building from the register-driven palette (green urethane, concrete, tile, metal) as vertex colours.
const roofSnow={value:0};
const roofMat=new T.MeshStandardMaterial({color:'#ffffff',roughness:.92,vertexColors:true});
roofMat.onBeforeCompile=sh=>{sh.uniforms.uRoofSnow=roofSnow;sh.fragmentShader='uniform float uRoofSnow;\n'+sh.fragmentShader.replace('#include <color_fragment>','#include <color_fragment>\n diffuseColor.rgb=mix(diffuseColor.rgb,vec3(.78,.8,.84),uRoofSnow);');};roofMat.customProgramCacheKey=()=>'roof-palette';
/** Flat roofs hold snow longest. */
export function setRoofSnow(cover:number){roofSnow.value=Math.max(0,Math.min(1,cover))*.85;}
/** Roofs once the tile's aerial photo is in: low roofs show the photographed roof, tall towers keep their palette colour. */
function aerialRoofMaterial(map:T.Texture){const m=new T.MeshStandardMaterial({color:'#ffffff',roughness:.9,vertexColors:true,map});m.userData.aerialRoof=true;
 m.onBeforeCompile=sh=>{sh.uniforms.uRoofSnow=roofSnow;sh.fragmentShader='uniform float uRoofSnow;\n'+sh.fragmentShader.replace('#include <map_fragment>','if(vMapUv.x>=0.0){vec4 aerial=texture2D(map,vMapUv);diffuseColor.rgb*=aerial.rgb*1.08;}').replace('#include <color_fragment>','#if defined(USE_COLOR)\n if(vMapUv.x<0.0)diffuseColor.rgb*=vColor;\n#endif\n diffuseColor.rgb=mix(diffuseColor.rgb,vec3(.78,.8,.84),uRoofSnow);');};
 m.customProgramCacheKey=()=>'aerial-roof';return m;}
function polygon(c:CanvasRenderingContext2D,ring:Ring,holes:Ring[]=[],color:string){c.fillStyle=color;c.beginPath();for(const r of [ring,...holes]){r.forEach((p,i)=>i?c.lineTo(p[0],p[1]):c.moveTo(p[0],p[1]));c.closePath();}c.fill('evenodd');}
function drawRoad(c:CanvasRenderingContext2D,r:Road,width:number,color:string,dash:number[]=[]){c.strokeStyle=color;c.lineWidth=width;c.lineJoin='round';c.lineCap='round';c.setLineDash(dash);c.beginPath();r.points.forEach((p,i)=>i?c.lineTo(p[0],p[1]):c.moveTo(p[0],p[1]));c.stroke();c.setLineDash([]);}
function unpack(p:PackedGeometry){const g=new T.BufferGeometry();g.setAttribute('position',new T.BufferAttribute(p.position,3));g.setAttribute('normal',new T.BufferAttribute(p.normal,3));if(p.uv)g.setAttribute('uv',new T.BufferAttribute(p.uv,2));if(p.gateLocal)g.setAttribute('gateLocal',new T.BufferAttribute(p.gateLocal,3));if(p.windowPlan)g.setAttribute('windowPlan',new T.BufferAttribute(p.windowPlan,3));if(p.color)g.setAttribute('color',new T.BufferAttribute(p.color,3));if(p.index)g.setIndex(new T.BufferAttribute(p.index,1));g.computeBoundingSphere();return g;}
export function makeTile(data:TileData,terrain:Terrain,payload?:PreparedTile){if(!mats.length)mats=Array.from({length:6},(_,i)=>{const m=facadeTexture(i);m.vertexColors=true;return m;});const group=new T.Group(),colliders:Obstacle[]=[];const [x0,z0,x1,z1]=data.bounds;const canvas=document.createElement('canvas');const resolution=matchMedia('(pointer:coarse)').matches?1024:2048;canvas.width=canvas.height=resolution;const c=canvas.getContext('2d')!;c.fillStyle='#bdc2b0';c.fillRect(0,0,resolution,resolution);c.setTransform(resolution/(x1-x0),0,0,resolution/(z1-z0),-x0*resolution/(x1-x0),-z0*resolution/(z1-z0));
 for(const a of data.areas)polygon(c,a.ring,a.holes,a.kind==='water'?'#448e99':['forest','wood','scrub'].includes(a.kind)?'#6d8b60':'#94a771');
 const roads=data.roads.filter(r=>!isDeckRoad(r));
 const paintRoads=()=>{for(const r of roads){const foot=['footway','path','pedestrian','cycleway'].includes(r.kind);drawRoad(c,r,r.width+2,foot?'#c9c5b4':'#d6d4c6');drawRoad(c,r,r.width,foot?'#bdb8a6':'#555d61');
  // Han River bike paths (한강 자전거도로) are dark asphalt with a dashed yellow centre line, not the beige of footpaths.
  if(r.kind==='cycleway'){const w=Math.max(2.6,r.width);drawRoad(c,r,w,'#4c5356');drawRoad(c,r,.45,'#d9b347',[3,3]);}
  if(r.width>7){drawRoad(c,r,.5,r.oneway?'#dce0d7':'#d7b253',r.oneway?[4,7]:[]);}}};paintRoads();
 const tex=new T.CanvasTexture(canvas);tex.colorSpace=T.SRGBColorSpace;tex.anisotropy=4;const ground=new T.Mesh(new T.PlaneGeometry(x1-x0,z1-z0,(x1-x0)/50,(z1-z0)/50),urbanGround(tex));ground.geometry.rotateX(-Math.PI/2);const pos=ground.geometry.getAttribute('position');for(let i=0;i<pos.count;i++)pos.setY(i,terrain.height(pos.getX(i)+(x0+x1)/2,pos.getZ(i)+(z0+z1)/2));ground.geometry.computeVertexNormals();ground.position.set((x0+x1)/2,.04,(z0+z1)/2);ground.receiveShadow=true;group.add(ground);group.add(makeRoadDetails((data.renderRoads??data.roads).filter(r=>!isDeckRoad(r)),(x,z)=>terrain.height(x,z),false,payload?.roads));
 const prepared=payload||prepareTile(data,terrain);colliders.push(...prepared.colliders);
 for(let i=0;i<prepared.walls.length;i++){const g=prepared.walls[i];if(!g)continue;const mesh=new T.Mesh(unpack(g),mats[Math.floor(i/prepared.wallChunks)]);mesh.castShadow=mesh.receiveShadow=true;group.add(mesh);}
 const roofMeshes:T.Mesh[]=[];for(const r of prepared.roofs){if(!r)continue;const mesh=new T.Mesh(unpack(r),roofMat);mesh.receiveShadow=true;group.add(mesh);roofMeshes.push(mesh);}
 // Aerial photo: drawn under the mapped roads (kept for clean, drivable surfaces) and onto low roofs, once its tiles arrive.
 // Aerial photo: drawn under the mapped roads (kept for clean, drivable surfaces) and onto low roofs. A quick 1 m/px layer (z17)
 // comes first, then the 0.5 m/px layer (z18) replaces it; both are composited from an offscreen canvas so a failed tile keeps the older image.
 if(aerialEnabled()){let roofMaterial:T.MeshStandardMaterial|undefined;
  const apply=(zoom:number)=>{const off=document.createElement('canvas');off.width=off.height=canvas.width;const o=off.getContext('2d')!;o.setTransform(c.getTransform());
   return drawAerial(o,data.bounds,zoom).then(n=>{if(!n||group.userData.disposed)return;c.save();c.setTransform(1,0,0,1,0,0);c.drawImage(off,0,0);c.restore();
    const roofCanvas=document.createElement('canvas');roofCanvas.width=roofCanvas.height=Math.min(1024,canvas.width);roofCanvas.getContext('2d')!.drawImage(canvas,0,0,roofCanvas.width,roofCanvas.height);const roofTex=new T.CanvasTexture(roofCanvas);roofTex.colorSpace=T.SRGBColorSpace;roofTex.anisotropy=4;
    // Aerial photos lean roofs a little off their footprints; a pavement band around each building hides the roof image spilling onto the ground.
    c.fillStyle=c.strokeStyle='#a9aaa4';c.lineJoin='round';for(const b of data.buildings){if(b.type==='construction'||b.ring.length<3)continue;c.lineWidth=Math.min(6,2.5+b.height*.05);c.beginPath();b.ring.forEach((p,i)=>i?c.lineTo(p[0],p[1]):c.moveTo(p[0],p[1]));c.closePath();c.fill();c.stroke();}
    // Mapped water goes back on top of the photo so the river shader (ripples, sky reflection, night glints) still finds it.
    for(const area of data.areas)if(area.kind==='water')polygon(c,area.ring,area.holes,'#448e99');
    // Mapped lawns (riverside parks, embankments, complex greens) get a translucent green wash so the ground shader recognises
    // them as grass and applies the seasonal lawn (straw-tan zoysia in winter) even where the winter photo is washed out.
    for(const area of data.areas){const lawn=area.kind==='grass'||area.kind==='garden',park=area.kind==='park'||area.kind==='recreation_ground';if(!lawn&&!park)continue;c.globalAlpha=lawn?.6:.5;polygon(c,area.ring,area.holes,'#79b84a');}c.globalAlpha=1;
    paintRoads();tex.needsUpdate=true;
    if(roofMaterial){roofMaterial.map?.dispose();roofMaterial.map=roofTex;roofMaterial.needsUpdate=true;}else{roofMaterial=aerialRoofMaterial(roofTex);for(const mesh of roofMeshes)mesh.material=roofMaterial;}});};
  void apply(17).then(()=>group.userData.disposed?undefined:apply(18));}
 for(const part of prepared.palace){const mat=part.geometry.gateLocal?sungnyemunMaterial(part.color):part.color===GIWA_KEY?giwa():part.color===DDP_KEY?new T.MeshStandardMaterial({color:'#c4c9cd',roughness:.32,metalness:.75}):new T.MeshStandardMaterial({color:part.color,roughness:.86});const mesh=new T.Mesh(unpack(part.geometry),mat);if(part.geometry.gateLocal)mesh.name='Sungnyemun gate';mesh.castShadow=mesh.receiveShadow=true;group.add(mesh);}

 const mapo=makeMapoLandmarks(data.buildings,terrain);if(mapo.children.length)group.add(mapo);
 const treeClearance=new TreeClearance(data.roads,colliders);
 return {group,colliders,data,ground,treeClearance,treeMatrices:prepared.trees,treeColors:prepared.treeColors,trunks:prepared.trunks,forest:prepared.forest};
}
type Loaded=ReturnType<typeof makeTile>;
export class CityStream {
 revision=0;loaded=new Map<string,Loaded>();pending=new Map<string,Promise<void>>();errors=new Map<string,string>();desired=new Set<string>();
 boundary:Point[][];private workers?:TileWorkerPool;forest:ForestPool;trees:TreePool;workerBuildMs=0;uploadMs=0;
 private coreRoadIds:Set<number>;
 private coreTreeClearance:TreeClearance;
 constructor(public scene:T.Scene,public atlas:Atlas,public terrain:Terrain,coreRoads:Road[]|Set<number>=[],coreColliders:Obstacle[]=[],private authoredTrees:TreeInstance[]=[]){
  const roads=Array.isArray(coreRoads)?coreRoads:[];
  this.coreRoadIds=coreRoads instanceof Set?coreRoads:new Set(roads.map(r=>r.id));
  this.coreTreeClearance=new TreeClearance(roads,[...coreColliders,heritageCourt,terraceVehicleBarrier]);
  this.forest=new ForestPool(scene);this.trees=new TreePool(scene);if(typeof Worker!=='undefined'){try{this.workers=new TileWorkerPool(terrain.data);}catch{this.workers=undefined;}}this.boundary=atlas.boundary.map(r=>r.map(v=>({x:v[0],z:v[1]})));}
 async prepare(data:TileData){if(this.workers){try{return await this.workers.build(data);}catch{this.workers.dispose();this.workers=undefined;}}const start=performance.now();return {prepared:prepareTile(data,this.terrain),ms:performance.now()-start};}
 async load(key:string){if(this.loaded.has(key)||!this.atlas.tiles[key])return;if(this.pending.has(key))return this.pending.get(key);const task=(async()=>{try{const response=await fetch(`./data/seoul/${key}.json`);if(!response.ok)throw Error(`Tile ${key}: ${response.status}`);const data=await response.json() as TileData;data.renderRoads=data.roads.filter(r=>!this.coreRoadIds.has(r.id));await new Promise<void>(resolve=>requestAnimationFrame(()=>resolve()));if(!this.desired.has(key))return;const built=await this.prepare(data);if(!this.desired.has(key))return;this.workerBuildMs=built.ms;const start=performance.now(),tile=makeTile(data,this.terrain,built.prepared);this.uploadMs=performance.now()-start;const children=[...tile.group.children];tile.group.clear();this.scene.add(tile.group);let bytes=0;for(const child of children){tile.group.add(child);const geometry=(child as T.Mesh).geometry;bytes+=geometry?Object.values(geometry.attributes).reduce((n,a)=>n+a.array.byteLength,0):0;if(bytes>2000000){await new Promise<void>(resolve=>requestAnimationFrame(()=>resolve()));bytes=0;}}if(!this.desired.has(key)){this.loaded.set(key,tile);this.unload(key);return;}this.loaded.set(key,tile);this.syncTrees();this.revision++;this.errors.delete(key);}catch(e){this.errors.set(key,String(e));throw e;}finally{this.pending.delete(key);}})();this.pending.set(key,task);return task;}
 unload(key:string){const tile=this.loaded.get(key);if(!tile)return;tile.group.userData.disposed=true;this.scene.remove(tile.group);tile.group.traverse(o=>{if(o instanceof T.Mesh){if(o instanceof T.InstancedMesh)o.dispose();o.geometry.dispose();const materials=Array.isArray(o.material)?o.material:[o.material];for(const mat of materials){if(mat.userData.aerialRoof)(mat as T.MeshStandardMaterial).map?.dispose();}for(const mat of materials)if(!mat.userData.sharedFoliage&&!mat.userData.sharedPalace&&!mat.userData.sharedRoad&&mat!==roofMat&&!mats.includes(mat as T.MeshStandardMaterial)&&mat!==tile.ground.material)mat.dispose();}});const mat=tile.ground.material as T.MeshStandardMaterial;mat.map?.dispose();mat.dispose();this.loaded.delete(key);this.syncTrees();this.revision++;}
 private syncTrees(){this.forest.sync([...this.loaded.values()].map(t=>t.forest).filter(a=>!!a&&a.length>0));
  // Street and garden trees: species-specific 3D branching models (src/trees.ts), level of detail by distance.
  const tiles=[...this.loaded.values()];
  // A road or building owned by a neighbouring tile can extend over a tree's tile boundary.
  const clearance=[this.coreTreeClearance,...tiles.map(t=>t.treeClearance)];
  this.trees.sync(tiles.map(t=>({trunks:t.trunks,trees:t.treeMatrices,treeColors:t.treeColors})),
   (x,z,pit)=>!onSajikRoad(x,z,pit?1:.5)&&!overlapsJongno(x,z,pit?1:.5)&&clearance.every(index=>index.allows(x,z,pit)),this.authoredTrees);}
 focusTrees(p:Point){this.trees.focus(p.x,p.z);this.forest.focus(p.x,p.z);}
 async ensure(p:Point){const keys=neighbourhood(p,this.atlas.tileSize).filter(k=>this.atlas.tiles[k]);this.desired=new Set(keys);for(const key of this.loaded.keys())if(Math.max(...key.split('_').map((v,i)=>Math.abs(Number(v)-Math.floor((i?p.z:p.x)/this.atlas.tileSize))))>2)this.unload(key);const failures=[];for(const key of keys){try{await this.load(key);}catch(e){failures.push(e);}}for(const key of this.loaded.keys())if(this.loaded.size>12&&!this.desired.has(key))this.unload(key);if(failures.length)throw failures[0];if(keys.some(k=>!this.loaded.has(k)))throw Error('Tile load superseded');}
 ready(p:Point){const size=this.atlas.tileSize;for(const dx of [-100,0,100])for(const dz of [-100,0,100]){const key=tileKey({x:p.x+dx,z:p.z+dz},size);if(this.atlas.tiles[key]&&!this.loaded.has(key))return false;}return !!this.atlas.tiles[tileKey(p,size)];}
 valid(p:Point,r=1.7){if(!this.boundary.some(ring=>inside(p,ring)))return false;const tile=this.loaded.get(tileKey(p,this.atlas.tileSize));if(!tile)return false;const water=tile.data.areas.some(a=>a.kind==='water'&&inside(p,a.ring.map(v=>({x:v[0],z:v[1]})))&&!a.holes?.some(h=>inside(p,h.map(v=>({x:v[0],z:v[1]})))));if(!water)return true;return tile.data.roads.some(road=>road.bridge&&road.points.some((b,i)=>i>0&&distanceSegment(p,{x:road.points[i-1][0],z:road.points[i-1][1]},{x:b[0],z:b[1]})<road.width/2-r));}
 nearby(p:Point,r=100){const out:Obstacle[]=[];for(const tile of this.loaded.values())for(const o of tile.colliders)if(o.maxX>p.x-r&&o.minX<p.x+r&&o.maxZ>p.z-r&&o.minZ<p.z+r)out.push(o);return out;}
}
