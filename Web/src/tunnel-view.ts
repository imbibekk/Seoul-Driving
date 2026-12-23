import * as T from 'three';
import {makeRoadDetails} from './roads';
import {styleMaterial} from './world-style';
import {roofed,type Strip,type Tunnels} from './tunnels';
/** Draws cuttings and bores near the player: carriageway, retaining walls, tiled bore walls, ceiling with lamps, and portals. Heights and widths are records; finishes are inferred. */
const wall=styleMaterial(new T.MeshStandardMaterial({color:'#a9a79f',roughness:.92,side:T.DoubleSide}),{});
// The bore carries its own light: lamps stand every few metres and never go out.
const lit=(color:string,glow:number)=>new T.MeshStandardMaterial({color,roughness:.6,emissive:color,emissiveIntensity:glow,side:T.DoubleSide});
const tile=lit('#d9d6c8',.34),dark=lit('#77766f',.2),band=lit('#7d8f86',.3),lamp=new T.MeshBasicMaterial({color:'#fff0cf',side:T.DoubleSide}),kerb=lit('#8d8c86',.22);
const DEPTH_OF_FACE=12;
class Sheet{
 p:number[]=[];
 quad(a:number[],b:number[],c:number[],d:number[]){this.p.push(...a,...b,...c,...a,...c,...d);}
 mesh(material:T.Material,cast=false){if(!this.p.length)return undefined;const g=new T.BufferGeometry();g.setAttribute('position',new T.BufferAttribute(new Float32Array(this.p),3));g.computeVertexNormals();const m=new T.Mesh(g,material);m.receiveShadow=true;m.castShadow=cast;return m;}
}
export function buildStrip(s:Strip,tunnels:Tunnels,ground:(x:number,z:number)=>number){
 const n=s.points.length,D=tunnels.depth(s),asphalt:number[]=[],white:number[]=[],yellow:number[]=[],wallSheet=new Sheet(),tiles=new Sheet(),upper=new Sheet(),belt=new Sheet(),lamps=new Sheet(),edge=new Sheet(),roof=new Sheet();
 const side=s.points.map((p,i)=>{const a=s.points[Math.max(0,i-1)],b=s.points[Math.min(n-1,i+1)],l=Math.hypot(b[0]-a[0],b[1]-a[1])||1;return [-(b[1]-a[1])/l,(b[0]-a[0])/l];});
 const covered=(i:number)=>roofed(s,Math.min(D[i-1],D[i])),at=(i:number,lat:number,y:number)=>[s.points[i][0]+side[i][0]*lat,y,s.points[i][1]+side[i][1]*lat];
 const flat=(out:number[],i:number,l0:number,l1:number,dy:number)=>{const f0=s.points[i-1][2]+dy,f1=s.points[i][2]+dy,a=at(i-1,l0,f0),b=at(i-1,l1,f0),c=at(i,l1,f1),d=at(i,l0,f1);out.push(...a,...c,...b,...a,...d,...c);};
 // No wall where another strip runs alongside at the same height: twin carriageways share the cutting, and ramps join it.
 const shared=(i:number,lat:number)=>{const p=at(i,lat,0);return tunnels.at(p[0],p[2],-.25).some(o=>o.strip!==s&&Math.abs(o.floor-s.points[i][2])<1.8);};
 const open=[-1,1].map(k=>s.points.map((_,i)=>shared(i,k*(s.half+.35))));let run=0;const lanes=Math.max(1,s.lanes||Math.round(s.half/1.6));
 for(let i=1;i<n;i++){const a=s.points[i-1],b=s.points[i],step=Math.hypot(b[0]-a[0],b[1]-a[1]);run+=step;if(Math.max(D[i-1],D[i])<.05)continue;
  const over=covered(i),h=s.half;flat(asphalt,i,-h-.3,h+.3,.03);
  for(const k of [-1,1])if(!open[k<0?0:1][i])flat(k<0&&s.oneway?yellow:white,i,k*(h-.32)-.07,k*(h-.32)+.07,.05);
  if(run%8<3.2)for(let q=1;q<lanes;q++){const lat=-h+2*h*q/lanes;flat(!s.oneway&&q*2===lanes?yellow:white,i,lat-.07,lat+.07,.05);}
  const c0=a[2]+Math.min(s.room,D[i-1]-.25),c1=b[2]+Math.min(s.room,D[i]-.25);
  [-1,1].forEach((k,j)=>{if(open[j][i]&&open[j][i-1])return;const w=k*(h+.02),o=k*(h+.45);
   if(over){tiles.quad(at(i-1,w,a[2]),at(i,w,b[2]),at(i,w,b[2]+Math.min(2.7,c1-b[2])),at(i-1,w,a[2]+Math.min(2.7,c0-a[2])));if(c0-a[2]>2.7&&c1-b[2]>2.7){belt.quad(at(i-1,w,a[2]+2.7),at(i,w,b[2]+2.7),at(i,w,b[2]+2.95),at(i-1,w,a[2]+2.95));upper.quad(at(i-1,w,a[2]+2.95),at(i,w,b[2]+2.95),at(i,w,c1),at(i-1,w,c0));}
    edge.quad(at(i-1,w-k*.18,a[2]+.03),at(i,w-k*.18,b[2]+.03),at(i,w-k*.18,b[2]+.24),at(i-1,w-k*.18,a[2]+.24));edge.quad(at(i-1,w-k*.18,a[2]+.24),at(i,w-k*.18,b[2]+.24),at(i,w,b[2]+.24),at(i-1,w,a[2]+.24));
    if(run%6<3.4){const l=k*h*.42;lamps.quad(at(i-1,l-.11,c0-.04),at(i,l-.11,c1-.04),at(i,l+.11,c1-.04),at(i-1,l+.11,c0-.04));}}
   else{const edgeTop=(m:number)=>{const p=at(m,o,0),rise=Math.min(.95,Math.max(0,D[m]-.15)*1.2);return Math.max(ground(p[0],p[2]),s.points[m][2])+rise;},t0=edgeTop(i-1),t1=edgeTop(i);
    wallSheet.quad(at(i-1,w,a[2]),at(i,w,b[2]),at(i,w,t1),at(i-1,w,t0));wallSheet.quad(at(i-1,w,t0),at(i,w,t1),at(i,o,t1),at(i-1,o,t0));wallSheet.quad(at(i-1,o,t0),at(i,o,t1),at(i,o,t1-1.6),at(i-1,o,t0-1.6));}});
  if(over){roof.quad(at(i-1,-h-.4,c0),at(i,-h-.4,c1),at(i,h+.4,c1),at(i-1,h+.4,c0));
   // Portal: a concrete face from the lintel to a parapet above the terrain.
   for(const [m,edgeHere] of [[i-1,i===1||!covered(i-1)],[i,i===n-1||!covered(i+1)]] as const)if(edgeHere&&D[m]<DEPTH_OF_FACE){const c=m===i-1?c0:c1,g=ground(s.points[m][0],s.points[m][1])+1;for(const [l0,l1] of [[-h-.45,h+.45]]){wallSheet.quad(at(m,l0,c),at(m,l1,c),at(m,l1,g),at(m,l0,g));}}}
 }
 const group=new T.Group();if(asphalt.length)group.add(makeRoadDetails([],()=>0,false,{asphalt:new Float32Array(asphalt),white:new Float32Array(white),yellow:new Float32Array(yellow)}));
 for(const m of [wallSheet.mesh(wall,true),tiles.mesh(tile,true),upper.mesh(dark,true),belt.mesh(band),edge.mesh(kerb),lamps.mesh(lamp),roof.mesh(dark,true)])if(m)group.add(m);
 return group;
}
export class TunnelView{
 readonly group=new T.Group();private built=new Map<Strip,T.Group>();private queue:Strip[]=[];private x=Infinity;private z=Infinity;
 constructor(private tunnels:Tunnels,scene:T.Scene,private ground:(x:number,z:number)=>number){this.group.name='tunnels';scene.add(this.group);}
 /** One strip per call, nearest first; drops what lies far behind. */
 update(p:{x:number;z:number}){
  if(Math.hypot(p.x-this.x,p.z-this.z)>60){this.x=p.x;this.z=p.z;const near=new Set(this.tunnels.near(p,650));
   for(const [s,g] of this.built)if(!near.has(s)){this.group.remove(g);g.traverse(o=>{if(o instanceof T.Mesh)o.geometry.dispose();});this.built.delete(s);}
   const d=(s:Strip)=>Math.min(...s.points.filter((_,i)=>i%8===0).map(q=>Math.hypot(q[0]-p.x,q[1]-p.z)));this.queue=[...near].filter(s=>!this.built.has(s)).map(s=>[d(s),s] as const).sort((a,b)=>a[0]-b[0]).map(e=>e[1]);}
  const s=this.queue.shift();if(!s)return;const g=buildStrip(s,this.tunnels,this.ground);this.built.set(s,g);this.group.add(g);
 }
}
