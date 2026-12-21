import * as T from 'three';
import {mergeGeometries} from 'three/addons/utils/BufferGeometryUtils.js';
import type {Road} from './city';
import {makeRoadDetails} from './roads';
import {styleMaterial} from './world-style';
// Mapped bridges (Han River crossings, flyovers, stream crossings) used to be draped on the ground, so a Han bridge lay on
// the water. Here every vehicle bridge way in the loaded tiles is joined into connected spans (OSM splits bridges into many
// ways, and tiles clip them), and each span gets a deck that meets the ground road at its ends and rises in between:
// a long river bridge stands ~11 m above the water, a short stream crossing barely rises.
import {isDeckRoad} from './bridge-kind';
export {isDeckRoad};
const inCore=(x:number,z:number)=>Math.abs(x)<700&&Math.abs(z)<900;
type Node={x:number;z:number;base:number;lift:number};
type Seg={a:Node;b:Node;half:number;road:Road};
const key=(p:number[])=>`${p[0].toFixed(1)},${p[1].toFixed(1)}`;
export class BridgeDecks{
 private grid=new Map<string,Seg[]>();segs:Seg[]=[];roads:Road[]=[];
 constructor(private ground:(x:number,z:number)=>number){}
 /** Rebuild spans from every loaded tile's roads. */
 build(allRoads:(Road&{bridge?:boolean})[]){
  this.grid.clear();this.segs=[];this.roads=allRoads.filter(r=>isDeckRoad(r)&&r.points.length>1&&!r.points.some(p=>inCore(p[0],p[1])));
  const nodes=new Map<string,Node&{adj:{k:string;d:number}[]}>();const node=(p:number[])=>{const k=key(p);let n=nodes.get(k);if(!n)nodes.set(k,n={x:p[0],z:p[1],base:0,lift:0,adj:[]});return k;};
  const pairs:[string,string,Road][]=[];
  for(const r of this.roads)for(let i=1;i<r.points.length;i++){const a=node(r.points[i-1]),b=node(r.points[i]);if(a===b)continue;const d=Math.hypot(r.points[i][0]-r.points[i-1][0],r.points[i][1]-r.points[i-1][1]);nodes.get(a)!.adj.push({k:b,d});nodes.get(b)!.adj.push({k:a,d});pairs.push([a,b,r]);}
  // Connected components; their degree-1 nodes are where the deck meets the ground road.
  const comp=new Map<string,number>();let c=0;for(const k of nodes.keys()){if(comp.has(k))continue;const stack=[k];comp.set(k,c);while(stack.length){const n=stack.pop()!;for(const e of nodes.get(n)!.adj)if(!comp.has(e.k)){comp.set(e.k,c);stack.push(e.k);}}c++;}
  const members:string[][]=Array.from({length:c},()=>[]);for(const [k,i] of comp)members[i].push(k);
  const approaches=new Set<string>();
  for(const road of allRoads)if(!isDeckRoad(road)&&!['footway','path','pedestrian','cycleway','steps','bridleway','track'].includes(road.kind)){
   for(const p of road.points)approaches.add(key(p));
  }
  for(const list of members){const ends=list.filter(k=>nodes.get(k)!.adj.length===1||approaches.has(k));if(!ends.length)ends.push(list[0]);
   const dist=ends.map(e=>{const d=new Map<string,number>([[e,0]]),queue=[e];while(queue.length){queue.sort((a,b)=>d.get(b)!-d.get(a)!);const n=queue.pop()!;for(const x of nodes.get(n)!.adj){const nd=d.get(n)!+x.d;if(nd<(d.get(x.k)??Infinity)){d.set(x.k,nd);queue.push(x.k);}}}return d;});
   const endH=ends.map(e=>{const n=nodes.get(e)!;return this.ground(n.x,n.z);});
   let maxD=0;for(const k of list){const n=nodes.get(k)!;let wsum=0,hsum=0,dmin=Infinity;dist.forEach((d,i)=>{const v=d.get(k)??Infinity;dmin=Math.min(dmin,v);const w=1/Math.max(v,.01);wsum+=w;hsum+=w*endH[i];});n.base=Math.max(hsum/wsum,this.ground(n.x,n.z));n.lift=dmin;maxD=Math.max(maxD,dmin);}
   const lift=Math.min(11,maxD*(maxD<90?.02:.05)),ramp=Math.max(20,Math.min(160,maxD*.8));for(const k of list){const n=nodes.get(k)!,t=Math.min(1,n.lift/ramp);n.lift=lift*t*t*(3-2*t);}}
  for(const [a,b,r] of pairs){const s:Seg={a:nodes.get(a)!,b:nodes.get(b)!,half:r.width/2+1.2,road:r};this.segs.push(s);
   const minx=Math.floor((Math.min(s.a.x,s.b.x)-s.half)/40),maxx=Math.floor((Math.max(s.a.x,s.b.x)+s.half)/40),minz=Math.floor((Math.min(s.a.z,s.b.z)-s.half)/40),maxz=Math.floor((Math.max(s.a.z,s.b.z)+s.half)/40);
   for(let i=minx;i<=maxx;i++)for(let j=minz;j<=maxz;j++){const k=`${i},${j}`;let l=this.grid.get(k);if(!l)this.grid.set(k,l=[]);l.push(s);}}
 }
 /** Deck height at a point on a bridge, or undefined when the point is not on one. */
 deck(x:number,z:number,margin=0,layer?:number,referenceY?:number):number|undefined{const list=this.grid.get(`${Math.floor(x/40)},${Math.floor(z/40)}`);if(!list)return undefined;let best:number|undefined,bestD=Infinity;
  for(const s of list){if(layer!==undefined&&(s.road.layer??0)!==layer)continue;const dx=s.b.x-s.a.x,dz=s.b.z-s.a.z,L2=dx*dx+dz*dz||1,t=Math.max(0,Math.min(1,((x-s.a.x)*dx+(z-s.a.z)*dz)/L2)),d=Math.hypot(s.a.x+dx*t-x,s.a.z+dz*t-z);
   if(d>=s.half+margin)continue;
   const y=s.a.base+(s.b.base-s.a.base)*t+s.a.lift+(s.b.lift-s.a.lift)*t;
   const score=referenceY===undefined?d:Math.abs(y-referenceY)+d*.01;
   if(score<bestD){bestD=score;best=y;}}return best;}
 /** Height for the deck surface mesh: the deck where present, else the ground. */
 surface=(x:number,z:number)=>this.deck(x,z,2.5)??this.ground(x,z);
 /** Asphalt and paint on the deck, concrete parapets and box girders, and piers wherever the deck clears the ground. */
 makeMesh(){const group=new T.Group();if(!this.roads.length)return group;for(const layer of new Set(this.roads.map(r=>r.layer??0))){
   const roads=this.roads.filter(r=>(r.layer??0)===layer);
   group.add(makeRoadDetails(roads,(x,z)=>this.deck(x,z,2.5,layer)??this.ground(x,z),true));
  }
  const parts:T.BufferGeometry[]=[],piers:T.BufferGeometry[]=[],rails:T.BufferGeometry[]=[],lamps:T.BufferGeometry[]=[];let lampRun=0;const box=(cx:number,cy:number,cz:number,w:number,h:number,l:number,yaw:number,out:T.BufferGeometry[])=>{const g=new T.BoxGeometry(w,h,l);g.rotateY(yaw);g.translate(cx,cy,cz);out.push(g);};
  for(const s of this.segs){
   const dx=s.b.x-s.a.x,dz=s.b.z-s.a.z,L=Math.hypot(dx,dz);
   if(L<.5)continue;
   const yaw=Math.atan2(dx,dz),nx=dz/L,nz=-dx/L,half=s.road.width/2;
   const y0=s.a.base+s.a.lift,y1=s.b.base+s.b.lift,grade=(y1-y0)/L;
   const steps=Math.max(1,Math.ceil(L/12)),len=L/steps;
   for(let k=0;k<steps;k++){
    const t=(k+.5)/steps,x=s.a.x+dx*t,z=s.a.z+dz*t,y=y0+(y1-y0)*t,g=this.ground(x,z);
    // Shear the longitudinal faces to the same grade as the asphalt. Each
    // adjoining end stays vertical and flush, even on a descending ramp.
    const beam=(offset:number,h:number,w:number,thickness:number,out:T.BufferGeometry[])=>{
     const geom=new T.BoxGeometry(w,thickness,len+.02),pos=geom.getAttribute('position');
     for(let i=0;i<pos.count;i++)pos.setY(i,pos.getY(i)+grade*pos.getZ(i));
     geom.computeVertexNormals();geom.rotateY(yaw);geom.translate(x+nx*offset,y+h,z+nz*offset);out.push(geom);
    };
    if(y-g<.6)continue;
    for(const side of [-1,1])beam(side*(half+.15),.55,.3,1.1,parts);
    if(y-g>3&&s.road.width>=7)for(const side of [-1,1]){
     const offset=side*(half+.3),ex=x+nx*offset,ez=z+nz*offset;
     beam(offset,2.35,.08,.08,rails);beam(offset,1.6,.06,.06,rails);
     const posts=Math.max(1,Math.round(len));
     for(let j=0;j<posts;j++){const d=((j+.5)/posts-.5)*len;box(ex+dx/L*d,y+grade*d+1.75,ez+dz/L*d,.05,1.3,.05,yaw,rails);}
     lampRun+=len;
     if(lampRun>36){lampRun=0;box(ex,y+5.1,ez,.22,10,.22,yaw,rails);const ax=x+nx*side*(half-1.2),az=z+nz*side*(half-1.2);box((ex+ax)/2,y+10,(ez+az)/2,1.6,.14,.12,yaw,rails);box(ax,y+9.85,az,.5,.18,.5,yaw,lamps);}
    }
    beam(0,-.95,s.road.width*.9,1.8,parts);
    if(y-g>3&&k%Math.max(1,Math.round(45/len))===0){
     // Keep supporting piers out of the lower carriageway at stacked crossings.
     const levels=this.grid.get(`${Math.floor(x/40)},${Math.floor(z/40)}`)??[];
     const overDeck=levels.some(other=>(other.road.layer??0)<(s.road.layer??0)
       &&this.deck(x,z,2,other.road.layer??0)!==undefined);
     if(!overDeck){const h=y-1.8-g+1;box(x,g-1+h/2,z,Math.min(s.road.width*.3,3.2),h,1.8,yaw,piers);}
    }
   }
  }
  const concrete=styleMaterial(new T.MeshStandardMaterial({color:'#b4b3ad',roughness:.88}),{});
  for(const list of [parts,piers])if(list.length){const geometry=mergeGeometries(list);list.forEach(g=>g.dispose());const mesh=new T.Mesh(geometry,concrete);mesh.castShadow=mesh.receiveShadow=true;group.add(mesh);}
  const steel=new T.MeshStandardMaterial({color:'#c9ced0',roughness:.45,metalness:.6}),glow=new T.MeshStandardMaterial({color:'#f4ead2',emissive:'#ffe2a8',emissiveIntensity:.6});
  for(const [list,mat] of [[rails,steel],[lamps,glow]] as const)if(list.length){const geometry=mergeGeometries(list);list.forEach(g=>g.dispose());const mesh=new T.Mesh(geometry,mat);mesh.castShadow=list===rails;mesh.receiveShadow=true;mesh.name=list===rails?'bridge-railings':'bridge-lamps';group.add(mesh);}
  return group;}
}
