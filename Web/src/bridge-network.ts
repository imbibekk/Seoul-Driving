import type {Road} from './city';
import {isDeckRoad,isVehicleRoad} from './bridge-kind';

type Sample = {x:number;z:number};
type RoadSegment = {a:Sample;b:Sample;half:number;road:Road};
type GraphNode = Sample & {edges:Map<GraphNode,number>;y:number;layer:number;key:string};
export type BridgeProfiles = Record<string, number[]>;
export const profileKey=(r:Road)=>[r.id,...r.points[0],...r.points[r.points.length-1]].join('/');
export const mappedDeck=(r:Road)=>isDeckRoad(r)&&r.points.length>1&&!r.points.some(([x,z])=>Math.abs(x)<700&&Math.abs(z)<900);

export function stations(road:Road):Sample[]{
 const pts=[{x:road.points[0][0],z:road.points[0][1]}];
 for(let i=1;i<road.points.length;i++){
  const [x,z]=road.points[i-1],[ex,ez]=road.points[i];
  const count=Math.ceil(Math.hypot(ex-x,ez-z)/10);
  for(let n=1;n<=count;n++)pts.push({x:x+(ex-x)*n/count,z:z+(ez-z)*n/count});
 }
 return pts;
}

const cell=(x:number,z:number)=>Math.floor(x/40)+','+Math.floor(z/40);
function cells(s:RoadSegment,cb:(k:string)=>void){
 const margin=s.half+2;
 for(let x=Math.floor((Math.min(s.a.x,s.b.x)-margin)/40);x<=Math.floor((Math.max(s.a.x,s.b.x)+margin)/40);x++)
  for(let z=Math.floor((Math.min(s.a.z,s.b.z)-margin)/40);z<=Math.floor((Math.max(s.a.z,s.b.z)+margin)/40);z++)cb(x+','+z);
}
function projection(x:number,z:number,s:RoadSegment){
 const dx=s.b.x-s.a.x,dz=s.b.z-s.a.z;
 const t=Math.max(0,Math.min(1,((x-s.a.x)*dx+(z-s.a.z)*dz)/(dx*dx+dz*dz||1)));
 return {t,d:Math.hypot(x-s.a.x-t*dx,z-s.a.z-t*dz)};
}
/** Index only surface streets near bridges. Also used to keep support columns out of traffic. */
export class LowerStreets{
 private grid=new Map<string,RoadSegment[]>();
 constructor(roads:Road[],decks:Road[]){
  const near=new Set<string>();
  const segments=(r:Road,cb:(s:RoadSegment)=>void)=>{
   for(let i=1;i<r.points.length;i++){
    const [x,z]=r.points[i-1],[ex,ez]=r.points[i];
    cb({a:{x,z},b:{x:ex,z:ez},half:r.width/2,road:r});
   }
  };
  for(const r of decks)segments(r,s=>cells(s,k=>near.add(k)));
  for(const r of roads)if(isVehicleRoad(r)&&!isDeckRoad(r)&&(r.layer??0)===0)
   segments(r,s=>cells(s,k=>{if(near.has(k)){const list=this.grid.get(k)??[];list.push(s);this.grid.set(k,list);}}));
 }
 at(x:number,z:number,margin:number){
  return (this.grid.get(cell(x,z))??[]).filter(s=>projection(x,z,s).d<=s.half+margin);
 }
}

/** Solve against the full Seoul graph during data preparation so streaming a partial bridge
 * cannot move its deck. Heights and clearances are model estimates in terrain coordinates. */
export function bridgeProfiles(roads:Road[],ground:(x:number,z:number)=>number):BridgeProfiles{
 const decks=roads.filter(mappedDeck),lower=new LowerStreets(roads,decks);
 const key=(x:number,z:number)=>x.toFixed(2)+','+z.toFixed(2);
 const graph=new Map<string,GraphNode>(),paths=new Map<Road,GraphNode[]>();
 for(const r of decks){
  const layer=r.layer??0;
  const path=stations(r).map(({x,z})=>{
   const pos=key(x,z),id=layer+'/'+pos;
   let node=graph.get(id);
   if(!node){node={x,z,edges:new Map(),y:ground(x,z),layer,key:pos};graph.set(id,node);}
   return node;
  });
  for(let i=1;i<path.length;i++){
   const a=path[i-1],b=path[i],d=Math.hypot(b.x-a.x,b.z-a.z);
   if(a!==b){a.edges.set(b,d);b.edges.set(a,d);}
  }
  paths.set(r,path);
 }
 // A mapped ramp can change layer at its endpoint. Join genuine continuations,
 // leaving two routes that cross at interior vertices on separate levels.
 const endsByPos=new Map<string,GraphNode[]>();
 for(const n of graph.values()){
  const list=endsByPos.get(n.key)??[];list.push(n);endsByPos.set(n.key,list);
 }
 for(const list of endsByPos.values())if(list.length>1)for(const a of list)if(a.edges.size===1)
  for(const b of list)if(a!==b){a.edges.set(b,0);b.edges.set(a,0);}
 const groundJoints=new Set<string>();
 for(const r of roads)if(!isDeckRoad(r)&&isVehicleRoad(r)&&(r.layer??0)===0)
  for(const p of [r.points[0],r.points.at(-1)])if(p)groundJoints.add(key(p[0],p[1]));
 const visited=new Set<GraphNode>(),ends=new Set<GraphNode>();
 for(const first of graph.values()){
  if(visited.has(first))continue;
  const component:GraphNode[]=[first];visited.add(first);
  for(const n of component)for(const next of n.edges.keys())if(!visited.has(next)){visited.add(next);component.push(next);}
  const bank=component.filter(n=>n.edges.size<=1||groundJoints.has(n.key));
  for(const n of bank)ends.add(n);
  if(!bank.length)continue;
  // Distance to the nearest approach and a terrain baseline interpolated from all approaches.
  const weights=new Map<GraphNode,{w:number;sum:number;dist:number}>();
  for(const end of bank){
   const dist=new Map([[end,0]]),queue=[end];
   while(queue.length){
    const n=queue.pop()!,d=dist.get(n)!;
    for(const [next,length] of n.edges)if(d+length<(dist.get(next)??Infinity)){
     dist.set(next,d+length);queue.push(next);
    }
   }
   const bankY=ground(end.x,end.z);
   for(const [n,d] of dist){const e=weights.get(n)??{w:0,sum:0,dist:Infinity},w=1/Math.max(.001,d);
    e.w+=w;e.sum+=w*bankY;e.dist=Math.min(e.dist,d);weights.set(n,e);}
  }
  let maxD=0;for(const e of weights.values())maxD=Math.max(maxD,e.dist);
  const crown=Math.min(11,maxD*(maxD<90?.02:.05)),ramp=Math.max(20,Math.min(160,maxD*.8));
  for(const [n,e] of weights){const t=Math.min(1,e.dist/ramp);n.y=Math.max(n.y,e.sum/e.w)+crown*t*t*(3-2*t);}
 }
 // Hold the estimated deck surface above lower traffic, including the depth of its girder.
 // Carry the required height along connected approaches with a bounded gradient.
 const indexed=new Map<string,RoadSegment[]>(),clearance=6.5;
 for(const layer of [...new Set(decks.map(r=>r.layer??0))].sort((a,b)=>a-b)){
  const onLayer=[...graph.values()].filter(n=>n.layer===layer),raised:GraphNode[]=[];
  for(const n of onLayer){
   if(ends.has(n))continue;
   let floor=-Infinity;
   if(lower.at(n.x,n.z,1).length)floor=ground(n.x,n.z)+clearance;
   for(const s of indexed.get(cell(n.x,n.z))??[]){
    const {d,t}=projection(n.x,n.z,s);
    if(d>s.half+1)continue;
    const a=s.a as GraphNode,b=s.b as GraphNode;
    if(n.edges.has(a)||n.edges.has(b))continue;
    floor=Math.max(floor,a.y+(b.y-a.y)*t+clearance);
   }
   if(floor>n.y){n.y=floor;raised.push(n);}
  }
  while(raised.length){const n=raised.pop()!;
   for(const [b,d] of n.edges){if(ends.has(b)||b.layer!==layer)continue;
    const y=n.y-d*.09;if(y>b.y+.001){b.y=y;raised.push(b);}
   }
  }
  for(const [r,path] of paths)if((r.layer??0)===layer)for(let i=1;i<path.length;i++){
   const s={a:path[i-1],b:path[i],half:r.width/2,road:r};cells(s,k=>{const list=indexed.get(k)??[];list.push(s);indexed.set(k,list);});
  }
 }
 const profiles:BridgeProfiles={};
 for(const [r,path] of paths)profiles[profileKey(r)]=path.map(n=>Math.round(n.y*100)/100);
 return profiles;
}
