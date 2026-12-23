import {slipIsland,slipOuterCurb,slipCrossing} from './gwanghwamun-slip';
import {isGojongPart} from './gojong-layout';
import {isMapoLandmark} from './mapo-landmarks';
import {isNativeSite} from './native-sites';
import * as T from 'three';
import {jongnoCurbs,jongnoCrossings,overlapsJongno,surveyedWalkWidth} from './jongno-junction';
import {sajikCurbs,sajikCrossingEnds,onSajikRoad} from './sajik-junction';
import {kyoboEntrance,KYOBO_ID} from './kyobo-entrance';
import {kyoboForecourtMaterial} from './kyobo-lobby';
import {jongnoPavers} from './paving';
import {jongnoDrain,onPhotographedDrain} from './jongno-drain';
import {createDraper} from './drape';
import {styleMaterial} from './world-style';
import {shrubBeds,Batch,type Road,type Building} from './city';
import {RoadIndex,projectToRoad} from './road-index';
import {pavementMaterial,masonry} from './materials';
import {inside} from './simulation';
import type {Terrain} from './terrain';
const metal=new T.MeshStandardMaterial({color:'#414649',roughness:.65,metalness:.6}),wood=new T.MeshStandardMaterial({color:'#72604d',roughness:.9}),paint=new T.MeshStandardMaterial({color:'#b8b7ae',roughness:.8}),yellow=new T.MeshStandardMaterial({color:'#bb9c4d',roughness:1});
export type WalkSegment={ax:number;az:number;bx:number;bz:number;nx:number;nz:number;width:number;road:Road;distance:number};
/** Clip each pavement piece against other carriageways and building footprints, including junction mouths. */
export function walkSegments(roads:Road[],buildings:Building[],x:number,z:number,radius=280,includeShoulders=false){
 const index=new RoadIndex(roads,x,z,radius+50),bins=new Map<string,{ring:{x:number;z:number}[];minX:number;maxX:number;minZ:number;maxZ:number}[]>();
 for(const b of buildings){if(b.type==='construction')continue;const minX=Math.min(...b.ring.map(p=>p[0])),maxX=Math.max(...b.ring.map(p=>p[0])),minZ=Math.min(...b.ring.map(p=>p[1])),maxZ=Math.max(...b.ring.map(p=>p[1]));if(maxX<x-radius-20||minX>x+radius+20||maxZ<z-radius-20||minZ>z+radius+20)continue;const box={ring:b.ring.map(p=>({x:p[0],z:p[1]})),minX,maxX,minZ,maxZ};for(let xx=Math.floor(minX/32);xx<=Math.floor(maxX/32);xx++)for(let zz=Math.floor(minZ/32);zz<=Math.floor(maxZ/32);zz++){const key=`${xx}_${zz}`,bin=bins.get(key)||[];bin.push(box);bins.set(key,bin);}}
 const clear=(px:number,pz:number)=>!index.near(px,pz).some(s=>projectToRoad(px,pz,s).distance<s.road.width/2+.08)&&!(bins.get(`${Math.floor(px/32)}_${Math.floor(pz/32)}`)||[]).some(b=>px>=b.minX&&px<=b.maxX&&pz>=b.minZ&&pz<=b.maxZ&&inside({x:px,z:pz},b.ring));
 const result:WalkSegment[]=[],seen=new Set<string>();
 for(const road of roads){const shoulder=includeShoulders&&road.kind==='residential'&&road.width>=5.5&&road.width<7;
 if(!shoulder&&road.width<7||['footway','path','pedestrian','cycleway','steps','motorway','motorway_link'].includes(road.kind)||(road as Road&{bridge?:boolean}).bridge)continue;let distance=0;for(let i=1;i<road.points.length;i++){const [ax,az]=road.points[i-1],[bx,bz]=road.points[i],len=Math.hypot(bx-ax,bz-az);if(len<.1)continue;const ux=(bx-ax)/len,uz=(bz-az)/len;for(let d=0;d<len;d+=2){const end=Math.min(len,d+2),cx=ax+ux*(d+end)/2,cz=az+uz*(d+end)/2;if(Math.hypot(cx-x,cz-z)>radius)continue;
 for(const side of [-1,1]){const nx=uz*side,nz=-ux*side,offset=road.width/2+.14,pax=ax+ux*d+nx*offset,paz=az+uz*d+nz*offset,pbx=ax+ux*end+nx*offset,pbz=az+uz*end+nz*offset,key=`${Math.round((pax+pbx)*2)}_${Math.round((paz+pbz)*2)}`;if(seen.has(key))continue;
 let width=shoulder?1.65:road.width>15?4:2.4;while(width>=.8&&![[pax,paz],[pbx,pbz],[(pax+pbx)/2,(paz+pbz)/2]].every(([px,pz])=>[0,width/2,width].every(w=>clear(px+nx*w,pz+nz*w))))width-=.4;if(width<.8)continue;seen.add(key);result.push({ax:pax,az:paz,bx:pbx,bz:pbz,nx,nz,width,road,distance:distance+d});}}
 distance+=len;}}
 return result;
}
const curbIron=new T.MeshStandardMaterial({color:'#767773',metalness:.4,roughness:.8});
let paving:T.Material|undefined,curb:T.Material|undefined,jongnoStone:T.Material|undefined,kyoboStone:T.Material|undefined;
export class Streetscape {
 group=new T.Group();lastX=Infinity;lastZ=Infinity;revision=-1;buildMs=0;
 // Probe the same upward-facing triangles the player sees. Index nearby
 // sidewalk geometry on rebuild to keep pavement queries local.
 private walkingTiles=new Map<string,number[]>();
 private cacheWalkingSurface(vertices:number[]){
  for(let i=0;i<vertices.length;i+=9){
   const [ax,ay,az,bx,by,bz,cx,cy,cz]=vertices.slice(i,i+9);
   for(let x=Math.floor(Math.min(ax,bx,cx)/8);x<=Math.floor(Math.max(ax,bx,cx)/8);x++)
    for(let z=Math.floor(Math.min(az,bz,cz)/8);z<=Math.floor(Math.max(az,bz,cz)/8);z++){
     const key=x+'_'+z;let bucket=this.walkingTiles.get(key);if(!bucket)this.walkingTiles.set(key,bucket=[]);
     bucket.push(ax,ay,az,bx,by,bz,cx,cy,cz);
    }
  }
 }
 walkingHeight(x:number,z:number){
  const bin=this.walkingTiles.get(Math.floor(x/8)+'_'+Math.floor(z/8));if(!bin)return;
  let highest:number|undefined;
  for(let i=0;i<bin.length;i+=9){
   const ax=bin[i],ay=bin[i+1],az=bin[i+2],bx=bin[i+3]-ax,bz=bin[i+5]-az,cx=bin[i+6]-ax,cz=bin[i+8]-az;
   const det=bx*cz-cx*bz;if(Math.abs(det)<1e-8)continue;
   const u=((x-ax)*cz-(z-az)*cx)/det,v=(bx*(z-az)-bz*(x-ax))/det;
   if(u>=0&&v>=0&&u+v<=1){const h=ay+u*(bin[i+4]-ay)+v*(bin[i+7]-ay);highest=Math.max(highest??-Infinity,h);}
  }
  return highest;
 }
 constructor(private terrain:Terrain,scene:T.Scene){scene.add(this.group);}
 needsUpdate(x:number,z:number,revision:number){return this.revision!==revision||Math.hypot(x-this.lastX,z-this.lastZ)>60;}
 update(x:number,z:number,roads:Road[],buildings:Building[],revision:number){if(!this.needsUpdate(x,z,revision))return;const start=performance.now();this.lastX=x;this.lastZ=z;this.revision=revision;for(const o of [...this.group.children]){this.group.remove(o);if(o instanceof T.Mesh){if(o instanceof T.InstancedMesh)o.dispose();o.geometry.dispose();}}
 const segments=walkSegments(roads,buildings,x,z,280,true),shoulders:number[]=[],tops:number[]=[],jongnoTops:number[]=[],kyoboTops:number[]=[],edges:number[]=[],batch=new Batch(),props=new Set<string>();
 const drape=createDraper((x,z)=>this.terrain.height(x,z));
 const quad=(out:number[],a:number[],b:number[],c:number[],d:number[])=>{const lift=a[1]-this.terrain.height(a[0],a[2]);if([b,c,d].every(p=>Math.abs(p[1]-this.terrain.height(p[0],p[2])-lift)<.0001)){drape.append(out,[a[0],a[2]],[c[0],c[2]],[b[0],b[2]],lift);drape.append(out,[a[0],a[2]],[d[0],d[2]],[c[0],c[2]],lift);}else out.push(...a,...c,...b,...a,...d,...c);};
 // Pave the outside of the traced curbs. Lower their lip where a zebra meets the sidewalk.
 if(Math.abs(x+27)<330&&Math.abs(z-445)<350){
  // Dark planting occupies the western end in the aerial. Keep the waiting
  // area and the ramp beyond it available to pedestrians.
  const bed=[[-41.7,437.8],[-38.8,435.2],[-23.7,435.4],[-22.4,441.2],[-39.7,439.9]];
  shrubBeds(batch,[{kind:'garden',ring:bed}],(px,pz)=>this.terrain.height(px,pz)+.34,90);
  const cells=T.ShapeUtils.triangulateShape(slipIsland.map(([px,pz])=>new T.Vector2(px,pz)),[]);
  for(const [a,b,c] of cells)drape.append(jongnoTops,slipIsland[a],slipIsland[c],slipIsland[b],.332);
 }
 for(const survey of [{curbs:[slipOuterCurb],crossings:[slipCrossing],z:445},{curbs:jongnoCurbs,crossings:jongnoCrossings,z:450},{curbs:sajikCurbs,crossings:sajikCrossingEnds,z:-125}]){
  if(Math.abs(x-12)>=330||Math.abs(z-survey.z)>=350)continue;
  for(const chain of survey.curbs)for(let i=1;i<chain.length;i++){
   const a=chain[i-1],b=chain[i],dx=b[0]-a[0],dz=b[1]-a[1],len=Math.hypot(dx,dz),nx=-dz/len,nz=dx/len;
   // The west slip lane and the Cheonggyecheon-ro turn remain open.
   if(chain===jongnoCurbs[1]&&a[1]>=449&&b[1]<=463||chain===jongnoCurbs[2]&&a[1]>=504)continue;
   // A common offset at each vertex joins adjacent cap and paving meshes.
   const corner=(j:number)=>{
    if(j===0||j===chain.length-1)return [nx,nz];
    const prev=chain[j-1],v=chain[j],next=chain[j+1];
    const ax=v[0]-prev[0],az=v[1]-prev[1],bx=next[0]-v[0],bz=next[1]-v[1];
    const al=Math.hypot(ax,az),bl=Math.hypot(bx,bz),dot=(ax*bx+az*bz)/(al*bl);
    const divisor=Math.max(.5,1+dot);
    return [(-az/al-bz/bl)/divisor,(ax/al+bx/bl)/divisor];
   };
   const startNormal=corner(i-1),endNormal=corner(i);
   const steps=Math.ceil(len/1.4),point=(t:number,w:number,lift:number)=>{
    const px=a[0]+dx*t+(startNormal[0]+(endNormal[0]-startNormal[0])*t)*w;
    const pz=a[1]+dz*t+(startNormal[1]+(endNormal[1]-startNormal[1])*t)*w;return [px,this.terrain.height(px,pz)+lift,pz];};
   const lip=(t:number)=>{const [px,,pz]=point(t,0,0);let nearest=Infinity;for(const c of survey.crossings)for(const p of [c.a,c.b])nearest=Math.min(nearest,Math.hypot(px-p[0],pz-p[1]));return (survey.curbs===sajikCurbs?.239:.235)+.10*Math.max(0,Math.min(1,nearest-2.6));};
   for(let j=0;j<steps;j++){
    const t=j/steps,u=(j+1)/steps,h=lip(t),k=lip(u);
    quad(edges,point(t,0,.22),point(u,0,.22),point(u,0,k),point(t,0,h));
    quad(edges,point(t,0,h),point(u,0,k),point(u,.24,k),point(t,.24,h));
    quad(jongnoTops,point(t,.24,h),point(u,.24,k),point(u,surveyedWalkWidth,.34),point(t,surveyedWalkWidth,.34));
    // Granite kerbstones meet across the cap. Drain slots stay in the gutter
    // on straight approaches and out of the lowered pedestrian crossings.
    const yaw=-Math.atan2(dz,dx);
    if(j>0&&h>.328){
     const [px,py,pz]=point(t,.12,h);
     batch.box(px,py+.003,pz,.014,.006,.235,metal,yaw);
    }
    if(!onPhotographedDrain(chain,a,b)&&len>12&&j===Math.floor(steps/2)&&h>.328){
     const [px,py,pz]=point((t+u)/2,-.245,.233);
     batch.box(px,py,pz,.66,.009,.36,metal,yaw);
     for(let bar=-3;bar<=3;bar++)
      batch.box(px+dx/len*bar*.081,py+.009,pz+dz/len*bar*.081,.036,.011,.31,curbIron,yaw);
    }
    if(chain===jongnoCurbs[1]&&a[1]>=463){
     const p=point((t+u)/2,.62,(h+k)/2+(.34-(h+k)/2)*(.62-.24)/(surveyedWalkWidth-.24)+.01);
     const yaw=-Math.atan2(dz,dx);
     for(const off of [-.112,-.037,.037,.112])
      batch.box(p[0]+nx*off,p[1],p[2]+nz*off,len/steps-.009,.018,.066,yellow,yaw);
    }
   }
  }
 }
 for(const s of segments){if(overlapsJongno((s.ax+s.bx)/2,(s.az+s.bz)/2,3.5)||onSajikRoad((s.ax+s.bx)/2,(s.az+s.bz)/2,3.5))continue;const {ax,az,bx,bz,nx,nz,width}=s;
 // A flush edge for narrow residential roads, clipped like paving. This is
 // visual trim only, never a new sidewalk, pedestrian route or furniture site.
 if(s.road.width<7){
  const at=(x:number,z:number,w:number,lift:number)=>{
   const px=x+nx*w,pz=z+nz*w;
   return [px,this.terrain.height(px,pz)+lift,pz];
  };
  quad(shoulders,at(ax,az,-.14,.2),at(bx,bz,-.14,.2),at(bx,bz,width,.2),at(ax,az,width,.2));
  quad(edges,at(ax,az,width-.14,.22),at(bx,bz,width-.14,.22),at(bx,bz,width,.22),at(ax,az,width,.22));
  quad(edges,at(ax,az,width,.22),at(bx,bz,width,.22),at(bx,bz,width,0),at(ax,az,width,0));
  continue;
 }
 const point=(px:number,pz:number,lift:number)=>[px,this.terrain.height(px,pz)+lift,pz],a=point(ax,az,.32),b=point(bx,bz,.32),c=point(bx+nx*width,bz+nz*width,.32),d=point(ax+nx*width,az+nz*width,.32);quad(tops,a,b,c,d);quad(edges,point(ax,az,.12),point(bx,bz,.12),b,a);const curbWidth=.16;quad(edges,a,b,point(bx+nx*curbWidth,bz+nz*curbWidth,.34),point(ax+nx*curbWidth,az+nz*curbWidth,.34));
 const ux=(bx-ax)/Math.hypot(bx-ax,bz-az),uz=(bz-az)/Math.hypot(bx-ax,bz-az),yaw=-Math.atan2(uz,ux),cx=(ax+bx)/2,cz=(az+bz)/2;
 // Dark expansion joints and recessed storm drains use measured metre-scale geometry.
 if(Math.floor(s.distance)%8===0)batch.box(cx+nx*.08,this.terrain.height(cx,cz)+.342,cz+nz*.08,.025,.006,.16,metal,yaw);
 if(Math.floor(s.distance)%42<2){const px=cx-nx*.35,pz=cz-nz*.35,y=this.terrain.height(px,pz)+.224;batch.box(px,y,pz,.85,.015,.42,metal,yaw);for(let j=-3;j<=3;j++)batch.box(px+ux*j*.1,y+.012,pz+uz*j*.1,.035,.012,.35,paint,yaw);}
 const key=`${s.road.id}_${Math.round(nx)}_${Math.round(nz)}_${Math.floor(s.distance/65)}`;if(width<1.6||Math.floor(s.distance)%65>=2||props.has(key))continue;props.add(key);const px=cx+nx*(width-.5),pz=cz+nz*(width-.5),base=this.terrain.height(px,pz)+.32,type=Math.abs(Math.round(cx+cz))%4;
 if(type===0){for(const side of [-1,1])batch.box(px+ux*side*.62,base+.3,pz+uz*side*.62,.12,.6,.5,metal,yaw);for(let n=0;n<4;n++)batch.box(px+nx*(n*.14-.21),base+.56,pz+nz*(n*.14-.21),1.7,.065,.11,wood,yaw);for(let n=0;n<3;n++)batch.box(px+nx*.3,base+.78+n*.14,pz+nz*.3,1.7,.1,.065,wood,yaw);}
 else if(type===1){batch.cylinder(px,base+.46,pz,.25,.92,metal);batch.cylinder(px,base+.94,pz,.28,.05,paint);for(let n=0;n<6;n++)batch.box(px-.23+n*.09,base+.55,pz-.255,.035,.65,.02,paint);}
 else if(type===2){batch.box(px,base+.55,pz,.7,1.1,.4,paint,yaw);batch.box(px+nx*.22,base+.55,pz+nz*.22,.6,.95,.03,metal,yaw);for(let n=0;n<5;n++)batch.box(px+nx*.24,base+.2+n*.1,pz+nz*.24,.5,.025,.025,paint,yaw);}
 // No invented sidewalk trees: every registered street tree (서울시 가로수 위치정보) is planted from the tile data.
 // Short bollards leave the clear walking path between the curb and furnishings.
 if(s.road.width>12){batch.cylinder(cx+nx*.32,base+.4,cz+nz*.32,.09,.8,metal);batch.cylinder(cx+nx*.32,base+.65,cz+nz*.32,.095,.1,yellow);}
 }
 // Paved forecourts fill the setback between mapped frontage and sidewalk, without covering carriageways.
 const roadIndex=new RoadIndex(roads,x,z,330);
 const frontageBins=new Map<string,{id:number;ring:{x:number;z:number}[]}[]>();
 for(const b of buildings){if(b.type==='construction')continue;const xs=b.ring.map(p=>p[0]),zs=b.ring.map(p=>p[1]),minX=Math.min(...xs),maxX=Math.max(...xs),minZ=Math.min(...zs),maxZ=Math.max(...zs);if(maxX<x-260||minX>x+260||maxZ<z-260||minZ>z+260)continue;const item={id:b.id,ring:b.ring.map(p=>({x:p[0],z:p[1]}))};for(let xx=Math.floor(minX/32);xx<=Math.floor(maxX/32);xx++)for(let zz=Math.floor(minZ/32);zz<=Math.floor(maxZ/32);zz++){const key=`${xx}_${zz}`,bin=frontageBins.get(key)||[];bin.push(item);frontageBins.set(key,bin);}}

 for(const building of buildings){if(isGojongPart(building.id)||isMapoLandmark(building.id)||isNativeSite(building.id)||building.type==='construction'||building.palace||!building.name||building.ring.every(p=>Math.hypot(p[0]-x,p[1]-z)>200))continue;
  const entrance=building.id===KYOBO_ID?kyoboEntrance(building):undefined;
  const ring=building.ring,area=ring.reduce((sum,p,i)=>sum+p[0]*ring[(i+1)%ring.length][1]-ring[(i+1)%ring.length][0]*p[1],0),side=area>0?1:-1;
  for(let i=0;i<ring.length;i++){const a=ring[i],b=ring[(i+1)%ring.length],len=Math.hypot(b[0]-a[0],b[1]-a[1]);if(len<8)continue;const ux=(b[0]-a[0])/len,uz=(b[1]-a[1])/len,nx=uz*side,nz=-ux*side,mx=(a[0]+b[0])/2,mz=(a[1]+b[1])/2;
   const near=roadIndex.near(mx,mz).filter(s=>s.road.width>7).map(s=>({s,p:projectToRoad(mx,mz,s)})).sort((a,b)=>a.p.distance-b.p.distance)[0];if(!near||near.p.distance>40||(near.p.x-mx)*nx+(near.p.z-mz)*nz<=0)continue;
   const depth=Math.min(25,near.p.distance-near.s.road.width/2-.3);if(depth<2)continue;
   const forecourt=entrance&&entrance.onWest(a)&&entrance.onWest(b);
   if(forecourt)kyoboStone??=kyoboForecourtMaterial(entrance);
   for(let u=0;u<len;u+=3)for(let d=.5;d<depth;d+=3){const coords=[[u,d],[Math.min(u+3,len),d],[Math.min(u+3,len),Math.min(d+3,depth)],[u,Math.min(d+3,depth)]].map(([uu,dd])=>({x:a[0]+ux*uu+nx*dd,z:a[1]+uz*uu+nz*dd}));if(coords.some(p=>overlapsJongno(p.x,p.z,.35)||onSajikRoad(p.x,p.z,.35)))continue;if(coords.some(p=>roadIndex.near(p.x,p.z).some(s=>projectToRoad(p.x,p.z,s).distance<s.road.width/2+.2)))continue;if(coords.some(p=>(frontageBins.get(`${Math.floor(p.x/32)}_${Math.floor(p.z/32)}`)||[]).some(other=>other.id!==building.id&&inside(p,other.ring))))continue;const ps=coords.map(p=>[p.x,this.terrain.height(p.x,p.z)+.275,p.z]);quad(forecourt?kyoboTops:tops,ps[0],ps[1],ps[2],ps[3]);}
  }
 }
 if(Math.abs(x+12)<330&&Math.abs(z-483)<320)this.group.add(jongnoDrain((px,pz)=>this.terrain.height(px,pz)));
 this.walkingTiles.clear();this.cacheWalkingSurface(tops);this.cacheWalkingSurface(jongnoTops);this.cacheWalkingSurface(kyoboTops);
 const add=(values:number[],mat:T.Material)=>{if(!values.length)return;const g=new T.BufferGeometry();g.setAttribute('position',new T.Float32BufferAttribute(values,3));const uv:number[]=[];for(let i=0;i<values.length;i+=3)uv.push(values[i]/2,values[i+2]/2);g.setAttribute('uv',new T.Float32BufferAttribute(uv,2));g.computeVertexNormals();const mesh=new T.Mesh(g,mat);mesh.receiveShadow=true;this.group.add(mesh);};
 paving??=styleMaterial(pavementMaterial(),{surface:true,snowy:true});curb??=styleMaterial(masonry('concrete_wall_006','#bdbeb8',1.5),{surface:true,snowy:true});paving.side=curb.side=T.DoubleSide;add(tops,paving);add(shoulders,paving);if(kyoboStone)add(kyoboTops,kyoboStone);if(jongnoTops.length){jongnoStone??=styleMaterial(jongnoPavers(),{surface:true,snowy:true});jongnoStone.side=T.DoubleSide;add(jongnoTops,jongnoStone);}add(edges,curb);batch.flush(this.group);this.buildMs=+(performance.now()-start).toFixed(2);
 }
}
