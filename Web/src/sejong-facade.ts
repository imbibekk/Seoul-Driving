import * as T from 'three';
import {Batch,type Building} from './city';
export const SEJONG_FACADE_IDS=new Set([223158436,223158439]);
/** Original, approximate geometry after SMG's 2021/2022 exterior photographs.
 * Deep layered eaves, stone piers and bronze screens replace office windows.
 * No photographs or event posters are bundled as textures. Mapped heights remain unchanged.
 * https://english.seoul.go.kr/sejong-center-for-the-performing-arts/
 */
export function makeSejongFacades(buildings:Building[]){
 const group=new T.Group();group.name='Sejong stone and bronze facades';const batch=new Batch();
 const stone=new T.MeshStandardMaterial({color:'#bdb8a8',roughness:.88});
 const recess=new T.MeshStandardMaterial({color:'#343b39',roughness:.8});
 const bronze=new T.MeshStandardMaterial({color:'#928165',roughness:.65,metalness:.28});
 const glass=new T.MeshPhysicalMaterial({color:'#526561',roughness:.3,metalness:.35});
 for(const b of buildings){if(!SEJONG_FACADE_IDS.has(b.id))continue;
  const area=b.ring.reduce((s,p,i)=>s+p[0]*b.ring[(i+1)%b.ring.length][1]-b.ring[(i+1)%b.ring.length][0]*p[1],0),side=area>0?1:-1;
  for(let i=0;i<b.ring.length;i++){
   const a=b.ring[i],c=b.ring[(i+1)%b.ring.length],dx=c[0]-a[0],dz=c[1]-a[1],len=Math.hypot(dx,dz);if(len<.2)continue;
   const ux=dx/len,uz=dz/len,nx=uz*side,nz=-ux*side,yaw=-Math.atan2(dz,dx);
   const box=(u:number,y:number,out:number,w:number,h:number,d:number,m:T.Material)=>batch.box(a[0]+ux*u+nx*out,y,a[1]+uz*u+nz*out,w,h,d,m,yaw);
   // Skin every wall so the old repeated window atlas cannot show through.
   box(len/2,b.height/2,.12,len,b.height,.22,stone);
   if(nx<.85||len<18)continue; // Square-facing elevations only.
   const bays=Math.max(2,Math.round(len/8)),bw=len/bays,h=b.height;
   box(len/2,(h-3)/2,.3,len-2,h-3,.18,recess);
   box(len/2,h-1.05,1.35,len+1.6,1.5,3.2,stone);
   box(len/2,h-3,1,len+.8,.75,2.5,stone);
   // Closely spaced rafter ends produce the visible shadow rhythm under the eave.
   for(let u=.6;u<len;u+=1.15)box(u,h-2.1,1.7,.3,.65,2.7,stone);
   for(let bay=0;bay<=bays;bay++){
    const u=bay*bw;
    box(u,(h-3.3)/2,.92,1.05,h-3.3,1.65,stone);
    box(u,h-3.75,1.05,1.8,.65,1.9,stone);
    if(bay===bays)continue;
    box(u+bw/2,2,.43,bw-1.1,3.8,.1,glass);
    box(u+bw/2,4.4,.65,bw-1.1,.5,.35,stone);
    // Abstract interlocking bronze screen; not a reproduction of decorative artwork.
    const bottom=5.2,top=h-4.4,cell=.9;
    for(let y=bottom;y<top;y+=cell)for(let v=u+.8;v<u+bw-.7;v+=cell){
     const hh=Math.min(.62,top-y);
     box(v,y+hh/2,.57,.075,hh,.12,bronze);
     box(v+.25,y+hh,.57,.57,.075,.12,bronze);
    }
    for(let v=u+2;v<u+bw-1;v+=1.4)box(v,2,.54,.07,3.8,.12,bronze);
   }
  }
 }
 batch.flush(group);return group;
}
