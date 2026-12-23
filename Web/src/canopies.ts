import * as T from 'three';
import type {Batch} from './city';
type Ring=number[][];
type Way={kind:string;width:number;points:number[][];bridge?:boolean;layer?:number};
type Footprint={type:string;height:number;ring:Ring};
/** Footprints mapped as a roof without walls: noise tunnels over the expressways, market arcades, filling stations, park pavilions (정자). The place and outline are measured; the frame, posts and glazing are inferred. */
export function isOpenRoof(b:{type:string;height:number}){return b.type==='roof'||b.type==='carport'||b.type==='shelter'&&b.height<=12;}
const WHEELS=new Set(['motorway','trunk','primary','secondary','tertiary','motorway_link','trunk_link','primary_link','secondary_link','tertiary_link','residential','unclassified','living_street','service']),FAST=new Set(['motorway','trunk','primary','motorway_link','trunk_link','primary_link']);
/** Marks clear panels: workers ship materials as plain colours, and the main thread makes this one transparent. */
export const PANEL_KEY=0x9fb3b6;
const plain=(color:string|number)=>new T.MeshStandardMaterial({color,roughness:.8});
const steel=plain('#8d9698'),sheet=plain('#c3c8c6'),panel=plain(PANEL_KEY),concrete=plain('#a9aaa5'),timber=plain('#7d4a35'),tiles=plain('#3c454a');
const inside=(x:number,z:number,ring:Ring)=>{let c=false;for(let i=0,j=ring.length-1;i<ring.length;j=i++){const a=ring[i],b=ring[j];if((a[1]>z)!==(b[1]>z)&&x<(b[0]-a[0])*(z-a[1])/(b[1]-a[1])+a[0])c=!c;}return c;};
const lineDistance=(x:number,z:number,a:number[],b:number[])=>{const dx=b[0]-a[0],dz=b[1]-a[1],t=Math.max(0,Math.min(1,((x-a[0])*dx+(z-a[1])*dz)/(dx*dx+dz*dz||1)));return Math.hypot(a[0]+dx*t-x,a[1]+dz*t-z);};
const crosses=(a:number[],b:number[],c:number[],d:number[])=>{const s=(p:number[],q:number[],r:number[])=>(q[0]-p[0])*(r[1]-p[1])-(q[1]-p[1])*(r[0]-p[0]);return s(a,b,c)*s(a,b,d)<0&&s(c,d,a)*s(c,d,b)<0;};
/** Ground-level roads that pass through or beside an outline. */
export function waysAt(ring:Ring,roads:Way[]){
 const xs=ring.map(p=>p[0]),zs=ring.map(p=>p[1]),x0=Math.min(...xs)-20,x1=Math.max(...xs)+20,z0=Math.min(...zs)-20,z1=Math.max(...zs)+20;
 return roads.filter(r=>WHEELS.has(r.kind)&&!r.bridge&&!(r.layer!>0)&&r.points.some((p,i)=>{const q=r.points[Math.max(0,i-1)];return Math.min(p[0],q[0])<x1&&Math.max(p[0],q[0])>x0&&Math.min(p[1],q[1])<z1&&Math.max(p[1],q[1])>z0;}));
}
export const onCarriageway=(x:number,z:number,ways:Way[],margin=.7)=>ways.some(r=>{for(let i=1;i<r.points.length;i++)if(lineDistance(x,z,r.points[i-1],r.points[i])<r.width/2+margin)return true;return false;});
const enters=(ring:Ring,ways:Way[])=>ways.filter(r=>r.points.some((p,i)=>{if(inside(p[0],p[1],ring))return true;if(!i)return false;const q=r.points[i-1];for(let j=0;j<ring.length;j++)if(crosses(q,p,ring[j],ring[(j+1)%ring.length]))return true;return false;}));
/** Points every `step` metres along an outline with the direction and distance straight across to the far side. */
export function spans(ring:Ring,step:number){
 let area=0;for(let i=0,j=ring.length-1;i<ring.length;j=i++)area+=ring[j][0]*ring[i][1]-ring[i][0]*ring[j][1];const turn=Math.sign(area)||1,out:{x:number;z:number;nx:number;nz:number;across:number}[]=[];
 for(let i=0;i<ring.length;i++){const a=ring[i],b=ring[(i+1)%ring.length],l=Math.hypot(b[0]-a[0],b[1]-a[1]);if(l<.4)continue;const nx=-(b[1]-a[1])/l*turn,nz=(b[0]-a[0])/l*turn,n=Math.max(1,Math.round(l/step));
  for(let k=0;k<n;k++){const x=a[0]+(b[0]-a[0])*(k+.5)/n,z=a[1]+(b[1]-a[1])*(k+.5)/n;let across=Infinity;
   for(let j=0;j<ring.length;j++){if(j===i)continue;const c=ring[j],d=ring[(j+1)%ring.length],ex=d[0]-c[0],ez=d[1]-c[1],det=nx*ez-nz*ex;if(Math.abs(det)<1e-9)continue;const t=((c[0]-x)*ez-(c[1]-z)*ex)/det,u=((c[0]-x)*nz-(c[1]-z)*nx)/det;if(t>.05&&u>=0&&u<=1&&t<across)across=t;}
   out.push({x,z,nx,nz,across});}}
 return out;
}
/** Beams straight across an outline, one per pair of facing sides. */
function beams(batch:Batch,at:ReturnType<typeof spans>,y:(x:number,z:number)=>number,h:number,w:number,m:T.Material,longest=48){
 for(const s of at){if(s.across>longest||s.nx<-1e-6||Math.abs(s.nx)<=1e-6&&s.nz<0)continue;const x=s.x+s.nx*s.across/2,z=s.z+s.nz*s.across/2;batch.box(x,(y(s.x,s.z)+y(s.x+s.nx*s.across,s.z+s.nz*s.across))/2,z,s.across,h,w,m,-Math.atan2(s.nz,s.nx));}
}
function quads(rows:number[][][]){const P:number[]=[];for(const [a,b,c,d] of rows)P.push(...a,...b,...c,...a,...c,...d,...c,...b,...a,...d,...c,...a);const g=new T.BufferGeometry();g.setAttribute('position',new T.Float32BufferAttribute(P,3));g.computeVertexNormals();return g;}
function lid(ring:Ring,y:(x:number,z:number)=>number,down:boolean){const g=new T.ShapeGeometry(new T.Shape(ring.map(p=>new T.Vector2(p[0],-p[1]))));g.rotateX(-Math.PI/2);const p=g.getAttribute('position');for(let i=0;i<p.count;i++)p.setY(i,y(p.getX(i),p.getZ(i)));if(down){const ix=g.index!;for(let i=0;i<ix.count;i+=3){const a=ix.getX(i);ix.setX(i,ix.getX(i+2));ix.setX(i+2,a);}}
 // Points along a straight side make triangles without area; a computed normal would be zero there and turn the whole frame black.
 const n=g.getAttribute('normal');for(let i=0;i<n.count;i++)n.setXYZ(i,0,down?-1:1,0);return g;}
export function openRoof(batch:Batch,b:Footprint,roads:Way[],ground:(x:number,z:number)=>number){
 const raw=b.ring.filter((p,i,a)=>{const q=a[(i+1)%a.length];return Math.hypot(p[0]-q[0],p[1]-q[1])>.05;});if(raw.length<3)return;
 const xs=raw.map(p=>p[0]),zs=raw.map(p=>p[1]),size=Math.max(Math.max(...xs)-Math.min(...xs),Math.max(...zs)-Math.min(...zs));
 const ways=waysAt(raw,roads),through=enters(raw,ways),fast=through.some(r=>FAST.has(r.kind));
 if(b.type==='shelter'&&size<16&&!through.length)return pavilion(batch,raw,ground);
 const ring:Ring=[];raw.forEach((a,i)=>{const c=raw[(i+1)%raw.length],n=Math.max(1,Math.ceil(Math.hypot(c[0]-a[0],c[1]-a[1])/8));for(let k=0;k<n;k++)ring.push([a[0]+(c[0]-a[0])*k/n,a[1]+(c[1]-a[1])*k/n]);});
 const clear=fast?7.2:through.length?Math.max(5.4,b.height):b.type==='shelter'?3.4:Math.max(3.3,b.height),level=size<60?Math.max(...ring.map(p=>ground(p[0],p[1])))+clear:NaN,y=(x:number,z:number)=>Number.isNaN(level)?ground(x,z)+clear:level;
 const thick=fast?.16:.3,skin=fast?panel:sheet;
 batch.add(lid(ring,y,false),skin);batch.add(lid(ring,(x,z)=>y(x,z)-thick,true),skin);
 batch.add(quads(ring.map((a,i)=>{const c=ring[(i+1)%ring.length];return [[a[0],y(a[0],a[1])-(fast?.5:thick),a[1]],[c[0],y(c[0],c[1])-(fast?.5:thick),c[1]],[c[0],y(c[0],c[1])+.04,c[1]],[a[0],y(a[0],a[1])+.04,a[1]]];})),fast?steel:sheet);
 if(b.height>12)return; // A roof high on a building has no posts of its own.
 const at=spans(ring,fast?5:Math.max(5,Math.min(9,size/3)));
 for(const s of at){const x=s.x+s.nx*.2,z=s.z+s.nz*.2;if(onCarriageway(x,z,ways))continue;const g=ground(x,z),h=y(x,z)-.1-g;if(h>1)batch.box(x,g+h/2,z,fast?.28:.18,h,fast?.28:.18,steel,-Math.atan2(s.nz,s.nx));}
 if(size>12)beams(batch,at,(x,z)=>y(x,z)-thick-.16,.32,.16,steel);
 if(!fast)return;
 // Side walls of a noise tunnel, open wherever a road goes through.
 const low:number[][][]=[],high:number[][][]=[];
 ring.forEach((a,i)=>{const c=ring[(i+1)%ring.length];if(ways.some(r=>r.points.some((p,k)=>k>0&&crosses(r.points[k-1],p,a,c)))||[0,.1,.5,.9,1].some(t=>onCarriageway(a[0]+(c[0]-a[0])*t,a[1]+(c[1]-a[1])*t,ways,.1)))return;
  const ga=ground(a[0],a[1]),gc=ground(c[0],c[1]);low.push([[a[0],ga-.3,a[1]],[c[0],gc-.3,c[1]],[c[0],gc+1.1,c[1]],[a[0],ga+1.1,a[1]]]);high.push([[a[0],ga+1.1,a[1]],[c[0],gc+1.1,c[1]],[c[0],y(c[0],c[1])-.5,c[1]],[a[0],y(a[0],a[1])-.5,a[1]]]);});
 if(low.length){batch.add(quads(low),concrete);batch.add(quads(high),panel);}
}
function pavilion(batch:Batch,ring:Ring,ground:(x:number,z:number)=>number){
 const n=ring.length,cx=ring.reduce((a,p)=>a+p[0],0)/n,cz=ring.reduce((a,p)=>a+p[1],0)/n,floor=Math.max(...ring.map(p=>ground(p[0],p[1])))+.35,low=Math.min(...ring.map(p=>ground(p[0],p[1]))),reach=ring.reduce((a,p)=>a+Math.hypot(p[0]-cx,p[1]-cz),0)/n,eave=floor+2.5,top=eave+Math.min(2.4,Math.max(.8,reach*.55));
 const at=(k:number)=>ring.map(p=>[cx+(p[0]-cx)*k,cz+(p[1]-cz)*k]);
 const base=new T.ExtrudeGeometry(new T.Shape(at(.92).map(p=>new T.Vector2(p[0],-p[1]))),{depth:floor-low+.2,bevelEnabled:false});base.rotateX(-Math.PI/2);base.translate(0,low-.2,0);batch.add(base,concrete);
 for(const s of spans(at(.8),3.2))batch.cylinder(s.x,(floor+eave)/2,s.z,.13,eave-floor,timber);
 const o=at(1.12),P:number[]=[];o.forEach((a,i)=>{const c=o[(i+1)%n];P.push(a[0],eave,a[1],c[0],eave,c[1],cx,top,cz,cx,top,cz,c[0],eave,c[1],a[0],eave,a[1]);});const g=new T.BufferGeometry();g.setAttribute('position',new T.Float32BufferAttribute(P,3));g.computeVertexNormals();batch.add(g,tiles);
 const trim=at(1.1);batch.add(quads(trim.map((a,i)=>{const c=trim[(i+1)%n];return [[a[0],eave-.22,a[1]],[c[0],eave-.22,c[1]],[c[0],eave+.03,c[1]],[a[0],eave+.03,a[1]]];})),timber);
}
/** Piers and cross girders under an elevated station, clear of every lane below. */
export function stationSupports(batch:Batch,ring:Ring,roads:Way[],ground:(x:number,z:number)=>number,bottom:number,m:T.Material){
 const ways=waysAt(ring,roads),at=spans(ring,13);
 for(const s of at){const x=s.x+s.nx*.8,z=s.z+s.nz*.8;if(onCarriageway(x,z,ways,.9))continue;const g=ground(x,z);batch.box(x,(g+bottom)/2,z,1.1,bottom-g,1.1,m,-Math.atan2(s.nz,s.nx));}
 beams(batch,at,()=>bottom-.45,.9,.8,m,60);
}
