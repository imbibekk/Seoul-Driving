import * as T from 'three';
import {Batch,type Ring} from './city';
import {obstacle,type Obstacle} from './simulation';

const panel=new T.MeshStandardMaterial({color:'#d4d6d1'});
const base=new T.MeshStandardMaterial({color:'#657585'});
const post=new T.MeshStandardMaterial({color:'#9a9d99'});

export function siteFence(batch:Batch,lines:Ring[],height:(x:number,z:number)=>number,colliders:Obstacle[]){
  for(const line of lines)for(let i=1;i<line.length;i++){
    const [ax,az]=line[i-1],[bx,bz]=line[i],dx=bx-ax,dz=bz-az,len=Math.hypot(dx,dz);
    if(len<.1)continue;
    const nx=-dz/len*.07,nz=dx/len*.07,yaw=-Math.atan2(dz,dx);
    const panels=Math.ceil(len/2.4);
    for(let j=0;j<panels;j++){
      const t=(j+.5)/panels,x=ax+dx*t,z=az+dz*t,y=height(x,z);
      batch.box(x,y+1.31,z,len/panels,1.76,.09,panel,yaw);
      batch.box(x,y+.23,z,len/panels,.46,.10,base,yaw);
      const px=ax+dx*j/panels,pz=az+dz*j/panels;
      batch.box(px,height(px,pz)+1.10,pz,.044,2.21,.13,post,yaw);
    }
    colliders.push({...obstacle([{x:ax+nx,z:az+nz},{x:bx+nx,z:bz+nz},{x:bx-nx,z:bz-nz},{x:ax-nx,z:az-nz}]),height:Math.max(height(ax,az),height(bx,bz))+2.2});
  }
}
