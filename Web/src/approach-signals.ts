import * as T from 'three';
import {RoundedBoxGeometry} from 'three/addons/geometries/RoundedBoxGeometry.js';
import {Batch} from './city';
import {jongnoCrossings,jongnoStops,overlapsJongno} from './jongno-junction';
import {sajikCrossingEnds,sajikStops,onSajikRoad} from './sajik-junction';
import {RoadIndex,projectToRoad} from './road-index';
import {blocked,distanceSegment,type Obstacle,type Point} from './simulation';
import type {Traffic} from './traffic';

type Aspect='red'|'amber'|'green';
const aspects:Aspect[]=['red','amber','green'];
const lit={red:new T.Color('#ff3728'),amber:new T.Color('#ffba27'),green:new T.Color('#20eda4')};
const darkLens=new T.Color('#151b1a');
const crossings=[...jongnoCrossings.map(c=>({...c,clearance:c.depth/2+.55})),
 ...sajikCrossingEnds.map(c=>({...c,clearance:8}))];
export type SignalMast={support:Point;centre:Point;right:Point;phase:number;signal:string;spread:number};

/** Set the Jongno heads just beyond the downstream zebra; the survey gives its
 * exit coordinate in the travel axis. Mast dimensions and offsets are estimates. */
export function signalMasts(roads:RoadIndex,obstacles:Obstacle[]):SignalMast[]{
 const approaches=[...jongnoStops.map(s=>{
  const mid=s.dx?(s.a[0]+s.b[0])/2:(s.a[1]+s.b[1])/2;
  return {...s,phase:s.dx===0?0:1,signal:'jongno',distance:(s.exit-mid)*(s.dx||s.dz)+4};
 }),...sajikStops.map(s=>({...s,signal:'sajik',distance:18}))];
 const clear=(p:Point)=>!overlapsJongno(p.x,p.z,.42)&&!onSajikRoad(p.x,p.z,.42)
  &&!blocked(p,.48,obstacles)&&!crossings.some(c=>distanceSegment(p,{x:c.a[0],z:c.a[1]},{x:c.b[0],z:c.b[1]})<c.clearance)
  &&roads.near(p.x,p.z).every(s=>projectToRoad(p.x,p.z,s).distance>s.road.width/2+.55);
 const masts:SignalMast[]=[];
 for(const s of approaches){
  const len=Math.hypot(s.dx,s.dz),dx=s.dx/len,dz=s.dz/len,right={x:-dz,z:dx};
  const mx=(s.a[0]+s.b[0])/2,mz=(s.a[1]+s.b[1])/2;
  const spread=s.signal==='jongno'?Math.min(3.8,Math.hypot(s.b[0]-s.a[0],s.b[1]-s.a[1])*.24):0;
  let placed=false;
  for(let arm=Math.max(5,spread+2);arm+spread+.75<=18&&!placed;arm+=.75){
   for(const shift of [0,2,-2,4,-4]){
    const centre={x:mx+dx*(s.distance+shift),z:mz+dz*(s.distance+shift)};
    for(const side of [1,-1]){
     const support={x:centre.x+right.x*arm*side,z:centre.z+right.z*arm*side};
     if(!clear(support)||masts.some(m=>Math.hypot(support.x-m.support.x,support.z-m.support.z)<1))continue;
     masts.push({support,centre,right,phase:s.phase,signal:s.signal,spread});placed=true;break;
    }
    if(placed)break;
   }
  }
 }
 return masts;
}

const steel=new T.MeshStandardMaterial({color:'#545958',roughness:.63,metalness:.44});
const caseMat=new T.MeshStandardMaterial({color:'#222725',roughness:.66,metalness:.22});
const visorMat=new T.MeshStandardMaterial({color:'#282d2c',side:T.DoubleSide,roughness:.73});
const seam=new T.MeshStandardMaterial({color:'#111513',roughness:.84});
const concrete=new T.MeshStandardMaterial({color:'#9e9d95',roughness:.96});
const up=new T.Vector3(0,1,0);
function rod(batch:Batch,a:T.Vector3,b:T.Vector3,base:number,tip:number,mat:T.Material){
 const direction=b.clone().sub(a),g=new T.CylinderGeometry(tip,base,direction.length(),10);
 g.applyQuaternion(new T.Quaternion().setFromUnitVectors(up,direction.normalize()));
 batch.add(g.translate(...a.clone().lerp(b,.5).toArray()),mat);
}

export class ApproachSignals{
 readonly group=new T.Group();
 readonly bulbs:T.InstancedMesh;
 private heads:{signal:string;phase:number;first:number;active?:Aspect}[]=[];
 constructor(masts:SignalMast[],height:(x:number,z:number)=>number){
  const batch=new Batch(),lenses:T.Matrix4[]=[];
  this.group.name='Pilot traffic signals';
  for(const {support,centre,right,spread,phase,signal} of masts){
   const y=height(support.x,support.z),base=new T.Vector3(support.x,y+.30,support.z);
   const along=new T.Vector3(centre.x-support.x,0,centre.z-support.z);
   const length=along.length();along.normalize();
   const at=(d:number,h:number)=>base.clone().addScaledVector(along,d).addScaledVector(up,h);
   rod(batch,at(0,-.12),at(0,.10),.265,.235,concrete);
   rod(batch,at(0,.08),at(0,8),.157,.101,steel);
   rod(batch,at(0,.11),at(0,.25),.203,.199,steel);
   const reach=length+spread+.75;
   rod(batch,at(0,5.98),at(reach,6.10),.102,.055,steel);
   rod(batch,at(0,7.85),at(reach-.25,6.09),.012,.012,steel);
   rod(batch,at(0,7.79),at(reach*.57,6.05),.012,.012,steel);
   for(const h of [5.85,6.10,7.8])rod(batch,at(0,h),at(0,h+.085),.169,.169,caseMat);
   for(const offset of spread?[-spread,spread]:[0]){
    const x=centre.x+right.x*offset,z=centre.z+right.z*offset;
    const yaw=Math.atan2(-right.z,right.x);
    const mounting=new T.Matrix4().makeRotationY(yaw).setPosition(x,y+5.83,z);
    const part=(geometry:T.BufferGeometry,material:T.Material)=>batch.add(geometry.applyMatrix4(mounting),material);
    const armHeight=6.28+.12*Math.hypot(x-support.x,z-support.z)/reach;
    for(const xx of [-.46,.46])part(new T.BoxGeometry(.045,armHeight-6.01,.062).translate(xx,(armHeight+6.01)/2-5.83,-.06),steel);
    part(new RoundedBoxGeometry(1.33,.458,.232,2,.038),caseMat);
    // Individual unlit doors, hoods and a closed rear service panel.
    part(new RoundedBoxGeometry(1.22,.335,.035,1,.025).translate(0,0,-.119),steel);
    for(let i=0;i<3;i++){
     const cx=(i-1)*.419;
     part(new RoundedBoxGeometry(.397,.393,.033,1,.025).translate(cx,0,.122),seam);
     part(new T.TorusGeometry(.15,.012,5,24).translate(cx,0,.150),caseMat);
     const arc=new T.CylinderGeometry(.165,.171,.178,24,1,true,-Math.PI*.64,Math.PI*1.28);
     // Cylinder angle zero points upward after rotation; extension points toward the approach.
     part(arc.rotateX(-Math.PI/2).translate(cx,0,.227),visorMat);
     lenses.push(mounting.clone().multiply(new T.Matrix4().makeTranslation(cx,0,.147)));
    }
    this.heads.push({signal,phase,first:lenses.length-3});
   }
  }
  const led=new T.MeshBasicMaterial({color:0xffffff,toneMapped:false});
  this.bulbs=new T.InstancedMesh(new T.CircleGeometry(.140,32),led,lenses.length);
  lenses.forEach((m,i)=>{this.bulbs.setMatrixAt(i,m);this.bulbs.setColorAt(i,darkLens);});
  this.bulbs.name='Active approach lamps';this.bulbs.computeBoundingSphere();
  this.group.add(this.bulbs);batch.flush(this.group);
 }
 update(traffic:Pick<Traffic,'light'>){
  let changed=false;
  for(const h of this.heads){
   const active=traffic.light(h.phase,h.signal);if(active===h.active)continue;
   h.active=active;changed=true;
   for(let i=0;i<3;i++)this.bulbs.setColorAt(h.first+i,active===aspects[i]?lit[active]:darkLens);
  }
  if(changed&&this.bulbs.instanceColor)this.bulbs.instanceColor.needsUpdate=true;
 }
}
