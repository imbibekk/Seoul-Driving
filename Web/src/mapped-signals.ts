import {fieldLights} from './field-light';
import * as T from 'three';

export type StreetFeature=[number,string,number,number,string,string?,string?,number?];
export type MappedStop={road:number;x:number;z:number;dx:number;dz:number;id:number;axis:number;setback:number};
export type SignalFace={x:number;y:number;z:number;dx:number;dz:number;id:number;axis:number};
export const isSignal=(row:StreetFeature)=>row[1]==='traffic_signals'||row[1]==='crossing'&&row[4]==='traffic_signals';

/** Keep official junction groups intact. Unmatched sites use a bounded
 * neighbourhood so a chain of crossings cannot link an entire street. */
export function crossingControllers(features:StreetFeature[]){
 const result=new Map<number,number>(),bins=new Map<string,StreetFeature[]>(),radius=40;
 const registered=new Map<string,StreetFeature[]>();
 const rows=features.filter(isSignal).sort((a,b)=>Number(b[1]==='traffic_signals')-Number(a[1]==='traffic_signals')||a[0]-b[0]);
 for(const row of rows){
  if(!row[7])continue;
  // Negative namespace separates official junction numbers from OSM and generated feature IDs.
  result.set(row[0],-1_000_000-row[7]);
  const key=Math.floor(row[2]/radius)+'_'+Math.floor(row[3]/radius);
  const list=registered.get(key)??[];list.push(row);registered.set(key,list);
 }
 for(const row of rows){
  const [id,,x,z]=row;if(result.has(id))continue;
  const cx=Math.floor(x/radius),cz=Math.floor(z/radius);
  let closest:StreetFeature|undefined,distance=radius;
  const possible=new Set<number>();
  for(let i=cx-1;i<=cx+1;i++)for(let j=cz-1;j<=cz+1;j++){
   const key=i+'_'+j;
   for(const site of registered.get(key)??[]){
    if(Math.hypot(x-site[2],z-site[3])<radius)possible.add(result.get(site[0])!);
   }
   for(const other of bins.get(key)??[]){
    const d=Math.hypot(x-other[2],z-other[3]);if(d>=radius)continue;
    const mapped=other[1]==='traffic_signals',previousMapped=closest?.[1]==='traffic_signals';
    if(!closest||mapped&&!previousMapped||mapped===previousMapped&&d<distance){closest=other;distance=d;}
   }
  }
  if(possible.size===1){result.set(id,[...possible][0]);continue;}
  if(!closest){const key=cx+'_'+cz,list=bins.get(key)??[];list.push(row);bins.set(key,list);}
  result.set(id,closest?.[0]??id);
 }
 return result;
}

/** A game clock. Three amber seconds precede a one-second all-red interval. */
export function mappedAspect(time:number,id:number,axis:number){
 const reading=fieldLights.aspect(id,axis);if(reading)return reading;
 const t=(((time+id%70-axis*35)%70)+70)%70;
 return t<31?'green':t<34?'amber':'red';
}

const dark=new T.Color('#18201e'),lit={red:new T.Color('#ff3728'),amber:new T.Color('#ffba27'),green:new T.Color('#20eda4')};
const aspects=['red','amber','green'] as const;
const lensMaterial=new T.MeshBasicMaterial({toneMapped:false});

/** All close street heads share one draw call. The lens faces the incoming lane. */
export class MappedLenses extends T.InstancedMesh{
 private previous:(string|undefined)[]=[];
 constructor(readonly faces:SignalFace[]){
  super(new T.CircleGeometry(.15,18),lensMaterial,faces.length*3);this.name='Mapped vehicle signal lenses';
  const matrix=new T.Matrix4();
  faces.forEach((f,k)=>{
   const rightX=-f.dz,rightZ=f.dx;
   for(let i=0;i<3;i++){
    const side=(i-1)*.40;
    matrix.makeRotationY(Math.atan2(-f.dx,-f.dz)).setPosition(f.x+rightX*side-f.dx*.155,f.y,f.z+rightZ*side-f.dz*.155);
    this.setMatrixAt(3*k+i,matrix);this.setColorAt(3*k+i,dark);
   }
  });
 }
 setTime(t:number){
  let changed=false;
  this.faces.forEach((f,k)=>{
   const active=mappedAspect(t,f.id,f.axis);if(active===this.previous[k])return;
   this.previous[k]=active;changed=true;
   aspects.forEach((aspect,i)=>this.setColorAt(3*k+i,aspect===active?lit[active]:dark));
  });
  if(changed&&this.instanceColor)this.instanceColor.needsUpdate=true;
 }
}
