import {PANEL_KEY} from './canopies';
import {cutGround} from './ground-cut';
import {aboveGround} from './buried-ways';
import {sungnyemunMaterial} from './sungnyemun-lighting';
import {heritageCourt} from './uijeongbu';
import {terraceVehicleBarrier} from './woldae';
import {onSajikRoad} from './sajik-junction';
import {makeMapoLandmarks} from './mapo-landmarks';
import {addNativeLandmarks} from './native-landmarks';
import {isDeckRoad} from './bridge-kind';
import * as T from 'three';
import {mapFile} from './startup';
import {prepareTile,type PreparedTile,type PackedGeometry} from './tile-geometry';
import {TileWorkerPool,type BuiltTile} from './tile-workers';
import {inflate,unpackTile} from './city-pack';
import {paintGround,paintRoads as strokeRoads,polygon,tileBrush} from './ground-paint';
import {chooseEvictions,planTiles,tileDistance,DESKTOP_PLAN,PHONE_PLAN,type Motion} from './stream-plan';
import {urbanGround} from './materials';
import {drawAerial,aerialEnabled} from './aerial';
import {foliageMaterial,autumnTint} from './vegetation';
import {ForestPool} from './forest';
import {makeRoadDetails} from './roads';
import {Terrain} from './terrain';
import {TreePool,type TreeInstance} from './trees';
import {overlapsJongno} from './jongno-junction';
import {TreeClearance} from './tree-clearance';
import {roofSnow,weatherRoof} from './roofs';
import {settleSnow} from './settled-snow';
import type {LotEdge} from './lots';
import {treeCanopy,facadeTexture,giwa,GIWA_KEY,DDP_KEY,HEDGE_KEY,type Ring,type Road,type Building} from './city';
import {inside,distanceSegment,type Obstacle,type Point} from './simulation';
/** Panels of the noise tunnels: they let the daylight and the view through. */
const clearPanel=()=>new T.MeshStandardMaterial({color:'#b9cccf',roughness:.35,metalness:.1,transparent:true,opacity:.34,depthWrite:false});
export type TileData={edges?:LotEdge[];walks?:number[][];zebras?:number[][];renderRoads?:Road[];key:string;bounds:number[];buildings:Building[];roads:(Road&{bridge?:boolean})[];areas:{ring:Ring;holes?:Ring[];kind:string}[]};
export type Atlas={tileSize:number;bounds:number[];boundary:Ring[];tiles:Record<string,{bytes:number;buildings:number;roads:number}>;counts:Record<string,number>;districts:{name:string;center:number[];ring:Ring}[];roads:Road[];areas:{ring:Ring;kind:string}[]};
export const tileKey=(p:Point,size=1000)=>`${Math.floor(p.x/size)}_${Math.floor(p.z/size)}`;
export function neighbourhood(p:Point,size=1000){const x=Math.floor(p.x/size),z=Math.floor(p.z/size);const keys:string[]=[];for(let dz=-1;dz<=1;dz++)for(let dx=-1;dx<=1;dx++)keys.push(`${x+dx}_${z+dz}`);return keys.sort((a,b)=>{const dist=(k:string)=>{const [xx,zz]=k.split('_').map(Number);return (xx-x)**2+(zz-z)**2;};return dist(a)-dist(b);});}
let mats:T.MeshStandardMaterial[]=[];
// Roof colours come per building from the register-driven palette (green urethane, concrete, tile, metal) as vertex colours.
const roofMat=new T.MeshStandardMaterial({color:'#ffffff',roughness:.92,vertexColors:true});
weatherRoof(roofMat);
/** Flat roofs hold snow longest. */
export function setRoofSnow(cover:number){roofSnow.value=Math.max(0,Math.min(1,cover))*.85;}
/** Roofs once the tile's aerial photo is in: low roofs show the photographed roof, tall towers keep their palette colour. */
function aerialRoofMaterial(map:T.Texture){const m=new T.MeshStandardMaterial({color:'#ffffff',roughness:.9,vertexColors:true,map});m.userData.aerialRoof=true;
 m.onBeforeCompile=sh=>{sh.uniforms.uRoofSnow=roofSnow;sh.fragmentShader='uniform float uRoofSnow;\n'+sh.fragmentShader.replace('#include <map_fragment>','if(vMapUv.x>=0.0){vec4 aerial=texture2D(map,vMapUv);diffuseColor.rgb*=aerial.rgb*1.08;}').replace('#include <color_fragment>','#if defined(USE_COLOR)\n if(vMapUv.x<0.0)diffuseColor.rgb*=vColor;\n#endif\n diffuseColor.rgb=mix(diffuseColor.rgb,vec3(.78,.8,.84),uRoofSnow);');};
 m.customProgramCacheKey=()=>'aerial-roof';return m;}
/** Ground pixels per tile side. */
export const groundResolution=()=>matchMedia('(pointer:coarse)').matches?1024:2048;
const PREVIEW=256;
/** The video card keeps the only copy once a buffer has been uploaded. */
function release(g:T.BufferGeometry){const free=function(this:T.BufferAttribute){(this as {array:unknown}).array=EMPTY;};for(const a of Object.values(g.attributes))(a as T.BufferAttribute).onUpload(free);g.index?.onUpload(free);return g;}
const EMPTY=new Float32Array(0);
function unpack(p:PackedGeometry){const g=new T.BufferGeometry();g.setAttribute('position',new T.BufferAttribute(p.position,3));g.setAttribute('normal',new T.BufferAttribute(p.normal,3));if(p.uv)g.setAttribute('uv',new T.BufferAttribute(p.uv,2));if(p.gateLocal)g.setAttribute('gateLocal',new T.BufferAttribute(p.gateLocal,3));if(p.windowPlan)g.setAttribute('windowPlan',new T.BufferAttribute(p.windowPlan,3));if(p.color)g.setAttribute('color',new T.BufferAttribute(p.color,3));if(p.index)g.setIndex(new T.BufferAttribute(p.index,1));g.computeBoundingSphere();return g;}
export function makeTile(data:TileData,terrain:Terrain,payload?:PreparedTile,painted?:{ground?:ImageBitmap;preview?:ImageBitmap}){if(!mats.length)mats=Array.from({length:6},(_,i)=>{const m=facadeTexture(i);m.vertexColors=true;return m;});const group=new T.Group(),colliders:Obstacle[]=[];const [x0,z0,x1,z1]=data.bounds;const [width,depth]=[x1-x0,z1-z0];
 const roads=data.roads.filter(r=>!isDeckRoad(r)),bitmap=aerialEnabled()?undefined:painted?.ground;
 let tex:T.Texture,preview:CanvasImageSource,canvas!:HTMLCanvasElement,c!:CanvasRenderingContext2D;
 if(bitmap){tex=new T.Texture(bitmap);tex.flipY=false;tex.generateMipmaps=true;tex.minFilter=T.LinearMipmapLinearFilter;tex.needsUpdate=true;preview=painted!.preview??bitmap;
  // The painted picture is only needed until it is on the video card.
  tex.onUpdate=()=>{if(preview!==bitmap)bitmap.close();tex.onUpdate=null as never;};}
 else{canvas=document.createElement('canvas');canvas.width=canvas.height=groundResolution();c=canvas.getContext('2d')!;tileBrush(c,data.bounds,canvas.width);paintGround(c,data);tex=new T.CanvasTexture(canvas);preview=canvas;}
 tex.colorSpace=T.SRGBColorSpace;tex.anisotropy=4;const paintRoads=()=>strokeRoads(c,roads);
 const ground=new T.Mesh(new T.PlaneGeometry(x1-x0,z1-z0,width/50,depth/50),cutGround(urbanGround(tex)));ground.geometry.rotateX(-Math.PI/2);if(bitmap){const uv=ground.geometry.getAttribute('uv');for(let i=0;i<uv.count;i++)uv.setY(i,1-uv.getY(i));}const pos=ground.geometry.getAttribute('position');for(let i=0;i<pos.count;i++)pos.setY(i,terrain.height(pos.getX(i)+(x0+x1)/2,pos.getZ(i)+(z0+z1)/2));ground.geometry.computeVertexNormals();ground.position.set((x0+x1)/2,.04,(z0+z1)/2);ground.receiveShadow=true;group.add(ground);
 const prepared=payload||prepareTile(data,terrain),streets=makeRoadDetails([],()=>0,false,prepared.roads,false,prepared.shade);for(const mesh of [...streets.children]){streets.remove(mesh);release((mesh as T.Mesh).geometry);group.add(mesh);}colliders.push(...prepared.colliders);
 for(let i=0;i<prepared.walls.length;i++){const g=prepared.walls[i];if(!g)continue;const mesh=new T.Mesh(release(unpack(g)),mats[Math.floor(i/prepared.wallChunks)]);mesh.castShadow=mesh.receiveShadow=true;group.add(mesh);}
 const roofMeshes:T.Mesh[]=[];for(const r of prepared.roofs){if(!r)continue;const mesh=new T.Mesh(release(unpack(r)),roofMat);mesh.receiveShadow=true;group.add(mesh);roofMeshes.push(mesh);}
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
 for(const part of prepared.palace){const mat=part.geometry.gateLocal?settleSnow(sungnyemunMaterial(part.color),'roof'):part.color===GIWA_KEY?giwa():part.color===PANEL_KEY?clearPanel():part.color===DDP_KEY?new T.MeshStandardMaterial({color:'#c4c9cd',roughness:.32,metalness:.75}):settleSnow(new T.MeshStandardMaterial({color:part.color,roughness:.86}),part.color===HEDGE_KEY?'hedge':'roof');const mesh=new T.Mesh(unpack(part.geometry),mat);if(part.geometry.gateLocal)mesh.name='Sungnyemun gate';mesh.castShadow=part.color!==PANEL_KEY;mesh.receiveShadow=true;const reach=SMALL.get(part.color);if(reach&&!part.geometry.gateLocal)mesh.userData.reach=reach;group.add(mesh);}

 const mapo=makeMapoLandmarks(data.buildings,terrain);if(mapo.children.length)group.add(mapo);
 addNativeLandmarks(group,data.buildings,terrain,data.bounds);
 const treeClearance=new TreeClearance(data.roads,colliders);
 return {group,colliders,data,ground,preview,treeClearance,treeMatrices:prepared.trees,treeColors:prepared.treeColors,trunks:prepared.trunks,forest:prepared.forest};
}
/** Hedges, shrubs and their kerbs stand knee high: past these distances (m) they are smaller than a pixel or two. */
const SMALL=new Map([[HEDGE_KEY,420],[0x3b5530,420],[0xa9a69c,320],[0x4a4f2e,420],[0x5e5b37,420]]);
type Loaded=ReturnType<typeof makeTile>&{bytes?:number};
const nextFrame=()=>new Promise<void>(resolve=>requestAnimationFrame(()=>resolve()));
const geometryBytes=(o:T.Object3D)=>{const g=(o as T.Mesh).geometry as T.BufferGeometry|undefined;return g?Object.values(g.attributes).reduce((n,a)=>n+a.array.byteLength,g.index?.array.byteLength??0):0;};
/** How much city to hold and how hard to work for it. */
export type StreamLimits={plan:typeof DESKTOP_PLAN;tiles:number;bytes:number;workers:number;downloads:number;upload:number};
export function streamLimits(coarse:boolean,cores=4,memory=8):StreamLimits{
 if(coarse||memory<=4)return {plan:PHONE_PLAN,tiles:6,bytes:220e6,workers:1,downloads:3,upload:600e3};
 return {plan:DESKTOP_PLAN,tiles:14,bytes:600e6,workers:Math.max(1,Math.min(3,Math.floor(cores/3))),downloads:6,upload:2e6};
}
export class CityStream {
 /** Counts every tile that comes or goes. */
 revision=0;/** The same, for tiles within 450 m and 1000 m of the player: what stands nearby need not be rebuilt for a street a kilometre away. */nearRevision=0;midRevision=0;
 loaded=new Map<string,Loaded>();pending=new Map<string,Promise<void>>();errors=new Map<string,string>();desired=new Set<string>();
 boundary:Point[][];private workers?:TileWorkerPool;forest:ForestPool;trees:TreePool;workerBuildMs=0;uploadMs=0;
 private coreRoadIds:Set<number>;
 private coreTreeClearance:TreeClearance;
 private at:Point={x:0,z:0};private planned=0;private plannedIn='';private retryAt=new Map<string,number>();private held=0;
 readonly limits:StreamLimits;
 constructor(public scene:T.Scene,public atlas:Atlas,public terrain:Terrain,coreRoads:Road[]|Set<number>=[],coreColliders:Obstacle[]=[],private authoredTrees:TreeInstance[]=[]){
  const roads=Array.isArray(coreRoads)?coreRoads:[];
  this.coreRoadIds=coreRoads instanceof Set?coreRoads:new Set(roads.map(r=>r.id));
  this.coreTreeClearance=new TreeClearance(roads,[...coreColliders,heritageCourt,terraceVehicleBarrier]);
  const device=typeof navigator==='undefined'?undefined:navigator as Navigator&{deviceMemory?:number};
  this.limits=streamLimits(typeof matchMedia!=='undefined'&&matchMedia('(pointer:coarse)').matches,device?.hardwareConcurrency,device?.deviceMemory);
  this.forest=new ForestPool(scene);this.trees=new TreePool(scene);if(typeof Worker!=='undefined'){try{this.workers=new TileWorkerPool(terrain.data,this.limits.workers);}catch{this.workers=undefined;}}this.boundary=atlas.boundary.map(r=>r.map(v=>({x:v[0],z:v[1]})));}
 async prepare(data:TileData):Promise<BuiltTile>{if(this.workers){try{return await this.workers.build(data);}catch{this.workers.dispose();this.workers=undefined;}}const start=performance.now();return {prepared:prepareTile(data,this.terrain),ms:performance.now()-start};}
 /** Bridge meshes, built away from the driving thread where possible. */
 async decks(roads:Road[]){try{return await this.workers?.decks(roads);}catch{return undefined;}}
 /** Packages seen recently, still zipped: turning around costs no download. */
 private zipped=new Map<string,ArrayBuffer>();
 private async fetchPackage(key:string){
  let bytes=this.zipped.get(key);if(bytes)this.zipped.delete(key);
  else{const response=await mapFile(`./data/city/${key}.bin`);if(!response.ok)throw Error(`Tile ${key}: ${response.status}`);bytes=await response.arrayBuffer();}
  this.zipped.set(key,bytes);if(this.zipped.size>96)this.zipped.delete(this.zipped.keys().next().value!);return bytes;
 }
 private async open(key:string):Promise<{data:TileData;built:BuiltTile}|undefined>{
  const bytes=await this.fetchPackage(key);if(!this.desired.has(key))return;
  let built:BuiltTile|undefined;
  if(this.workers)try{built=await this.workers.open(bytes.slice(0),{skip:[...this.coreRoadIds],resolution:groundResolution(),preview:PREVIEW});}catch{this.workers.dispose();this.workers=undefined;}
  const data=unpackTile(built?.raw??await inflate(bytes));data.renderRoads=aboveGround(data.roads.filter(r=>!this.coreRoadIds.has(r.id)));
  return {data,built:built??await this.prepare(data)};
 }
 /** Tiles join the scene one at a time, a few megabytes per frame. */
 private joining:Promise<unknown>=Promise.resolve();
 private join(key:string,data:TileData,built:BuiltTile){return this.joining=this.joining.catch(()=>{}).then(async()=>{
  const discard=()=>{built.ground?.close();built.preview?.close();};
  if(!this.desired.has(key))return discard();
  await nextFrame();this.workerBuildMs=built.ms;const start=performance.now(),tile:Loaded=makeTile(data,this.terrain,built.prepared,built);if(tile.preview!==built.preview)discard();this.uploadMs=performance.now()-start;
  const children=[...tile.group.children];tile.group.clear();this.scene.add(tile.group);let bytes=0;tile.bytes=(built.ground||built.preview?groundResolution()**2*5.4:groundResolution()**2*9.4);
  for(const child of children){const size=geometryBytes(child);if(bytes&&bytes+size>this.limits.upload){await nextFrame();bytes=0;}tile.group.add(child);bytes+=size+(child===tile.ground?1e6:0);tile.bytes+=size;}
  await nextFrame();this.loaded.set(key,tile);this.errors.delete(key);
  if(!this.desired.has(key)){this.unload(key);return;}
  this.syncTrees();this.changed(key);
 });}
 private changed(key:string){this.revision++;const d=tileDistance(key,this.at,this.atlas.tileSize);if(d<450)this.nearRevision++;if(d<1000)this.midRevision++;}
 async load(key:string){if(this.loaded.has(key)||!this.atlas.tiles[key])return;const waiting=this.pending.get(key);if(waiting)return waiting;
  const task=(async()=>{try{const opened=await this.open(key);if(opened)await this.join(key,opened.data,opened.built);}catch(e){this.errors.set(key,String(e));throw e;}finally{this.pending.delete(key);}})();this.pending.set(key,task);return task;}
 unload(key:string){const tile=this.loaded.get(key);if(!tile)return;tile.group.userData.disposed=true;this.scene.remove(tile.group);tile.group.traverse(o=>{if(o instanceof T.Mesh){if(o instanceof T.InstancedMesh)o.dispose();o.geometry.dispose();const materials=Array.isArray(o.material)?o.material:[o.material];for(const mat of materials){if(mat.userData.aerialRoof)(mat as T.MeshStandardMaterial).map?.dispose();}for(const mat of materials)if(!mat.userData.sharedFoliage&&!mat.userData.sharedPalace&&!mat.userData.sharedRoad&&mat!==roofMat&&!mats.includes(mat as T.MeshStandardMaterial)&&mat!==tile.ground.material)mat.dispose();}});const mat=tile.ground.material as T.MeshStandardMaterial;mat.map?.dispose();mat.dispose();if(typeof ImageBitmap!=='undefined'&&tile.preview instanceof ImageBitmap)tile.preview.close();this.loaded.delete(key);this.syncTrees();this.changed(key);}
 private syncTrees(){this.forest.sync([...this.loaded.values()].map(t=>t.forest).filter(a=>!!a&&a.length>0));
  // Street and garden trees: species-specific 3D branching models (src/trees.ts), level of detail by distance.
  const tiles=[...this.loaded.values()];
  // A road or building owned by a neighbouring tile can extend over a tree's tile boundary. Each pair of tiles is compared once.
  const clearance=[this.coreTreeClearance,...tiles.map(t=>t.treeClearance)].filter(Boolean),answers=clearance.map(c=>this.clearanceAnswers(c));
  this.trees.sync(tiles.map(t=>({trunks:t.trunks,trees:t.treeMatrices,treeColors:t.treeColors})),
   (x,z,pit)=>!onSajikRoad(x,z,pit?1:.5)&&!overlapsJongno(x,z,pit?1:.5)&&answers.every(allows=>allows(x,z,pit)),this.authoredTrees);}
 private answers=new WeakMap<TreeClearance,(x:number,z:number,pit:number)=>boolean>();
 private clearanceAnswers(index:TreeClearance){let f=this.answers.get(index);if(!f){const known=new Map<number,boolean>();f=(x,z,pit)=>{if(!index.covers(x,z))return true;const k=(Math.round((x+30000)*100)*8e6+Math.round((z+30000)*100))*2+(pit?1:0);let v=known.get(k);if(v===undefined)known.set(k,v=index.allows(x,z,pit));return v;};this.answers.set(index,f);}return f;}
 focusTrees(p:Point){this.trees.focus(p.x,p.z);this.forest.focus(p.x,p.z);}
 /** Everything within `radius` of a place, for the start of a trip. Farther streets follow while driving. */
 async ensure(p:Point,radius=Infinity){
  this.held++;
  try{this.at={x:p.x,z:p.z};const size=this.atlas.tileSize,keys=neighbourhood(p,size).filter(k=>this.atlas.tiles[k]&&tileDistance(k,p,size)<=radius);this.desired=new Set(keys);
   for(const key of [...this.loaded.keys()])if(Math.max(...key.split('_').map((v,i)=>Math.abs(Number(v)-Math.floor((i?p.z:p.x)/size))))>2)this.unload(key);
   const results=await Promise.allSettled(keys.map(key=>this.load(key)));
   for(const key of [...this.loaded.keys()])if(this.loaded.size>12&&!this.desired.has(key))this.unload(key);
   for(const r of results)if(r.status==='rejected')throw r.reason;
   if(keys.some(k=>!this.loaded.has(k)))throw Error('Tile load superseded');
  }finally{this.held--;}
 }
 /** Call every frame. Fetches what the car will reach next, nearest first, and lets go of what it left behind. */
 follow(p:Point,motion:Motion,now:number){
  this.at={x:p.x,z:p.z};if(this.held)return;const key=tileKey(p,this.atlas.tileSize);if(now-this.planned<250&&key===this.plannedIn)return;this.planned=now;this.plannedIn=key;
  for(const t of this.loaded.values())for(const o of t.group.children)if(o.userData.reach){const s=(o as T.Mesh).geometry.boundingSphere!;o.visible=Math.hypot(s.center.x-p.x,s.center.z-p.z)-s.radius<o.userData.reach;}
  const plan=planTiles(p,motion,k=>!!this.atlas.tiles[k],{...this.limits.plan,size:this.atlas.tileSize}).slice(0,this.limits.tiles);
  this.desired=new Set(plan.map(t=>t.key));
  const drop=chooseEvictions([...this.loaded].map(([k,t])=>[k,t.bytes??0] as const),plan,p,{tiles:this.limits.tiles,bytes:this.limits.bytes,keep:this.limits.plan.around+350},this.atlas.tileSize);
  // One tile at a time leaves as well.
  if(drop.length)this.unload(drop[0]);
  for(const {key} of plan){if(this.pending.size>=this.limits.downloads)break;if(this.loaded.has(key)||this.pending.has(key)||(this.retryAt.get(key)??0)>now)continue;
   void this.load(key).then(()=>this.retryAt.delete(key),()=>this.retryAt.set(key,now+4000));}
 }
 ready(p:Point){const size=this.atlas.tileSize;for(const dx of [-100,0,100])for(const dz of [-100,0,100]){const key=tileKey({x:p.x+dx,z:p.z+dz},size);if(this.atlas.tiles[key]&&!this.loaded.has(key))return false;}return !!this.atlas.tiles[tileKey(p,size)];}
 /** Most of the city is far from the outline and from water. Those 20 m cells are answered once; only the rest is worked out per question. */
 private cells=new WeakMap<object,{water:{ring:Point[];holes:Point[][]}[];known:Map<number,boolean|null>}>();
 valid(p:Point,r=1.7){
  const tile=this.loaded.get(tileKey(p,this.atlas.tileSize));if(!tile)return false;
  let memo=this.cells.get(tile);if(!memo){const points=(ring:number[][])=>ring.map(v=>({x:v[0],z:v[1]}));this.cells.set(tile,memo={water:tile.data.areas.filter(a=>a.kind==='water').map(a=>({ring:points(a.ring),holes:(a.holes??[]).map(points)})),known:new Map()});}
  const {water,known}=memo,wet=(q:Point)=>water.some(a=>inside(q,a.ring)&&!a.holes.some(h=>inside(q,h))),within=(q:Point)=>this.boundary.some(ring=>inside(q,ring));
  const cx=Math.floor(p.x/20),cz=Math.floor(p.z/20),key=cx*1e5+cz;let answer=known.get(key);
  if(answer===undefined){
   const x=cx*20,z=cz*20,crossed=(ring:Point[])=>ring.some((a,i)=>{const b=ring[(i+1)%ring.length];return Math.max(a.x,b.x)>=x&&Math.min(a.x,b.x)<=x+20&&Math.max(a.z,b.z)>=z&&Math.min(a.z,b.z)<=z+20;}),middle={x:x+10,z:z+10};
   answer=this.boundary.some(crossed)?null:!within(middle)?false:water.some(a=>crossed(a.ring)||a.holes.some(crossed))||wet(middle)?null:true;known.set(key,answer);
  }
  if(answer!==null)return answer;
  if(!within(p))return false;if(!wet(p))return true;return tile.data.roads.some(road=>road.bridge&&road.points.some((b,i)=>i>0&&distanceSegment(p,{x:road.points[i-1][0],z:road.points[i-1][1]},{x:b[0],z:b[1]})<road.width/2-r));
 }
 nearby(p:Point,r=100){const out:Obstacle[]=[];for(const tile of this.loaded.values())for(const o of tile.colliders)if(o.maxX>p.x-r&&o.minX<p.x+r&&o.maxZ>p.z-r&&o.minZ<p.z+r)out.push(o);return out;}
}
