import * as T from 'three';
import {Batch,type Building} from './city';
import type {Terrain} from './terrain';

export const MAPO_MARKET='w38170384-0', WORLD_CUP_STADIUM='g1027-10';
const INNER_STAND='r9176866-0';
export const isMapoLandmark=(id:Building['id'])=>[MAPO_MARKET,WORLD_CUP_STADIUM,INNER_STAND].includes(String(id));
const finish=(color:string)=>new T.MeshStandardMaterial({color,roughness:.78,side:T.DoubleSide});
const concrete=finish('#b5aca0'),metal=finish('#988d7c'),shadow=finish('#3e4447'),glass=finish('#567076');
const membrane=finish('#d9d8ce'),roofTrim=finish('#b6b5aa'),seats=finish('#626f78'),grass=finish('#537446');
const cladding=finish('#d7d6ce'),frames=finish('#acaea6');
const panels=['#bdad65','#c7ab5b','#be804c','#ad5a50','#c5975a'].map(finish);

function strut(batch:Batch,a:T.Vector3,b:T.Vector3,r:number,material:T.Material,top=r){
 const v=b.clone().sub(a),g=new T.CylinderGeometry(top,r,v.length(),6);
 g.applyQuaternion(new T.Quaternion().setFromUnitVectors(new T.Vector3(0,1,0),v.normalize()));
 const mid=a.clone().lerp(b,.5);g.translate(mid.x,mid.y,mid.z);batch.add(g,material);
}
function panel(batch:Batch,a:T.Vector3,b:T.Vector3,c:T.Vector3,d:T.Vector3,material:T.Material){
 const g=new T.BufferGeometry();
 g.setAttribute('position',new T.Float32BufferAttribute([a,b,c,a,c,d].flatMap(v=>v.toArray()),3));
 g.computeVertexNormals();batch.add(g,material);
}

// The surveyed podium includes gate projections. The field opening gives
// the axis of the bowl, offset approximately fifteen degrees from north.
function stadium(batch:Batch,terrain:Terrain){
 const cx=-7035,cz=639,base=terrain.height(cx,cz),angle=15*Math.PI/180;
 function point(u:number,y:number,v:number){
  return new T.Vector3(cx+u*Math.cos(angle)-v*Math.sin(angle),base+y,cz+u*Math.sin(angle)+v*Math.cos(angle));
 }
 function ring(t:number,rx:number,rz:number,y:number){
  const shape=(n:number)=>Math.sign(n)*Math.abs(n)**.77;
  return point(rx*shape(Math.cos(t)),y,rz*shape(Math.sin(t)));
 }
 // Concourse shadow bands, inward-sloping seating bowl, and a fabric canopy
 // suspended from sixteen masts. Leave the field opening clear from above.
 const segments=96,sections=[
  [120,139,0],[127,145,6.2],[127,145,8.1],[129,148,9.2],
  [130,149,12.1],[133,151,13.3],[133,151,18],[136,153,19.1],
  [135,152,22],[129,146,23],[111,131,19.6],[94,111,13],[67,88,6.2],[49,70,1.4],
 ];
 const faces=[concrete,glass,concrete,shadow,concrete,glass,concrete,roofTrim,shadow,seats,seats,seats,seats];
 const at=(t:number,r:number[])=>ring(t,r[0],r[1],r[2]);
 function canopy(t:number,s:number){
  const sag=(1-Math.cos(16*t))*.5;
  return ring(t,140-55*s,158-54*s,31+3*Math.sin(Math.PI*s)-sag*(1.5+2*Math.sin(Math.PI*s))+.8*s);
 }
 for(let i=0;i<segments;i++){
  const t=i*2*Math.PI/segments,next=(i+1)*2*Math.PI/segments;
  for(let n=1;n<sections.length;n++)panel(batch,at(t,sections[n-1]),at(t,sections[n]),at(next,sections[n]),at(next,sections[n-1]),faces[n-1]);
  for(let j=0;j<4;j++)panel(batch,canopy(t,j/4),canopy(next,j/4),canopy(next,(j+1)/4),canopy(t,(j+1)/4),membrane);
  strut(batch,canopy(t,0),canopy(next,0),.42,roofTrim);
  if(i%2===0){
   strut(batch,at(t,sections[0]),at(t,sections[8]),.64,concrete);
   strut(batch,canopy(t,0),canopy(t,1),.19,metal);
  }
  if(i%6===0){
   const mast=ring(t,133,149,49.4);strut(batch,ring(t,126,143,5),mast,1.05,metal,.40);
   for(const delta of [-1,1])strut(batch,mast,canopy(t+delta*Math.PI/16,0),.12,metal);
   strut(batch,mast,canopy(t,.93),.14,metal);
  }
 }
 // The playing surface is visible through the roof opening in map view.
 panel(batch,point(-46,1,-68),point(-46,1,68),point(46,1,68),point(46,1,-68),grass);
}

function market(group:T.Group,batch:Batch,b:Building,terrain:Terrain){
 const base=Math.min(...b.ring.map(([x,z])=>terrain.height(x,z))),top=base+b.height;
 const footprint=new T.Shape(b.ring.map(([x,z])=>new T.Vector2(x,-z)));
 const cap=new T.ShapeGeometry(footprint).rotateX(-Math.PI/2).translate(0,top,0);
 batch.add(cap,roofTrim);
 for(let i=0;i<b.ring.length;i++){
  const [x,z]=b.ring[i],[bx,bz]=b.ring[(i+1)%b.ring.length],dx=bx-x,dz=bz-z,len=Math.hypot(dx,dz);
  const ux=dx/len,uz=dz/len,nx=uz,nz=-ux,yaw=-Math.atan2(uz,ux);
  function bay(s:number,y:number,offset:number,w:number,h:number,d:number,mat:T.Material){
   batch.box(x+ux*s+nx*offset,base+y,z+uz*s+nz*offset,w,h,d,mat,yaw);
  }
  const h=b.height;bay(len/2,h/2-.8,0,len,h+1.6,.24,cladding);
  const count=Math.ceil(len/3),step=len/count;
  const north=(z+bz)/2<900;
  const entrySide=north&&(x+bx)/2>-6910;
  for(let j=0;j<count;j++){
   const s=(j+.5)*step;
   bay(s,h-.92,.14,step-.045,1.63,.07,north?panels[Math.floor(j/2)%panels.length]:cladding);
   if(!north&&j%5!==0){
    bay(s,h-2.55,.15,step-.28,1.38,.08,glass);
    bay(s,h-2.55,.20,.065,1.38,.08,frames);
   }
  }
  if(entrySide){
   bay(len*.51,1.77,.16,11,3.52,.15,glass);bay(len*.51,3.68,1.1,13,.28,2.6,shadow);
   for(let k=-3;k<=3;k++)bay(len*.51+k*1.48,1.75,.27,.085,3.5,.08,frames);
   bay(len*.51-5.2,4.2,.25,1.2,1.4,.16,cladding);
   if(typeof document!=='undefined'){
    const c=document.createElement('canvas');c.width=1024;c.height=128;const ctx=c.getContext('2d')!;
    ctx.font='bold 88px sans-serif';ctx.textAlign='center';ctx.textBaseline='middle';ctx.fillStyle='#fffff4';
    ctx.shadowColor='#3e372c';ctx.shadowBlur=3;ctx.fillText('마포농수산물시장',512,66,984);
    const tex=new T.CanvasTexture(c);tex.colorSpace=T.SRGBColorSpace;
    const sign=new T.Mesh(new T.PlaneGeometry(17,2.1),new T.MeshStandardMaterial({map:tex,transparent:true,depthWrite:false}));
    sign.position.set(x+ux*len*.51+nx*.24,top-.96,z+uz*len*.51+nz*.24);
    sign.rotation.y=Math.atan2(nx,nz);group.add(sign);
    const gate=document.createElement('canvas');gate.width=96;gate.height=128;
    const ink=gate.getContext('2d')!;ink.fillStyle='#e8e9e3';ink.fillRect(0,0,96,128);
    ink.textAlign='center';ink.fillStyle='#253a52';ink.font='bold 86px sans-serif';ink.fillText('8',48,81);
    ink.font='bold 23px sans-serif';ink.fillText('출입구',48,110);
    const gt=new T.CanvasTexture(gate);gt.colorSpace=T.SRGBColorSpace;
    const marker=new T.Mesh(new T.PlaneGeometry(1.16,1.38),new T.MeshStandardMaterial({map:gt}));
    marker.position.set(x+ux*(len*.51-5.2)+nx*.35,base+4.2,z+uz*(len*.51-5.2)+nz*.35);
    marker.rotation.y=sign.rotation.y;group.add(marker);
    for(const label of [sign,marker])label.material.addEventListener('dispose',()=>label.material.map?.dispose());
   }
  }
 }
}
/** The earlier stadium, drawn only if the native model cannot be downloaded. */
export function plainStadium(terrain:Terrain){const group=new T.Group(),batch=new Batch();stadium(batch,terrain);batch.flush(group);return group;}
export function makeMapoLandmarks(buildings:Building[],terrain:Terrain){
 const group=new T.Group(),batch=new Batch();
 for(const building of buildings){
  if(String(building.id)===MAPO_MARKET)market(group,batch,building,terrain);
 }
 batch.flush(group);group.name='Mapo market and stadium';return group;
}
