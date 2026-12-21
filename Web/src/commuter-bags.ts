import * as T from 'three';
import {mergeGeometries} from 'three/addons/utils/BufferGeometryUtils.js';

type Point=[number,number,number];
const material=new T.MeshStandardMaterial({vertexColors:true,roughness:.86,side:T.DoubleSide});
const cache=new Map<boolean,T.BufferGeometry>();
function makeBag(pack:boolean){
 const pieces:T.BufferGeometry[]=[];
 const append=(g:T.BufferGeometry,color:string)=>{
  const tint=new T.Color(color),rgb=new Float32Array(g.attributes.position.count*3);
  for(let i=0;i<rgb.length;i+=3)tint.toArray(rgb,i);
  g.setAttribute('color',new T.BufferAttribute(rgb,3));pieces.push(g);
 };
 function pocket(x:number,y:number,z:number,rx:number,ry:number,rz:number,color:string){
  const g=new T.SphereGeometry(1,20,14),v=g.attributes.position;
  const shape=(n:number)=>Math.sign(n)*Math.abs(n)**.64;
  for(let i=0;i<v.count;i++)v.setXYZ(i,x+rx*shape(v.getX(i)),y+ry*shape(v.getY(i)),z+rz*shape(v.getZ(i)));
  g.computeVertexNormals();append(g,color);
 }
 function path(points:Point[]){return new T.CatmullRomCurve3(points.map(p=>new T.Vector3(...p)));}
 function welt(points:Point[],radius:number,color:string){append(new T.TubeGeometry(path(points),14,radius,6,false),color);}
 function strap(points:Point[],width:number,color:string){
  const curve=path(points),v:number[]=[],idx:number[]=[];
  for(let i=0;i<=26;i++){
   const p=curve.getPoint(i/26),t=curve.getTangent(i/26);
   const across=new T.Vector3(1,0,0).addScaledVector(t,-t.x).normalize().multiplyScalar(width/2);
   v.push(...p.clone().sub(across).toArray(),...p.add(across).toArray());
   const j=i*2;if(i)idx.push(j-2,j-1,j,j,j-1,j+1);
  }
  const g=new T.BufferGeometry();g.setAttribute('position',new T.Float32BufferAttribute(v,3));g.setIndex(idx);g.computeVertexNormals();append(g,color);
 }
 if(pack){
  pocket(0,1.093,.167,.145,.193,.077,'#454a4d');
  pocket(0,1.05,.225,.116,.077,.034,'#545a5c');
  welt([[-.104,1.083,.25],[0,1.098,.257],[.103,1.083,.25]],.003,'#292f32');
  welt([[-.035,1.26,.153],[-.026,1.306,.153],[.026,1.306,.153],[.035,1.26,.153]],.008,'#303538');
  for(const s of [-1,1]){
   strap([[s*.101,1.244,.171],[s*.103,1.329,.066],[s*.116,1.326,-.036],[s*.134,1.257,-.107],[s*.169,1.122,-.113],[s*.18,1.011,.007],[s*.132,.990,.15]],.035,'#3b4043');
  }
 }else{
  pocket(.184,.917,.038,.06,.115,.144,'#75604f');
  pocket(.231,.946,.038,.019,.069,.137,'#826a54');
  welt([[.242,.90,-.08],[.252,.89,.03],[.242,.90,.146]],.003,'#614d3d');
  strap([[.185,1.016,-.064],[.105,1.123,-.140],[-.046,1.248,-.137],[-.115,1.318,-.056],[-.117,1.335,.031],[-.057,1.272,.129],[.078,1.146,.158],[.184,1.018,.135]],.032,'#615447');
 }
 for(const g of pieces){g.deleteAttribute('uv');}
 const combined=mergeGeometries(pieces);for(const g of pieces)g.dispose();return combined;
}
export function commuterBag(pack:boolean){
 let geometry=cache.get(pack);if(!geometry){geometry=makeBag(pack);cache.set(pack,geometry);}
 const mesh=new T.Mesh(geometry,material);mesh.name=pack?'Canvas backpack':'Crossbody bag';
 mesh.castShadow=mesh.receiveShadow=true;return mesh;
}
