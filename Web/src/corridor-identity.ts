import * as T from 'three';
import {Batch,type Building,makePerson} from './city';
import {facadeProfile} from './facade-profile';
import {inside,blocked,obstacle,type Obstacle} from './simulation';
/** Mapped building names; architectural and street furniture details are interpretive. */
export function makeCorridorIdentity(buildings:Building[],colliders:Obstacle[]){
 const group=new T.Group(),batch=new Batch(),stone=new T.MeshStandardMaterial({color:'#b9b6a9',roughness:.9}),metal=new T.MeshStandardMaterial({color:'#3c4745',roughness:.65,metalness:.5}),soil=new T.MeshStandardMaterial({color:'#555841',roughness:1}),green=new T.MeshStandardMaterial({color:'#536746',roughness:.95});
 for(const b of buildings){const profile=facadeProfile(b);if(!profile.label||[141957172,223158436,223158439].includes(b.id))continue;
  let best:{x:number;z:number;dx:number;dz:number;len:number;nx:number;nz:number;score:number}|undefined;
  for(let i=0;i<b.ring.length;i++){const a=b.ring[i],c=b.ring[(i+1)%b.ring.length],dx=c[0]-a[0],dz=c[1]-a[1],len=Math.hypot(dx,dz);if(len<12)continue;const x=(a[0]+c[0])/2,z=(a[1]+c[1])/2;let nx=dz/len,nz=-dx/len;if(inside({x:x+nx,z:z+nz},b.ring.map(p=>({x:p[0],z:p[1]})))){nx=-nx;nz=-nz;}if(nx*(20-x)<0)continue;const score=Math.abs(x-20)+Math.abs(nz)*100;if(!best||score<best.score)best={x,z,dx,dz,len,nx,nz,score};}
  if(!best)continue;const {x,z,nx,nz,len}=best;
  const c=document.createElement('canvas');c.width=1024;c.height=192;const ctx=c.getContext('2d')!;ctx.fillStyle='#303936';ctx.fillRect(0,0,1024,192);ctx.fillStyle='#e4e0d2';ctx.font='500 74px sans-serif';ctx.textAlign='center';ctx.fillText(profile.label,512,116,950);const texture=new T.CanvasTexture(c);texture.colorSpace=T.SRGBColorSpace;const mat=new T.MeshStandardMaterial({map:texture,roughness:.7});const w=Math.min(len*.65,Math.max(7,profile.label.length*1.1));const sign=new T.Mesh(new T.PlaneGeometry(w,w*192/1024),mat);sign.rotation.y=Math.atan2(nx,nz);sign.position.set(x+nx*.7,Math.min(b.height-2,6.5),z+nz*.7);group.add(sign);
  // Human-scale entrance planters; never occupy a mapped building or driving lane.
  for(const side of [-1,1]){const px=x+nx*2.8-nz*side*(w/2+2),pz=z+nz*2.8+nx*side*(w/2+2);if(blocked({x:px,z:pz},1.3,colliders)||Math.abs(px-20)<18)continue;colliders.push({...obstacle([{x:px-.9,z:pz-.9},{x:px+.9,z:pz-.9},{x:px+.9,z:pz+.9},{x:px-.9,z:pz+.9}]),height:1.4});batch.box(px,.38,pz,1.8,.75,1.8,stone);batch.box(px,.78,pz,1.6,.05,1.6,soil);batch.box(px,1.08,pz,1.45,.6,1.45,green);}
 }
 // A few people occupy the pedestrian square and its established paths, not carriageways.
 const peopleMaterials=new Map<string,T.Material>();
 for(const [i,p] of [[-17,260],[-19,270],[-44,116],[-33,165],[-15,320],[-40,20],[-20,-75],[-34,-40]].entries()){
  if(blocked({x:p[0],z:p[1]},.6,colliders))continue;colliders.push({...obstacle([{x:p[0]-.3,z:p[1]-.3},{x:p[0]+.3,z:p[1]-.3},{x:p[0]+.3,z:p[1]+.3},{x:p[0]-.3,z:p[1]+.3}]),height:1.8});const person=makePerson();person.position.set(p[0],.28,p[1]);person.rotation.y=i*1.7;person.updateMatrixWorld(true);person.traverse(o=>{if(o instanceof T.Mesh){const material=o.material as T.MeshStandardMaterial,key=material.color.getHexString();let shared=peopleMaterials.get(key);if(!shared){shared=material;peopleMaterials.set(key,shared);}batch.add(o.geometry.clone().applyMatrix4(o.matrixWorld),shared);o.geometry.dispose();if(material!==shared)material.dispose();}});
 }
 // Directional street-name plates complement the mapped bus-stop names.
 for(const [x,z,word] of [[34,392,'종로  Jongno'],[33,-118,'사직로  Sajik-ro']] as const){batch.cylinder(x,2.1,z,.055,4.2,metal);const c=document.createElement('canvas');c.width=512;c.height=128;const ctx=c.getContext('2d')!;ctx.fillStyle='#234e85';ctx.fillRect(0,0,512,128);ctx.strokeStyle='#c6d5df';ctx.lineWidth=8;ctx.strokeRect(8,8,496,112);ctx.fillStyle='#fff';ctx.font='bold 45px sans-serif';ctx.textAlign='center';ctx.fillText(word,256,79,470);const map=new T.CanvasTexture(c);map.colorSpace=T.SRGBColorSpace;const sign=new T.Mesh(new T.PlaneGeometry(3.3,.82),new T.MeshStandardMaterial({map,side:T.DoubleSide}));sign.position.set(x-1.2,3.9,z);group.add(sign);}
 batch.flush(group);return group;
}
