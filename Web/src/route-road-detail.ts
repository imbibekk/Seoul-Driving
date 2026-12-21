import * as T from 'three';
import {Batch,type Road} from './city';
import {createDraper} from './drape';
import {styleMaterial} from './world-style';
/** The pilot lies inside Terrain.height’s flattened core (|x| < 700, |z| < 900).
 * Lids stay flat here; this is not a general sloping-road detail generator.
 * Subtle maintenance history on the pilot road. All details are flush, not collision obstacles. */
export function makeRouteRoadDetail(roads:Road[],height:(x:number,z:number)=>number){
 const group=new T.Group();group.name='Gwanghwamun road surface';
 const batch=new Batch(),patches:number[]=[],seams:number[]=[],drape=createDraper(height);
 const iron=styleMaterial(new T.MeshStandardMaterial({color:'#4e5150',roughness:.76,metalness:.4}),{surface:true});
 const inset=new T.MeshStandardMaterial({color:'#313634',roughness:.95});
 const quad=(out:number[],x:number,z:number,ux:number,uz:number,w:number,l:number,lift:number)=>{
  const nx=-uz,nz=ux,p=(a:number,b:number):[number,number]=>[x+ux*a+nx*b,z+uz*a+nz*b];
  const a=p(-l/2,-w/2),b=p(l/2,-w/2),c=p(l/2,w/2),d=p(-l/2,w/2);
  drape.append(out,a,c,b,lift);drape.append(out,a,d,c,lift);
 };
 const seen=new Set<string>();let covers=0;
 for(const road of roads){if(road.name!=='세종대로'||!road.oneway||road.width<7)continue;
  for(let i=1;i<road.points.length;i++){
   const a=road.points[i-1],b=road.points[i],len=Math.hypot(b[0]-a[0],b[1]-a[1]);if(len<24)continue;
   const ux=(b[0]-a[0])/len,uz=(b[1]-a[1])/len;
   // Leave generous clean gaps at endpoints/intersections, and keep patches below lane paint.
   for(let d=12;d<len-12;d+=39){const x=a[0]+ux*d,z=a[1]+uz*d;
    if(Math.abs(x)>55||z< -105||z>550)continue;
    const key=`${Math.round(x/5)}:${Math.round(z/5)}`;if(seen.has(key))continue;seen.add(key);
    const px=x-uz*.9,pz=z+ux*.9;
    quad(patches,px,pz,ux,uz,1.3,2.1,.198);
    for(const side of [-1,1])quad(seams,px-uz*side*.65,pz+ux*side*.65,ux,uz,.025,2.1,.201);
    const y=height(px,pz)+.202;
    batch.cylinder(px,y,pz,.34,.008,iron);
    // Flush radial lid pattern, visible while moving without huge textures.
    for(let n=-2;n<=2;n++)batch.box(px+n*.09,y+.007,pz,.025,.004,.46,inset);
    covers++;
   }
  }
 }
 for(const [values,color] of [[patches,'#4b4e4c'],[seams,'#343937']] as const){if(!values.length)continue;
  const geometry=new T.BufferGeometry();geometry.setAttribute('position',new T.Float32BufferAttribute(values,3));geometry.computeVertexNormals();
  const material=styleMaterial(new T.MeshStandardMaterial({color,roughness:.94,side:T.DoubleSide}),{surface:true});
  const mesh=new T.Mesh(geometry,material);mesh.receiveShadow=true;group.add(mesh);
 }
 batch.flush(group);group.userData.covers=covers;return group;
}
