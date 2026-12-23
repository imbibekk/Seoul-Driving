import * as T from 'three';
import {GLTFLoader} from 'three/addons/loaders/GLTFLoader.js';
import {worldStyle} from './world-style';

// The four Blender meshes and their eyes, skin and alpha-cut hair share an atlas.
const faces:T.BufferGeometry[]=[];
export const busFaceMaterial=new T.MeshStandardMaterial({
 side:T.DoubleSide,alphaTest:.32,roughness:.85
});
busFaceMaterial.onBeforeCompile=shader=>{
 shader.uniforms.busNight=worldStyle.night;
 shader.fragmentShader='uniform float busNight;\n'+shader.fragmentShader;
 shader.fragmentShader=shader.fragmentShader.replace('#include <emissivemap_fragment>',
  '#include <emissivemap_fragment>\n totalEmissiveRadiance+=diffuseColor.rgb*.35*busNight;');
};
/** Seated passengers and the driver from the native bus: five figures, then the driver, cut above the lap with the head over the origin. */
const seated:T.BufferGeometry[]=[];
export const busRiderMaterial=new T.MeshStandardMaterial({roughness:.88});
busRiderMaterial.onBeforeCompile=busFaceMaterial.onBeforeCompile;
async function loadSeated(){
 const [model,map]=await Promise.all([new GLTFLoader().loadAsync('./models/bus-riders.glb'),new T.TextureLoader().loadAsync('./materials/bus-riders.webp')]);
 map.flipY=false;map.colorSpace=T.SRGBColorSpace;map.anisotropy=4;busRiderMaterial.map=map;
 for(let i=0;i<6;i++)seated.push((model.scene.getObjectByName('Seated'+i) as T.Mesh).geometry);
}
export const busPassenger=(variant:number)=>seated[variant%5]?.clone();
export const busDriver=()=>seated[5]?.clone();
let loading:Promise<void>|undefined;
async function loadAssets(){
 const model=await new GLTFLoader().loadAsync('./models/bus-heads.glb');
 model.scene.updateMatrixWorld(true);
 const meshes=Array.from({length:4},(_,i)=>{
  const mesh=model.scene.getObjectByName('RiderHead'+i);
  if(!(mesh instanceof T.Mesh))throw Error('Missing bus head '+i);
  return mesh;
 });
 const materials=new Set<T.Material>();
 for(const mesh of meshes){
  for(const material of [mesh.material].flat())materials.add(material);
 }
 for(const material of materials)material.dispose();
 const geometry=meshes.map(mesh=>{
  const g=mesh.geometry as T.BufferGeometry;
  g.applyMatrix4(mesh.matrixWorld);
  g.morphAttributes={};
  g.morphTargetsRelative=false;
  return g;
 });
 try{
  const map=await new T.TextureLoader().loadAsync('./materials/bus-faces.webp');
  map.flipY=false;map.colorSpace=T.SRGBColorSpace;map.anisotropy=4;
  busFaceMaterial.map=map;busFaceMaterial.needsUpdate=true;faces.push(...geometry);
 }catch(error){
  geometry.forEach(g=>g.dispose());
  throw error;
 }
}
export function loadBusHeads(){
 loading??=Promise.all([loadAssets(),loadSeated().catch(error=>console.warn('Using simple bus passengers.',error))]).then(()=>{}).catch(error=>{loading=undefined;throw error;});
 return loading;
}
export function busHead(variant:number){return faces[variant%4]?.clone();}
