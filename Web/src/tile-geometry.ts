import {isOpenRoof,openRoof} from './canopies';
import {westSidewalkPit} from './jongno-junction';
import {SUNGNYEMUN_ID,isSungnyemunPart} from './sungnyemun-layout';
import {buildingWindowPlan} from './window-lighting';
import {KYOBO_ID} from './kyobo-entrance';
import {isGojongPart} from './gojong-layout';
import {isMapoLandmark} from './mapo-landmarks';
import {isNativeSite,nativeColliders} from './native-sites';
import * as T from 'three';
import {siteFence} from './site-fence';
import {mergeGeometries} from 'three/addons/utils/BufferGeometryUtils.js';
import {Batch,shrubBeds,hanokWalls,DDP_IDS,isElevatedStation,elevatedStation,isModernHanok,ddpBuilding,hedgeRing,hanok,cityGate,parcOneFrame,PARC1_TOWERS,isHanok,hanokHouse,roofColor,wallTint,buildingStyle,facadeGeometry} from './city';
import {inside,distanceSegment,obstacle,type Obstacle} from './simulation';
import {replacementHeight} from './landmarks';
import {roadGeometry,shadeRoads} from './roads';
import {isDeckRoad} from './bridge-kind';
import type {TileData} from './streaming';
import {Terrain} from './terrain';
export type PackedGeometry={position:Float32Array;normal:Float32Array;uv?:Float32Array;color?:Float32Array;windowPlan?:Float32Array;gateLocal?:Float32Array;index?:Uint32Array};
function pack(g:T.BufferGeometry):PackedGeometry{const result={gateLocal:g.getAttribute('gateLocal')?.array as Float32Array|undefined,windowPlan:g.getAttribute('windowPlan')?.array as Float32Array|undefined,position:g.getAttribute('position').array as Float32Array,normal:g.getAttribute('normal').array as Float32Array,uv:g.getAttribute('uv')?.array as Float32Array|undefined,color:g.getAttribute('color')?.array as Float32Array|undefined,index:g.index?new Uint32Array(g.index.array):undefined};g.dispose();return result;}
/** CPU-only, DOM-free geometry and collider construction, shared by worker and fallback. */
export function prepareTile(data:TileData,terrain:Terrain){const [x0,z0,x1,z1]=data.bounds;const colliders:Obstacle[]=[];
 // Buildings are batched per 500 m chunk (2×2 per tile) rather than per tile, so the camera and the shadow map skip chunks that are
 // out of view instead of drawing a whole square kilometre of buildings.
 const CH=2,cellOf=(ring:number[][])=>{let sx=0,sz=0;for(const p of ring){sx+=p[0];sz+=p[1];}const cx=Math.min(CH-1,Math.max(0,Math.floor((sx/ring.length-x0)/(x1-x0)*CH))),cz=Math.min(CH-1,Math.max(0,Math.floor((sz/ring.length-z0)/(z1-z0)*CH)));return cz*CH+cx;};
 const traditionals=Array.from({length:CH*CH},()=>new Batch());let traditional=traditionals[0];const sungnyemun=new Batch();const walls:T.BufferGeometry[][]=Array.from({length:6*CH*CH},()=>[]),roofChunks:T.BufferGeometry[][]=Array.from({length:CH*CH},()=>[]);let roofs=roofChunks[0];
 colliders.push(...nativeColliders(data.bounds,(x,z)=>terrain.height(x,z)));
 shrubBeds(traditionals[0],data.areas,(px,pz)=>terrain.height(px,pz));
 hanokWalls(traditionals[0],data.buildings.filter(b=>b.ring.length>=3&&isHanok(b)),data.roads,(px,pz)=>terrain.height(px,pz));
 for(const b of data.buildings){if(b.ring.length<3||b.id===KYOBO_ID||isSungnyemunPart(b.id)||isGojongPart(b.id))continue;
 if(isMapoLandmark(b.id)){
  if(String(b.id)!=='r9176866-0')colliders.push({...obstacle(b.ring.map(([x,z])=>({x,z}))),height:terrain.height(b.ring[0][0],b.ring[0][1])+b.height,holes:b.holes?.map(r=>r.map(([x,z])=>({x,z})))});
  continue;
 }
 if(isNativeSite(b.id)){colliders.push({...obstacle(b.ring.map(([x,z])=>({x,z}))),height:Math.max(...b.ring.map(p=>terrain.height(p[0],p[1])))+b.height});continue;}
 if(b.type==='construction'){siteFence(traditionals[cellOf(b.ring)],b.fenceLines??[],(x,z)=>terrain.height(x,z),colliders);continue;}
 if(replacementHeight(String(b.id))!){colliders.push({...obstacle(b.ring.map(p=>({x:p[0],z:p[1]}))),height:terrain.height(b.ring[0][0],b.ring[0][1])+replacementHeight(String(b.id))!});continue;}const cell=cellOf(b.ring);traditional=traditionals[cell];roofs=roofChunks[cell];const index=buildingStyle(b)*CH*CH+cell;if(b.type==='apartments'&&b.height>=25)hedgeRing(traditional,b.ring,Math.min(...b.ring.map(p=>terrain.height(p[0],p[1]))));
 const base=Math.min(...b.ring.map(p=>terrain.height(p[0],p[1]))),top=Math.max(...b.ring.map(p=>terrain.height(p[0],p[1])))+b.height;if(PARC1_TOWERS.has(String(b.id)))parcOneFrame(traditional,b.ring,top-b.height,b.height);if(b.type==='city_gate'&&!(b.holes?.length)){const lit=String(b.id)===SUNGNYEMUN_ID;cityGate(lit?sungnyemun:traditional,b.ring,base,lit);colliders.push({...obstacle(b.ring.map(p=>({x:p[0],z:p[1]}))),height:top+10});continue;}if(isElevatedStation(b,data.roads)){elevatedStation(traditional,b.ring,base,b.height,data.roads,(x,z)=>terrain.height(x,z));continue;}if(isOpenRoof(b)){openRoof(traditional,b,data.roads,(x,z)=>terrain.height(x,z));continue;}if(DDP_IDS.has(String(b.id))){ddpBuilding(traditional,b.ring,b.holes,base,b.height);colliders.push({...obstacle(b.ring.map(p=>({x:p[0],z:p[1]}))),height:top+2});continue;}if(isHanok(b)){hanokHouse(traditional,b.ring,b.holes,base,isModernHanok(b)?2:1);colliders.push({...obstacle(b.ring.map(p=>({x:p[0],z:p[1]}))),height:base+6,holes:b.holes?.map(r=>r.map(p=>({x:p[0],z:p[1]})))});continue;}if(b.palace&&!(b.holes?.length)){const xs=b.ring.map(p=>p[0]),zs=b.ring.map(p=>p[1]),minx=Math.min(...xs),maxx=Math.max(...xs),minz=Math.min(...zs),maxz=Math.max(...zs);hanok(traditional,(minx+maxx)/2,(minz+maxz)/2,maxx-minx,maxz-minz,Math.min(8,b.height),false,base);colliders.push({...obstacle(b.ring.map(p=>({x:p[0],z:p[1]}))),height:top+4});continue;}
 const tint=wallTint(b,buildingStyle(b)),tinted=(g:T.BufferGeometry)=>{const n=g.getAttribute('position').count,c=new Float32Array(n*3);for(let i=0;i<n;i++){c[i*3]=tint[0];c[i*3+1]=tint[1];c[i*3+2]=tint[2];}g.setAttribute('color',new T.BufferAttribute(c,3));return g;};const plan=buildingWindowPlan(b,base,top-base),rows=Math.round((top-base-.3)*plan[2]);
 walls[index].push(tinted(facadeGeometry(b.ring,top-base,rows,buildingStyle(b)===1,plan).translate(0,base,0)));
 for(const hole of b.holes||[])walls[index].push(tinted(facadeGeometry(hole,top-base,rows,false,plan).translate(0,base,0)));
 const shape=new T.Shape(b.ring.map(p=>new T.Vector2(p[0],-p[1])));shape.holes=(b.holes||[]).map(r=>new T.Path(r.map(p=>new T.Vector2(p[0],-p[1]))));const g=new T.ShapeGeometry(shape);g.rotateX(-Math.PI/2);g.translate(0,top,0);g.deleteAttribute('uv');{// Aerial-photo coordinates for low roofs; tall towers (whose roofs lean off their footprint in aerial photos) keep the palette (uv −1).
 const P=g.getAttribute('position'),uv=new Float32Array(P.count*2),low=b.height<=24;for(let i=0;i<P.count;i++){uv[i*2]=low?(P.getX(i)-x0)/(x1-x0):-1;uv[i*2+1]=low?1-(P.getZ(i)-z0)/(z1-z0):-1;}g.setAttribute('uv',new T.BufferAttribute(uv,2));}const rc=new T.Color(roofColor(b)),cols=new Float32Array(g.getAttribute('position').count*3);for(let i=0;i<cols.length;i+=3){cols[i]=rc.r;cols[i+1]=rc.g;cols[i+2]=rc.b;}g.setAttribute('color',new T.BufferAttribute(cols,3));roofs.push(g);
 if(!['roof','bridge','carport'].includes(b.type))colliders.push({...obstacle(b.ring.map(p=>({x:p[0],z:p[1]}))),height:top,holes:b.holes?.map(r=>r.map(p=>({x:p[0],z:p[1]})))});
 }
 const packedWalls=walls.map(gs=>{if(!gs.length)return null;const g=mergeGeometries(gs);const packed=pack(g);gs.forEach(g=>g.dispose());return packed;});
 const packedRoofs=roofChunks.map(rs=>{if(!rs.length)return null;const packed=pack(mergeGeometries(rs));rs.forEach(g=>g.dispose());return packed;});
 const traditionalGroup=new T.Group();for(const b of traditionals)b.flush(traditionalGroup);sungnyemun.flush(traditionalGroup);
 const palace=traditionalGroup.children.map(o=>{const mesh=o as T.Mesh;return {geometry:pack(mesh.geometry),color:(mesh.material as T.MeshStandardMaterial).color.getHex()};});
 // Place a bounded number of trees within mapped green areas, avoiding roads and buildings.
 const greens=data.areas.filter(a=>['forest','wood','park','garden','grass'].includes(a.kind));const trees:T.Matrix4[]=[];
 // Every tree stands on a trunk: [x, groundY, z, trunkHeight, girth, pit, species]. Crowns start ~2.5 m up, where pruned
 // street and park trees branch, instead of floating as leaf clouds. pit=1 marks a sidewalk tree pit grate (가로수 보호판).
 const trunks:number[]=[];
 const plant=(x:number,z:number,h:number,k:number)=>{const g=terrain.height(x,z),s=h*.42;trees.push(new T.Matrix4().compose(new T.Vector3(x,g+h-.95*s,z),new T.Quaternion().setFromAxisAngle(new T.Vector3(0,1,0),(x*.37+z*.71)%6.28),new T.Vector3(s,s,s)));trunks.push(x,g,z,h*.68,.62+((x*z)%1+1)%1*.22,0,k);};let seed=Math.abs(Math.round(x0*7+z0*11))+1;const random=()=>{seed=(seed*16807)%2147483647;return seed/2147483647;};const aerial=(data as {trees?:number[][]}).trees;
 // Trees detected in the aerial photo (scripts/trees_from_aerial.py) stand where real canopy is; without them, scatter inside mapped greens.
 if(aerial){const near=(x:number,z:number,pad:number)=>data.roads.some(r=>r.points.some((v,j)=>j>0&&Math.abs(v[0]-x)<200&&Math.abs(v[1]-z)<200&&distanceSegment({x,z},{x:v[0],z:v[1]},{x:r.points[j-1][0],z:r.points[j-1][1]})<r.width/2+pad));
  for(const [x,z,h] of aerial){if(colliders.some(o=>x>o.minX-1.5&&x<o.maxX+1.5&&z>o.minZ-1.5&&z<o.maxZ+1.5))continue;if(near(x,z,1.2))continue;plant(x,z,h,6);}}
 const treeColors:number[]=[];for(let i=0;i<trees.length;i++)treeColors.push(1,1,1);
 // Registered street trees (서울시 가로수 위치정보) by species: crown radius, crown height (m) and a tint over the season colour.
 const SPECIES:[number,number,number,number,number][]=[[2.3,7.5,1.08,1.03,.8],[4.6,8.5,.96,.98,.9],[4.4,7,.9,.98,.86],[3.1,5,1.02,.93,.92],[2.8,5.5,.95,1,.95],[2.4,5.5,.62,.86,.62],[3,6,1,1,1],[1.45,3.0,.95,1.0,.87],[2.6,5.4,.94,1,.88],[3.35,6,.91,.97,.87],[4.5,8.5,.9,.98,.87]];
 // Road segments binned on a 20 m grid so each tree-pit grate can be squared to its street (pit field = 1 + yaw).
 const segBins=new Map<string,number[]>();for(const r of data.roads)for(let j=1;j<r.points.length;j++){const [ax,az]=r.points[j-1],[bx,bz]=r.points[j];for(let gx=Math.floor(Math.min(ax,bx)/20)-1;gx<=Math.floor(Math.max(ax,bx)/20)+1;gx++)for(let gz=Math.floor(Math.min(az,bz)/20)-1;gz<=Math.floor(Math.max(az,bz)/20)+1;gz++){const key=gx+'_'+gz;let b=segBins.get(key);if(!b)segBins.set(key,b=[]);b.push(ax,az,bx,bz);}}
 const streetYaw=(x:number,z:number)=>{const b=segBins.get(Math.floor(x/20)+'_'+Math.floor(z/20));let best=Infinity,yaw=0;if(b)for(let i=0;i<b.length;i+=4){const d=distanceSegment({x,z},{x:b[i],z:b[i+1]},{x:b[i+2],z:b[i+3]});if(d<best){best=d;yaw=Math.atan2(b[i+3]-b[i+1],b[i+2]-b[i]);}}return ((yaw%(Math.PI/2))+Math.PI/2)%(Math.PI/2);};
 // The register also covers landscaped beds. Negative pit values preserve their
 // register provenance in the worker payload without implying a metal grate.
 const planting=data.areas.filter(a=>['grass','wood','forest','garden','scrub'].includes(a.kind)).map(a=>({...obstacle(a.ring.map(([x,z])=>({x,z}))),holes:a.holes?.map(r=>r.map(([x,z])=>({x,z})))}));
 for(const [surveyX,surveyZ,k] of (data as {streetTrees?:number[][]}).streetTrees||[]){
  const paved=westSidewalkPit(surveyX,surveyZ),x=paved?.x??surveyX,z=paved?.z??surveyZ;
  const [r,h,cr,cg,cb]=SPECIES[k]??SPECIES[6],v=.88+(Math.abs(Math.round(x*7+z*13))%25)/100;
  const soil=planting.some(a=>x>=a.minX&&x<=a.maxX&&z>=a.minZ&&z<=a.maxZ&&inside({x,z},a.ring)&&!a.holes?.some(h=>inside({x,z},h)));
  const g=terrain.height(x,z),sy=h*v*.5,base=k===7?.62:k===8?1.35:2.5;
  trees.push(new T.Matrix4().compose(new T.Vector3(x,g+base+.55*sy,z),new T.Quaternion().setFromAxisAngle(new T.Vector3(0,1,0),(x*.37+z*.71)%6.28),new T.Vector3(r*v,sy,r*v)));
  treeColors.push(cr,cg,cb);trunks.push(x,g,z,base+.75*sy,k===1||k===2?1.25:k===3?.9:1,paved?.pit??(soil?-1:1+streetYaw(x,z)),k);
 }
 for(let i=0;!aerial&&i<450&&trees.length<180;i++){const x=x0+random()*(x1-x0),z=z0+random()*(z1-z0),p={x,z};if(!greens.some(a=>inside(p,a.ring.map(v=>({x:v[0],z:v[1]})))))continue;if(colliders.some(o=>x>o.minX-3&&x<o.maxX+3&&z>o.minZ-3&&z<o.maxZ+3))continue;if(data.roads.some(r=>r.points.some((v,j)=>j>0&&distanceSegment(p,{x:v[0],z:v[1]},{x:r.points[j-1][0],z:r.points[j-1][1]})<r.width/2+4)))continue;plant(x,z,6+random()*5,6);}const roads=roadGeometry((data.renderRoads??data.roads).filter(r=>!isDeckRoad(r)),(x,z)=>terrain.height(x,z)),roadArrays={asphalt:new Float32Array(roads.asphalt),white:new Float32Array(roads.white),yellow:new Float32Array(roads.yellow),blue:new Float32Array(roads.blue)};return {walls:packedWalls,wallChunks:CH*CH,roofs:packedRoofs,palace,trees:new Float32Array(trees.flatMap(m=>m.elements)),trunks:new Float32Array(trunks),treeColors:new Float32Array([...treeColors,...new Array(Math.max(0,trees.length*3-treeColors.length)).fill(1)]),forest:forestPlacements(data,terrain,colliders),colliders,roads:roadArrays,shade:shadeRoads(roadArrays)};
}
export type PreparedTile=ReturnType<typeof prepareTile>;

type XZ={x:number;z:number};
const WOOD=new Set(['forest','wood','scrub']);
/** Hillside forest: dense jittered placements on mapped woodland, mountain parks and steep high ground.
 * Returns packed [x, y, z, height, kind] with kind 0 = pine, 1 = broadleaf. Roads, buildings and water stay clear. */
export function forestPlacements(data:TileData,terrain:Terrain,colliders:Obstacle[],spacing=15,cap=2400){
 const [x0,z0,x1,z1]=data.bounds,cell=8,cols=Math.ceil((x1-x0)/cell),rows=Math.ceil((z1-z0)/cell),occ=new Uint8Array(cols*rows);
 const mark=(x:number,z:number,r:number)=>{for(let i=Math.floor((x-r-x0)/cell);i<=Math.floor((x+r-x0)/cell);i++)for(let j=Math.floor((z-r-z0)/cell);j<=Math.floor((z+r-z0)/cell);j++)if(i>=0&&j>=0&&i<cols&&j<rows)occ[j*cols+i]=1;};
 for(const o of colliders)for(let x=o.minX;x<=o.maxX+cell;x+=cell)for(let z=o.minZ;z<=o.maxZ+cell;z+=cell)mark(Math.min(x,o.maxX),Math.min(z,o.maxZ),2);
 for(const r of data.roads){if(['footway','path','steps','track','bridleway'].includes(r.kind))continue;for(let i=1;i<r.points.length;i++){const [ax,az]=r.points[i-1],[bx,bz]=r.points[i],len=Math.hypot(bx-ax,bz-az);for(let d=0;d<=len;d+=4){const t=len?d/len:0;mark(ax+(bx-ax)*t,az+(bz-az)*t,r.width/2+2);}}}
 const poly=(kinds:(k:string)=>boolean)=>data.areas.filter(a=>kinds(a.kind)).map(a=>{const ring=a.ring.map(v=>({x:v[0],z:v[1]})),xs=a.ring.map(v=>v[0]),zs=a.ring.map(v=>v[1]);return {ring,holes:(a.holes||[]).map(h=>h.map(v=>({x:v[0],z:v[1]}))),box:[Math.min(...xs),Math.min(...zs),Math.max(...xs),Math.max(...zs)]};});
 const woods=poly(k=>WOOD.has(k)),parks=poly(k=>k==='park'||k==='nature_reserve'),water=poly(k=>k==='water'||k==='wetland');
 const within=(p:XZ,list:typeof woods)=>list.some(a=>p.x>=a.box[0]&&p.x<=a.box[2]&&p.z>=a.box[1]&&p.z<=a.box[3]&&inside(p,a.ring)&&!a.holes.some(h=>inside(p,h)));
 let seed=Math.abs(Math.round(x0*13+z0*7))+11;const random=()=>{seed=(seed*16807)%2147483647;return seed/2147483647;};
 const out:number[]=[];
 for(let gz=z0+spacing/2;gz<z1;gz+=spacing)for(let gx=x0+spacing/2;gx<x1;gx+=spacing){if(out.length>=cap*5)break;
  const x=gx+(random()-.5)*spacing*.9,z=gz+(random()-.5)*spacing*.9,i=Math.floor((x-x0)/cell),j=Math.floor((z-z0)/cell);if(i<0||j<0||i>=cols||j>=rows||occ[j*cols+i])continue;
  if(Math.abs(x)<700&&Math.abs(z)<900)continue;
  const y=terrain.height(x,z),slope=Math.hypot(terrain.height(x+6,z)-terrain.height(x-6,z),terrain.height(x,z+6)-terrain.height(x,z-6))/12,p={x,z};
  const steepHigh=slope>.16&&y>40;
  if(!(within(p,woods)||steepHigh||((slope>.1||y>35)&&within(p,parks))))continue;
  if(within(p,water))continue;
  // Granite faces near summits are left bare; pines dominate ridges, oaks the lower slopes.
  if(slope>.55&&random()<.7)continue;
  const pine=random()<.35+Math.min(.4,y/400)+(slope>.3?.15:0);
  out.push(x,y,z,7+random()*(pine?7:6),pine?0:1);}
 return new Float32Array(out);
}
