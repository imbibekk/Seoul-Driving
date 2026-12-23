import {fieldLights} from './field-light';
import {signBack} from './sign-back';
import {wideFile} from './startup';
import {slipStopPole} from './gwanghwamun-slip';
import * as T from 'three';
import {blocked,type Obstacle} from './simulation';
import {sajikCrossingIds,onSajikRoad} from './sajik-junction';
import {jongnoSurveyCrossings,overlapsJongno,roadSurfaceLift} from './jongno-junction';
import {whiteRoadPaint} from './roads';
import {createDraper} from './drape';
import {styleMaterial} from './world-style';
import {MappedLenses,crossingControllers,type StreetFeature,type MappedStop,type SignalFace} from './mapped-signals';
import type {AmbientTraffic} from './ambient-traffic';
import {SIGNALS} from './traffic';
import type {CorridorData} from './traffic';
import {Batch,type Road} from './city';
import type {Terrain} from './terrain';
import {RoadIndex,projectToRoad,type RoadSegment} from './road-index';
const shelterGlass=new T.MeshStandardMaterial({color:'#a2c0c4',roughness:.16,metalness:.12,transparent:true,opacity:.19,depthWrite:false});
const benchSlats=new T.MeshStandardMaterial({color:'#858580',metalness:.48,roughness:.48});
const safetyStripe=new T.MeshStandardMaterial({color:'#bdcccc',roughness:.66});


const pole=new T.MeshStandardMaterial({color:'#42484a',metalness:.6,roughness:.5}),paint=new T.MeshStandardMaterial({color:'#e9e6dc',roughness:.9}),caseMat=new T.MeshStandardMaterial({color:'#151c1d',roughness:.8});
export class StreetDetails {
 private pilotStops=new Map<number,NonNullable<CorridorData['routes'][number]['busStop']>>();
 setPilotStops(data:CorridorData){
  this.pilotStops.clear();
  for(const route of data.routes){const s=route.busStop,id=s?.featureId??s?.osmId;if(s&&id!==undefined)this.pilotStops.set(id,s);}
  this.lastX=Infinity;
 }
 group=new T.Group();features:StreetFeature[]=[];lastX=Infinity;lastZ=Infinity;revision=-1;buildMs=0;
 private controllers=new Map<number,number>();
 private anchors=new Map<number,StreetFeature>();
 private lenses?:MappedLenses;
 setTime(time:number){this.lenses?.setTime(time);}
 constructor(private terrain:Terrain,scene:T.Scene,private traffic:AmbientTraffic){if(!paint.userData.styled){styleMaterial(paint,{surface:true});paint.userData.styled=true;}scene.add(this.group);void wideFile('seoul-street-features').then(r=>{if(!r.ok)throw Error('Street features unavailable');return r.json();}).then(rows=>{this.features=rows;this.controllers=crossingControllers(this.features);
   for(const row of this.features){
    const key=this.controllers.get(row[0]);if(key===undefined)continue;
    const previous=this.anchors.get(key);
    if(!previous||row[0]===key||row[7]&&(!previous[7]||row[0]<previous[0]))this.anchors.set(key,row);
   }
   this.traffic.setSignals(this.features.filter(r=>r[1]==='traffic_signals').map(([id,,x,z])=>({id,x,z})));this.lastX=Infinity;}).catch(console.warn);}
 needsUpdate(x:number,z:number,revision:number){return this.features.length>0&&(revision!==this.revision||Math.hypot(x-this.lastX,z-this.lastZ)>=70);}
 update(x:number,z:number,roads:Road[],revision=0,obstacles:Obstacle[]=[],crossings:number[][]=[]){
  if(!this.needsUpdate(x,z,revision))return;const started=performance.now(),index=new RoadIndex(roads,x,z);this.lastX=x;this.lastZ=z;this.revision=revision;
  const nearby=obstacles.filter(o=>o.minX<x+300&&o.maxX>x-300&&o.minZ<z+300&&o.maxZ>z-300);
  this.lenses?.dispose();this.lenses=undefined;
  const faces:SignalFace[]=[],stops:MappedStop[]=[],axes=new Map<number,{dx:number;dz:number}>();
  for(const o of [...this.group.children]){this.group.remove(o);if(o instanceof T.LineSegments)o.geometry.dispose();if(o instanceof T.Mesh){o.geometry.dispose();if(o.userData.temporarySign){const m=o.material as T.MeshStandardMaterial;m.map?.dispose();m.dispose();}}}const batch=new Batch();
  const real=crossings.filter(([cx,cz])=>Math.hypot(cx-x,cz-z)<280&&(Math.abs(cx)>240||cz< -290||cz>685));
  const positions:number[]=[], draper=createDraper((x,z)=>this.terrain.height(x,z)+roadSurfaceLift(x,z));
  for(const [cx,cz,dx,dz,len,width] of real){
    const corner=(a:number,b:number):[number,number]=>[cx+dx*a-dz*b,cz+dz*a+dx*b];
    for(let i=-len/2+.25;i+.5<len/2;i++){
      const l=width/2,a=corner(i,-l),b=corner(i,l),c=corner(i+.5,l),d=corner(i+.5,-l);
      draper.append(positions,a,c,d,.009);draper.append(positions,a,b,c,.009);
    }
  }
    if(positions.length){const g=new T.BufferGeometry();g.setAttribute('position',new T.Float32BufferAttribute(positions,3));const uv:number[]=[];for(let i=0;i<positions.length;i+=3)uv.push(positions[i]/2,positions[i+2]/2);g.setAttribute('uv',new T.Float32BufferAttribute(uv,2));g.computeVertexNormals();batch.add(g,whiteRoadPaint());}
  for(const [id,kind,fx,fz,crossing,name,shelter] of this.features){if(kind==='crossing'&&jongnoSurveyCrossings.has(id))continue;if(Math.hypot(fx-x,fz-z)>260)continue;let best:{segment:RoadSegment;x:number;z:number;distance:number}|undefined;
   const signal=kind==='traffic_signals'||crossing==='traffic_signals';
   const groundRoad=(r:Road)=>!r.bridge&&(r.layer??0)===0;
   for(const s of index.near(fx,fz)){if(s.road.width<4||(signal||kind==='crossing')&&!groundRoad(s.road))continue;const p=projectToRoad(fx,fz,s);if(p.distance<Math.max(12,s.road.width/2+8)&&(!best||p.distance<best.distance))best={segment:s,...p};}if(!best)continue;
   const {road,ux,uz}=best.segment,nx=uz,nz=-ux;
   if(kind==='bus_stop'){
    const side=Math.sign((fx-best.x)*nx+(fz-best.z)*nz)||1,offset=road.width/2+1.4;
    const exitSix=this.pilotStops.get(id)?.arsId==='01120',px=exitSix?slipStopPole.x:best.x+nx*side*offset,pz=exitSix?slipStopPole.z:best.z+nz*side*offset;
    if(overlapsJongno(px,pz,.4)||index.near(px,pz).some(s=>projectToRoad(px,pz,s).distance<s.road.width/2+.4))continue;
    const base=this.terrain.height(px,pz)+.32,yaw=-Math.atan2(uz,ux),bx=(u:number,v:number)=>px+ux*u+nx*side*v,bz=(u:number,v:number)=>pz+uz*u+nz*side*v;
    const signU=shelter==='yes'?[2.22,-2.22].find(u=>{
     const sx=bx(u,0),sz=bz(u,0);return !overlapsJongno(sx,sz,.38)&&index.near(sx,sz).every(s=>projectToRoad(sx,sz,s).distance>s.road.width/2+.38);
    }):0;
    const sx=bx(signU??0,0),sz=bz(signU??0,0),signY=base+(signU===undefined?3.37:2.8);
    if(signU!==undefined)batch.cylinder(sx,base+1.7,sz,.075,3.4,pole);
    batch.box(sx,signY,sz,.68,1.2,.13,caseMat,yaw);
    const c=document.createElement('canvas');c.width=256;c.height=512;const ctx=c.getContext('2d')!;ctx.fillStyle='#e5e7df';ctx.fillRect(0,0,256,512);ctx.fillStyle='#24558a';ctx.fillRect(0,0,256,150);ctx.fillStyle='#ffffff';ctx.font='bold 40px sans-serif';ctx.textAlign='center';ctx.fillText('BUS',128,65);ctx.font='25px sans-serif';ctx.fillText('버스정류장',128,112);ctx.fillStyle='#26353d';ctx.font='bold 25px sans-serif';const stop=this.pilotStops.get(id),label=stop?.name||name||'버스정류장';for(let n=0;n<Math.ceil(label.length/8);n++)ctx.fillText(label.slice(n*8,n*8+8),128,198+n*34,232);const ars=stop?.arsId;
    if(stop?.service){ctx.fillStyle='#285d94';ctx.fillRect(15,260,81,38);ctx.fillStyle='white';ctx.font='bold 31px sans-serif';ctx.fillText(stop.service.number,55,290,76);ctx.fillStyle='#26353d';ctx.font='20px sans-serif';ctx.fillText(stop.service.via+' 방면',170,286,134);}
    if(ars){ctx.fillStyle='#354b55';ctx.font='22px sans-serif';ctx.fillText('정류소 번호',128,322);ctx.font='bold 54px sans-serif';ctx.fillText(ars.slice(0,2)+'-'+ars.slice(2),128,396);}
    else{ctx.fillStyle='#55766a';for(let n=0;n<6;n++)ctx.fillRect(28,310+n*22,200-n%2*40,4);}const tex=new T.CanvasTexture(c);tex.colorSpace=T.SRGBColorSpace;const mat=signBack(new T.MeshStandardMaterial({map:tex,roughness:.7,side:T.DoubleSide}),true);const sign=new T.Mesh(new T.PlaneGeometry(.62,1.14),mat);sign.rotation.y=yaw+(side>0?0:Math.PI);sign.position.set(sx-nx*side*.08,signY,sz-nz*side*.08);sign.userData.temporarySign=true;this.group.add(sign);
    if(shelter==='yes'){
     for(const u of [-1.5,1.5])batch.box(bx(u,1),base+1.3,bz(u,1),.07,2.6,.07,pole,yaw);
     batch.box(bx(0,.7),base+2.65,bz(0,.7),3.6,.16,1.5,caseMat,yaw);
     for(const u of [-1.04,0,1.04]){
      batch.box(bx(u,1.32),base+1.37,bz(u,1.32),1.026,2.22,.018,shelterGlass,yaw);
      for(const h of [.91,1.42])batch.box(bx(u,1.32),base+h,bz(u,1.32),1.026,.018,.027,safetyStripe,yaw);
      for(const h of [.33,2.36])batch.box(bx(u,1.32),base+h,bz(u,1.32),.06,.065,.038,pole,yaw);
     }
     for(const u of [-1.05,1.05])batch.box(bx(u,.89),base+.25,bz(u,.89),.065,.5,.23,pole,yaw);
     for(const v of [.72,.82,.92,1.02])batch.box(bx(0,v),base+.51,bz(0,v),2.62,.055,.08,benchSlats,yaw);
     batch.box(bx(0,1.115),base+.79,bz(0,1.115),2.59,.19,.052,benchSlats,yaw);
    }
    continue;
   }
    const targets=[{road,x:best.x,z:best.z,ux,uz}];
    if(kind==='crossing')for(const t of index.near(best.x,best.z)){if(!groundRoad(t.road)||t.road===road||!road.oneway||!t.road.oneway||road.name&&t.road.name&&road.name!==t.road.name||t.road.width<6||Math.abs(t.ux*ux+t.uz*uz)<.9)continue;
     // Intersect the crossing line (through best, along the road normal) with the twin segment.
     const den=nx*t.uz-nz*t.ux;if(Math.abs(den)<1e-6)continue;const along=((t.ax-best.x)*t.uz-(t.az-best.z)*t.ux)/den;if(Math.abs(along)>road.width/2+t.road.width/2+14||Math.abs(along)<road.width/2)continue;
     const qx=best.x+nx*along,qz=best.z+nz*along,u=((qx-t.ax)*t.ux+(qz-t.az)*t.uz);if(u<0||u>t.length)continue;
     if(targets.some(o=>Math.hypot(o.x-qx,o.z-qz)<3))continue;targets.push({road:t.road,x:qx,z:qz,ux:t.ux,uz:t.uz});}
    if(kind==='traffic_signals')for(const t of index.near(fx,fz)){
     if(!groundRoad(t.road)||t.road.width<4||targets.some(c=>c.road.id===t.road.id))continue;
     const point=projectToRoad(fx,fz,t);if(point.distance<4)targets.push({road:t.road,x:point.x,z:point.z,ux:t.ux,uz:t.uz});
    }
   if(kind==='crossing'&&!sajikCrossingIds.has(id)&&!real.some(([cx,cz])=>Math.hypot(cx-fx,cz-fz)<12)){
    // Korean zebra (횡단보도): 50 cm bars on a 1 m pitch running with traffic, 4–6 m deep, and a
    // 45 cm solid stop line (정지선) 2.5 m before the stripes on each approach. A crossing mapped on one
    // half of a divided road continues across its parallel twin carriageway, as on Sejong-daero.
    const drape=createDraper((x,z)=>this.terrain.height(x,z)+Math.max(roadSurfaceLift(x,z),RED_ROAD.has(road.name)?.235:0)),positions:number[]=[];
    for(const c of targets){const w=c.road.width,cnx=c.uz,cnz=-c.ux,depth=w>=20||targets.length>1?6:w>=12?5:4;
     const rect=(a0:number,a1:number,b0:number,b1:number)=>{const p=(a:number,b:number):[number,number]=>[c.x+cnx*a+c.ux*b,c.z+cnz*a+c.uz*b];drape.append(positions,p(a0,b0),p(a1,b1),p(a1,b0),.005);drape.append(positions,p(a0,b0),p(a0,b1),p(a1,b1),.005);};
     for(let offset=-w/2+.45;offset+.5<w/2-.2;offset+=1)rect(offset,offset+.5,-depth/2,depth/2);
     if(w>=6){const back=depth/2+2.5;if(c.road.oneway)rect(-w/2+.3,w/2-.3,-back-.45,-back);else{rect(-w/2+.3,-.3,-back-.45,-back);rect(.3,w/2-.3,back,back+.45);}}}
    if(positions.length){const g=new T.BufferGeometry();g.setAttribute('position',new T.Float32BufferAttribute(positions,3));const uv:number[]=[];for(let i=0;i<positions.length;i+=3)uv.push(positions[i]/2,positions[i+2]/2);g.setAttribute('uv',new T.Float32BufferAttribute(uv,2));g.computeVertexNormals();batch.add(g,whiteRoadPaint());}
   }
   if(signal&&SIGNALS.some(s=>Math.hypot(fx-s.x,fz-s.z)<80))continue;
   if(!signal&&kind!=='street_lamp')continue;
   const controller=this.controllers.get(id)??id;
   // Use one local reference bearing for both sides of a skewed intersection.
   if(signal&&!axes.has(controller)){
    const anchor=this.anchors.get(controller);let dx=ux,dz=uz,nearest=Infinity;
    if(anchor)for(const seg of index.near(anchor[2],anchor[3])){
     if(seg.road.width<4||!groundRoad(seg.road))continue;
     const d=projectToRoad(anchor[2],anchor[3],seg).distance;
     if(d<nearest){dx=seg.ux;dz=seg.uz;nearest=d;}
    }
    axes.set(controller,Math.abs(dz)>=Math.abs(dx)?{dx,dz}:{dx:-dz,dz:dx});
   }
   for(const c of targets)for(const direction of signal&&!c.road.oneway?[1,-1]:[1]){
    const dx=c.ux*direction,dz=c.uz*direction,rx=-dz,rz=dx,yaw=Math.atan2(-dx,-dz);
    const depth=c.road.width>=20||targets.length>1?6:c.road.width>=12?5:4;
    const axisRef=axes.get(controller);
    const axis=axisRef&&Math.abs(dx*axisRef.dx+dz*axisRef.dz)>=Math.SQRT1_2?0:1;
    let side=signal?1:Math.sign((fx-c.x)*rx+(fz-c.z)*rz)||1;
    let px=fx,pz=fz;
    const clear=(x:number,z:number)=>!blocked({x,z},.3,nearby)&&!onSajikRoad(x,z,.25)&&!overlapsJongno(x,z,.25)&&index.near(x,z).every(s=>!groundRoad(s.road)||projectToRoad(x,z,s).distance>s.road.width/2+.3);
    if(signal){
     if(stops.some(s=>s.road===c.road.id&&s.dx*dx+s.dz*dz>.9&&Math.hypot(s.x-c.x,s.z-c.z)<4))continue;
     stops.push({x:c.x,z:c.z,road:c.road.id,dx,dz,id:controller,axis,setback:depth/2+2.95});
    }
    if(signal||!clear(px,pz)){
     let found=false;
     for(const shift of signal?[depth/2+2,8,12,16,22]:[0]){
      for(const candidate of signal&&c.road.oneway?[1,-1]:[side]){
      side=candidate;
      px=c.x+rx*side*(c.road.width/2+1)+dx*shift;pz=c.z+rz*side*(c.road.width/2+1)+dz*shift;
      if(clear(px,pz)){found=true;break;}
      }
      if(found)break;
     }
     if(!found)continue;
    }
    const base=this.terrain.height(px,pz),h=signal?6:8,arm=Math.min(c.road.width/2+1,6);
    const sx=px-rx*side*arm,sz=pz-rz*side*arm;
    batch.cylinder(px,base+h/2,pz,.11,h,pole);
    batch.box((px+sx)/2,base+h,(pz+sz)/2,arm,.12,.12,pole,yaw);
    if(signal){
     const y=base+h-.3;batch.box(sx,y,sz,1.26,.46,.28,caseMat,yaw);
     batch.box(sx,y+.24,sz,.06,.15,.10,pole,yaw);
     for(const o of [-.4,0,.4])batch.box(sx+rx*o-dx*.21,y+.17,sz+rz*o-dz*.21,.33,.038,.19,caseMat,yaw);
     faces.push({x:sx,y,z:sz,dx,dz,id:controller,axis});
    }else batch.box(sx,base+h-.1,sz,.7,.15,.7,paint);
   }
  }
  // Hongdae Red Road (레드로드): Mapo-gu paints the street surface red from Gyeongui Line Forest Park along Eoulmadang-ro's
  // walking street towards Dangin-ri; drawn on 어울마당로 as a red surface coat under the crossing paint.
  {const drape=createDraper((px,pz)=>this.terrain.height(px,pz)),red:number[]=[];
   for(const road of roads){if(!RED_ROAD.has(road.name)||!road.points.some(p=>Math.hypot(p[0]-x,p[1]-z)<400))continue;const w=road.width/2;
    for(let i=1;i<road.points.length;i++){const a0=road.points[i-1],b0=road.points[i],len=Math.hypot(b0[0]-a0[0],b0[1]-a0[1]);if(len<.05)continue;const ux=(b0[0]-a0[0])/len,uz=(b0[1]-a0[1])/len,cnx=uz,cnz=-ux;
     const p=(a:number,b:number):[number,number]=>[a0[0]+cnx*a+ux*b,a0[1]+cnz*a+uz*b];drape.append(red,p(-w,-.3),p(w,len+.3),p(w,-.3),.235);drape.append(red,p(-w,-.3),p(-w,len+.3),p(w,len+.3),.235);}}
   if(red.length){const g=new T.BufferGeometry();g.setAttribute('position',new T.Float32BufferAttribute(red,3));g.computeVertexNormals();batch.add(g,redRoad);}}
  const wires=utilityPoles(batch,roads,index,x,z,(px,pz)=>this.terrain.height(px,pz));if(wires.length){const g=new T.BufferGeometry();g.setAttribute('position',new T.Float32BufferAttribute(wires,3));const lines=new T.LineSegments(g,wireMat);lines.name='utility-wires';this.group.add(lines);}
  fieldLights.attach(stops);this.traffic.setLocalStops(stops);
  if(faces.length){this.lenses=new MappedLenses(faces);this.lenses.setTime(this.traffic.time);this.group.add(this.lenses);}
  batch.flush(this.group);for(const mesh of this.group.children){if(mesh instanceof T.Mesh&&mesh.material===shelterGlass){mesh.name='Bus shelter glass';mesh.castShadow=false;}}this.buildMs=+(performance.now()-started).toFixed(2);
 }
}

const concrete=new T.MeshStandardMaterial({color:'#a3a29b',roughness:.92}),steel=new T.MeshStandardMaterial({color:'#6f7472',roughness:.6,metalness:.5}),
 porcelain=new T.MeshStandardMaterial({color:'#e6e4dc',roughness:.4}),transformer=new T.MeshStandardMaterial({color:'#8e9590',roughness:.55,metalness:.35}),
 hazard=new T.MeshStandardMaterial({color:'#e2b52a',roughness:.7}),wireMat=new T.LineBasicMaterial({color:'#1c1d1d'});
// Not 'service': those are mostly apartment-complex and car-park drives, where cables are buried.
const ALLEY=new Set(['residential','living_street','unclassified','tertiary']);
/**
 * Seoul's residential alleys and older side streets run power and telecom overhead: 10–12 m concrete poles (전주) on one side of
 * the lane, a steel crossarm with porcelain insulators carrying three power lines, a pole-top transformer every few spans, and a
 * sagging bundle of telecom and cable-TV lines lower down with drop wires slung across the lane to the houses on both sides.
 * Wide arterials and new towns have buried cables, so poles are limited to narrow lanes. Decorative only (no collision).
 */
export function utilityPoles(batch:Batch,roads:Road[],index:RoadIndex,x:number,z:number,height:(x:number,z:number)=>number,radius=210):number[]{
 const wires:number[]=[];
 const clear=(px:number,pz:number,own:Road)=>!index.near(px,pz).some(s=>s.road!==own&&projectToRoad(px,pz,s).distance<s.road.width/2+.8);
 const sag=(a:number[],b:number[],drop:number)=>{let prev=a;for(let k=1;k<=8;k++){const t=k/8,p=[a[0]+(b[0]-a[0])*t,a[1]+(b[1]-a[1])*t-drop*4*t*(1-t),a[2]+(b[2]-a[2])*t];wires.push(...prev,...p);prev=p;}};
 let built=0;
 for(const road of roads){if(!ALLEY.has(road.kind)||road.width>9||road.width<2.5||road.points.length<2)continue;
  if(!road.points.some(p=>Math.abs(p[0]-x)<radius&&Math.abs(p[1]-z)<radius))continue;
  let seed=Math.abs(road.id)%9973;const rnd=()=>(seed=(seed*16807)%2147483647)/2147483647;
  const side=road.id%2?1:-1,spacing=28+rnd()*8;let carry=spacing*.5,prev:{top:number[];tel:number[];nx:number;nz:number}|undefined;
  for(let i=1;i<road.points.length;i++){const a=road.points[i-1],b=road.points[i],len=Math.hypot(b[0]-a[0],b[1]-a[1]);if(len<.05)continue;const ux=(b[0]-a[0])/len,uz=(b[1]-a[1])/len,nx=uz*side,nz=-ux*side;
   let d=carry;for(;d<len;d+=spacing){const cx=a[0]+ux*d,cz=a[1]+uz*d;
    if(Math.hypot(cx-x,cz-z)>radius||built>260){prev=undefined;continue;}
    const off=road.width/2+.35,px=cx+nx*off,pz=cz+nz*off;if(!clear(px,pz,road)){prev=undefined;continue;}
    const g=height(px,pz),h=10.5+rnd()*1.5,yaw=-Math.atan2(uz,ux);built++;
    // Tapered spun-concrete pole, hazard band, steel crossarm and insulators.
    const pole=new T.CylinderGeometry(.11,.17,h,10);pole.translate(px,g+h/2,pz);batch.add(pole,concrete);
    batch.box(px,g+1.1,pz,.36,.5,.36,hazard,yaw);
    batch.box(px,g+h-.35,pz,.12,.12,1.9,steel,yaw);
    for(const o of [-.8,0,.8])batch.cylinder(px+nx*o,g+h-.2,pz+nz*o,.05,.18,porcelain);
    batch.box(px,g+h-3.2,pz,.08,.08,.9,steel,yaw);
    if(built%4===0){batch.cylinder(px-ux*.45,g+h-2.2,pz-uz*.45,.28,1.05,transformer);batch.cylinder(px+ux*.45,g+h-2.2,pz+uz*.45,.28,1.05,transformer);}
    const top=[px,g+h-.12,pz],tel=[px,g+h-3.2,pz];
    if(prev&&Math.hypot(top[0]-prev.top[0],top[2]-prev.top[2])<spacing*1.6){
     for(const o of [-.8,0,.8])sag([prev.top[0]+prev.nx*o,prev.top[1],prev.top[2]+prev.nz*o],[top[0]+nx*o,top[1],top[2]+nz*o],.35);
     // Telecom/CATV bundle: several lines at slightly different heights and sags, the untidy look of Seoul alleys.
     for(let k=0;k<6;k++){const o=(k-2.5)*.09,dy=(k%3)*.12;sag([prev.tel[0]+prev.nx*o,prev.tel[1]-dy,prev.tel[2]+prev.nz*o],[tel[0]+nx*o,tel[1]-dy,tel[2]+nz*o],.5+k*.12);}
    }
    // Drop wires: to the house behind the pole and across the lane to the other side.
    for(const [across,along] of [[2.6,(rnd()-.5)*8],[-(road.width+2.8),(rnd()-.5)*10],[-(road.width+2.6),(rnd()-.5)*6]]){
     const tx=px+nx*across+ux*along,tz=pz+nz*across+uz*along;sag(tel,[tx,height(tx,tz)+4.2+rnd()*2.2,tz],.45+rnd()*.4);}
    prev={top,tel,nx,nz};
   }
   carry=d-len;
  }
 }
 return wires;
}

const RED_ROAD=new Set(['어울마당로']),redRoad=new T.MeshStandardMaterial({color:'#b5553f',roughness:.85,polygonOffset:true,polygonOffsetFactor:-1,polygonOffsetUnits:-1});
