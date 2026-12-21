import * as T from 'three';
import {jongnoCurbs} from './jongno-junction';
import {styleMaterial} from './world-style';

const width=.46,repeat=6.4;
let material:T.MeshStandardMaterial|undefined;
export function onPhotographedDrain(chain:number[][],a:number[],b:number[]){
 return chain===jongnoCurbs[1]&&Math.min(a[1],b[1])>=463&&Math.max(a[1],b[1])<=504;
}

/** Station UVs run continuously across the bends in the surveyed west curb.
 * Positive U points off the sidewalk into the gutter, V follows the curb. */
export function drainGeometry(height:(x:number,z:number)=>number){
 const source=jongnoCurbs[1],chain=source[0][1]<source.at(-1)![1]?source:[...source].reverse(),positions:number[]=[],uv:number[]=[];
 let station=0;
 function section(i:number){
  const [x,z]=chain[i],prev=chain[i-1],next=chain[i+1];
  const a=prev?new T.Vector2(x-prev[0],z-prev[1]).normalize():new T.Vector2(next[0]-x,next[1]-z).normalize();
  const b=next?new T.Vector2(next[0]-x,next[1]-z).normalize():a.clone();
  const offset=width/(1+a.dot(b)),miter=a.add(b).multiplyScalar(offset);
  return {inner:[x,height(x,z)+.232,z],outer:[x+miter.y,height(x+miter.y,z-miter.x)+.235,z-miter.x]};
 }
 for(let i=1;i<chain.length;i++){
  if(!onPhotographedDrain(source,chain[i-1],chain[i]))continue;
  const a=section(i-1),b=section(i);
  const next=station+Math.hypot(b.inner[0]-a.inner[0],b.inner[2]-a.inner[2]);
  positions.push(...a.inner,...b.inner,...b.outer,...a.inner,...b.outer,...a.outer);
  uv.push(0,station/repeat,0,next/repeat,1,next/repeat,0,station/repeat,1,next/repeat,1,station/repeat);
  station=next;
 }
 const g=new T.BufferGeometry();
 g.setAttribute('position',new T.Float32BufferAttribute(positions,3));
 g.setAttribute('uv',new T.Float32BufferAttribute(uv,2));g.computeVertexNormals();return g;
}
export function jongnoDrain(height:(x:number,z:number)=>number){
 if(!material){
  const loader=new T.TextureLoader(),map=loader.load('./materials/jongno-channel.webp'),packed=loader.load('./materials/jongno-channel-surface.webp');
  for(const texture of [map,packed]){texture.wrapT=T.RepeatWrapping;texture.flipY=false;texture.anisotropy=8;}
  map.colorSpace=T.SRGBColorSpace;
  material=styleMaterial(new T.MeshStandardMaterial({map,bumpMap:packed,bumpScale:.009,roughnessMap:packed,roughness:1,metalnessMap:packed,metalness:1,
   polygonOffset:true,polygonOffsetFactor:-1,polygonOffsetUnits:-2}),{surface:true});
 }
 const mesh=new T.Mesh(drainGeometry(height),material);mesh.name='West Jongno slot drain';mesh.receiveShadow=true;return mesh;
}
