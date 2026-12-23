import * as T from 'three';
import {settleSnow} from './settled-snow';
import {dressStone} from './dressed-stone';
import {GLTFLoader} from 'three/addons/loaders/GLTFLoader.js';
import {MeshoptDecoder} from 'three/addons/libs/meshopt_decoder.module.js';
import {styleMaterial} from './world-style';
import {shopInteriors} from './architecture';
import {buildingWindowPlan} from './window-lighting';
import {mapArrived,prepareLate} from './startup';
import type {Building} from './city';
import type {Terrain} from './terrain';
import {weatherRoof} from './roofs';
import {plainStadium} from './mapo-landmarks';
import {FLAT_ROOFS,NATIVE_SITES,type NativeSite} from './native-sites';

let kinds:Record<string,T.MeshStandardMaterial>|undefined;
let night=false;
const picture=(url:string)=>{const t=new T.TextureLoader().load(url);t.colorSpace=T.SRGBColorSpace;t.flipY=false;t.anisotropy=8;return t;};
function materials(){if(kinds)return kinds;
 const paint=(roughness:number,metalness=0)=>new T.MeshStandardMaterial({vertexColors:true,roughness,metalness,side:T.DoubleSide});
 const shown=(map:T.Texture)=>new T.MeshStandardMaterial({map,emissive:'#ffffff',emissiveMap:map,roughness:.45,side:T.DoubleSide});
 kinds={stone:settleSnow(dressStone(styleMaterial(paint(.86))),'slope'),square:settleSnow(dressStone(styleMaterial(paint(.86))),'roof'),metal:settleSnow(styleMaterial(paint(.42,.35)),'slope'),stained:styleMaterial(paint(.24)),
  glass:styleMaterial(new T.MeshPhysicalMaterial({color:'#28343a',roughness:.06,metalness:0,ior:1.52,envMapIntensity:1.1}),{glass:true}),
  roof:weatherRoof(new T.MeshStandardMaterial({color:'#a5a7a2',roughness:.94})),lamp:new T.MeshStandardMaterial({color:'#e9e2d2',emissive:'#ffe9c8',roughness:.5}),shop:shopInteriors(),
  screen:shown(picture('./models/landmarks/kt-screen.webp')),text:shown(picture('./models/landmarks/museum-name.webp'))};
 for(const m of Object.values(kinds))m.userData.sharedPalace=true;
 setLandmarkNight(night);return kinds;}
export function setLandmarkNight(on:boolean){night=on;if(!kinds)return;kinds.lamp.emissiveIntensity=on?3.2:.1;kinds.screen.emissiveIntensity=on?1.5:.75;kinds.text.emissiveIntensity=on?.9:.05;}

const loader=new GLTFLoader().setMeshoptDecoder(MeshoptDecoder);
/** A plain block of the mapped size, shown only if a model cannot be downloaded, so a building never goes missing. */
function plain(b:Building,terrain:Terrain){const g=new T.ExtrudeGeometry(new T.Shape(b.ring.map(p=>new T.Vector2(p[0],-p[1]))),{depth:b.height,bevelEnabled:false});g.rotateX(-Math.PI/2);g.translate(0,Math.min(...b.ring.map(p=>terrain.height(p[0],p[1]))),0);
 const mesh=new T.Mesh(g,new T.MeshStandardMaterial({color:'#b9b4a8',roughness:.85}));mesh.castShadow=mesh.receiveShadow=true;return mesh;}
async function build(site:NativeSite,building:Building|undefined,terrain:Terrain,parent:T.Group){
 await mapArrived;const model=await loader.loadAsync(`./models/landmarks/${site.name}.glb`),kinds=materials(),group=new T.Group();group.name=site.name;
 const root=model.scene,[x,y,z]=root.userData.origin as [number,number,number];root.position.set(x,y,z);root.updateMatrixWorld(true);
 const meshes:T.Mesh[]=[];root.traverse(o=>{if(o instanceof T.Mesh)meshes.push(o);});
 for(const mesh of meshes){const kind=(mesh.material as T.Material).name,material=!site.ids.length&&(kind==='stone'||!kinds[kind])?kinds.square:kinds[kind]??kinds.stone;(mesh.material as T.Material).dispose();
  mesh.material=material;mesh.castShadow=kind!=='glass'&&kind!=='shop'&&kind!=='text';mesh.receiveShadow=true;
  if(kind==='glass'){const n=mesh.geometry.getAttribute('position').count,plan=building?buildingWindowPlan({...building,floors:building.floors||(site.name==='kt-west'?15:8)},y,building.height):[7,y,.28],a=new Float32Array(n*3);for(let i=0;i<n;i++)a.set(plan,i*3);mesh.geometry.setAttribute('windowPlan',new T.BufferAttribute(a,3));}
  mesh.matrixAutoUpdate=false;}
 if(building&&FLAT_ROOFS.has(site.name)){const cap=new T.ShapeGeometry(new T.Shape(building.ring.map(p=>new T.Vector2(p[0],-p[1]))));cap.rotateX(-Math.PI/2);cap.translate(0,y+building.height-.02,0);const roof=new T.Mesh(cap,kinds.roof);roof.castShadow=roof.receiveShadow=true;group.add(roof);}
 group.add(root);if(!parent.userData.disposed)await prepareLate(group,[]);
 if(parent.userData.disposed){for(const m of meshes)m.geometry.dispose();return;}
 parent.add(group);}
/** Adds the native models of the mapped buildings given, and with `bounds` the plazas that have no mapped building of their own. */
export function addNativeLandmarks(parent:T.Group,buildings:Building[],terrain:Terrain,bounds?:number[]){
 if(typeof document==='undefined')return;
 for(const site of NATIVE_SITES){const building=site.ids.length?buildings.find(b=>String(b.id)===site.ids[0]):undefined;
  if(site.ids.length?!building:!bounds||site.x<bounds[0]||site.x>=bounds[2]||site.z<bounds[1]||site.z>=bounds[3])continue;
  void build(site,building,terrain,parent).catch(e=>{console.warn(`Landmark ${site.name} unavailable`,e);if(!parent.userData.disposed&&building)parent.add(site.name==='stadium'?plainStadium(terrain):plain(building,terrain));});}
}
