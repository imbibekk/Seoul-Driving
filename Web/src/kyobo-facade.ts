import * as T from 'three';
import {worldStyle} from './world-style';
import {buildKyoboLobby} from './kyobo-lobby';
import {Batch,type Building,type Road} from './city';
import {RoadIndex} from './road-index';
import {frontageFacesRoad,PILOT_PIER} from './pilot-frontage';
import {kyoboEntrance,KYOBO_ID} from './kyobo-entrance';
export {KYOBO_ID} from './kyobo-entrance';
/** Original lettering and illustration for the rotating street board. */
function streetBoard(w:number,h:number){
 const c=document.createElement('canvas');c.width=1024;c.height=384;
 const ctx=c.getContext('2d')!,sky=ctx.createLinearGradient(0,0,0,384);
 sky.addColorStop(0,'#d1dfd9');sky.addColorStop(.65,'#f0e7cc');sky.addColorStop(1,'#d7d4b9');
 ctx.fillStyle=sky;ctx.fillRect(0,0,1024,384);
 for(const [y,color,amp,phase] of [[305,'#a7b6a3',32,.6],[345,'#7e9b88',25,2.2],[364,'#587968',18,.3]] as const){
  ctx.fillStyle=color;ctx.beginPath();ctx.moveTo(0,384);
  for(let x=0;x<=1024;x+=4)ctx.lineTo(x,y+amp*(Math.sin(x*.009+phase)*.65+Math.sin(x*.017+phase)*.35));
  ctx.lineTo(1024,384);ctx.closePath();ctx.fill();
 }
 ctx.fillStyle='#354842';ctx.textAlign='center';ctx.font='500 57px serif';
 ctx.fillText('길을 건너면',510,145);ctx.fillText('또 한 장의 서울',520,222);
 ctx.font='21px sans-serif';ctx.textAlign='left';ctx.fillText('광화문글판',32,44);
 const map=new T.CanvasTexture(c);map.colorSpace=T.SRGBColorSpace;map.anisotropy=8;
 return new T.Mesh(new T.PlaneGeometry(w,h),new T.MeshStandardMaterial({map,roughness:.85,emissiveMap:map,emissive:'#d9e0d3',emissiveIntensity:.12}));
}
/** Original geometry interpreted from the Seoul city photo reference; no photograph is used as a texture.
 * https://mediahub.seoul.go.kr/archives/2000721 (2021: facade reference, not current road layout).
 * Preserve the mapped footprint/height. Brown horizontal spandrels replace generic punched windows.
 */
export function makeKyoboFacade(buildings:Building[],roads:Road[],labels=true){
 const group=new T.Group();group.name='Kyobo reference facade';
 const b=buildings.find(b=>b.id===KYOBO_ID);if(!b)return group;
 const batch=new Batch(),index=new RoadIndex(roads,80,340,300);
 const bronze=new T.MeshStandardMaterial({color:'#8b7a69',roughness:.68,metalness:.18});
 const joint=new T.MeshStandardMaterial({color:'#513d30',roughness:.75});
 const glass=new T.MeshPhysicalMaterial({color:'#91aab9',roughness:.24,metalness:.55,clearcoat:.65,envMapIntensity:.9});
 const lobby=new T.MeshPhysicalMaterial({color:'#263a3a',roughness:.19,metalness:.45,clearcoat:1});
 const pale=new T.MeshStandardMaterial({color:'#c6b4a0',roughness:.8});
 // The south end facing Jongno is a blue curtain wall with a tall recessed centre bay.
 // Its elevation differs from the banded long facade (Sgroey, 22 August 2024).
 const endGlass=['#354855','#506878','#718a9c','#92a9bb'].map(color=>
  new T.MeshPhysicalMaterial({color,roughness:.22,metalness:.28,clearcoat:.6}));
 const spine=new T.MeshStandardMaterial({color:'#3a494e',roughness:.44,metalness:.32});
 const area=b.ring.reduce((sum,p,i)=>sum+p[0]*b.ring[(i+1)%b.ring.length][1]-b.ring[(i+1)%b.ring.length][0]*p[1],0),side=area>0?1:-1;
 const base=4.2,top=b.height-5.2,rows=22,storey=(top-base)/rows;
 // Kyobo's photographed office lights form runs along the ribbon windows.
 // The existing geometry supplies the bronze mullions and opaque spandrels.
 glass.onBeforeCompile=shader=>{
  shader.uniforms.kyoboDusk=worldStyle.night;
  shader.vertexShader='varying vec3 vOffice;\n'+shader.vertexShader;
  shader.vertexShader=shader.vertexShader.replace('#include <project_vertex>','#include <project_vertex>\n vOffice=(modelMatrix*vec4(transformed,1.)).xyz;');
  shader.fragmentShader='varying vec3 vOffice;uniform float kyoboDusk;\nfloat tenantHash(vec2 p){return fract(sin(dot(p,vec2(127.1,311.7)))*43758.5453); }\n'+shader.fragmentShader;
  shader.fragmentShader=shader.fragmentShader.replace('#include <opaque_fragment>',`
   vec3 wn=inverseTransformDirection(normal,viewMatrix);
   float along=abs(wn.x)>.5?vOffice.z:vOffice.x;
   float pane=floor(along/1.55),fy=(vOffice.y-${base.toFixed(3)})/${storey.toFixed(4)};
   float level=floor(fy),h=clamp(fract(fy)/.49,0.,1.);
   float tenant=floor((pane+floor(tenantHash(vec2(level,2.))*5.))/4.);
   float seed=tenantHash(vec2(tenant,level)),blind=tenantHash(vec2(pane,level));
   vec3 viewDir=normalize(cameraPosition-vOffice);
   float lateral=abs(wn.x)>.5?viewDir.z:viewDir.x;
   float u=fract(along/1.55-lateral*.32);
   float bulkhead=smoothstep(.68,.86,h+viewDir.y*.21);
   float shade=step(.54,blind)*smoothstep(.04,.06,h-.86+blind*.71);
   float slat=.5+.5*cos(h*75.);
   slat=mix(slat,.5,smoothstep(.04,.13,fwidth(h)));
   vec3 room=mix(vec3(.29,.205,.125),vec3(1.08,.84,.59),bulkhead);
   room*=mix(.60,1.,smoothstep(.03,.11,min(u,1.-u)));
   room=mix(room,vec3(.38,.34,.265)*(.82+.18*slat),shade);
   float on=step(.68,seed)*step(.12,tenantHash(vec2(level,6.)));
   outgoingLight*=.81+.19*blind;
   outgoingLight+=room*kyoboDusk*on*(.63+.39*seed);
   outgoingLight+=vec3(.035,.044,.05)*shade*(1.-kyoboDusk)*(.6+.4*slat);
   #include <opaque_fragment>`);
 };
 glass.customProgramCacheKey=()=> 'kyobo-office-ribbons';
 const sign=(word:string,x:number,y:number,z:number,nx:number,nz:number,width:number)=>{
  if(!labels)return;const canvas=document.createElement('canvas');canvas.width=1024;canvas.height=128;
  const ctx=canvas.getContext('2d')!;ctx.clearRect(0,0,1024,128);ctx.fillStyle='#e4ddd0';ctx.font='600 86px sans-serif';ctx.textAlign='center';ctx.fillText(word,512,94,980);
  const map=new T.CanvasTexture(canvas);map.colorSpace=T.SRGBColorSpace;
  const mesh=new T.Mesh(new T.PlaneGeometry(width,width/8),new T.MeshStandardMaterial({map,transparent:true,alphaTest:.2,roughness:.6}));
  mesh.position.set(x,y,z);mesh.rotation.y=Math.atan2(nx,nz);group.add(mesh);
 };
 const entrance=kyoboEntrance(b);
 for(let i=0;i<b.ring.length;i++){
  const a=b.ring[i],c=b.ring[(i+1)%b.ring.length],dx=c[0]-a[0],dz=c[1]-a[1],len=Math.hypot(dx,dz);if(len<.2)continue;
  const ux=dx/len,uz=dz/len,nx=uz*side,nz=-ux*side,yaw=-Math.atan2(dz,dx),mx=(a[0]+c[0])/2,mz=(a[1]+c[1])/2;
  const emit=(u:number,y:number,out:number,w:number,h:number,d:number,m:T.Material)=>batch.box(a[0]+ux*u+nx*out,y,a[1]+uz*u+nz*out,w,h,d,m,yaw);
  const cut=entrance&&entrance.onWest(a)&&entrance.onWest(c)?entrance:undefined;
  const box=(u:number,y:number,out:number,w:number,h:number,d:number,m:T.Material)=>{
   if(!cut){emit(u,y,out,w,h,d,m);return;}
   const direction=cut.along(c)>cut.along(a)?1:-1,anchor=cut.along(a);
   const limits=[(cut.start-anchor)*direction,(cut.start+cut.width-anchor)*direction].sort((a,b)=>a-b);
   const left=Math.max(u-w/2,limits[0]),right=Math.min(u+w/2,limits[1]);
   if(left>=right||y-h/2>=cut.top){emit(u,y,out,w,h,d,m);return;}
   if(left>u-w/2)emit((u-w/2+left)/2,y,out,left-u+w/2,h,d,m);
   if(right<u+w/2)emit((right+u+w/2)/2,y,out,u+w/2-right,h,d,m);
   if(y+h/2>cut.top)emit((left+right)/2,(cut.top+y+h/2)/2,out,right-left,y+h/2-cut.top,d,m);
  };
  if(nz>.98 && len>25 && mz>380){
   const bay=len*.24,wing=(len-bay)/2;
   box(len/2,b.height/2,.13,len,b.height,.24,spine);
   for(let floor=0;floor<rows;floor++){
    const y=base+floor*storey,mat=endGlass[Math.min(3,Math.floor(floor/5))];
    for(const u of [wing/2,len-wing/2]){
     box(u,y+storey/2,.44,wing-.12,storey-.07,.22,mat);
     box(u,y+storey-.04,.57,wing,.045,.10,joint);
    }
    box(len/2,y+storey/2,.24,bay-.5,storey-.17,.09,endGlass[floor<7?0:1]);
    box(len/2,y+.18,.38,bay,.14,.18,spine);
   }
   for(const side of [-1,1]){
    box(len/2+side*(bay/2+.10),top/2,.58,.42,top,.62,spine);
    for(let i=1;i<6;i++)box((side<0?0:len-wing)+wing*i/6,top/2,.59,.07,top,.1,spine);
   }
   box(len/2,b.height-2.2,.45,len,4.4,.34,spine);
   sign('교보생명',mx+nx*.7,b.height-2.3,mz+nz*.7,nx,nz,10);
   continue;
  }
  // Complete opaque backing covers the old generic window atlas at every viewing distance.
  box(len/2,b.height/2,.12,len,b.height,.22,bronze);
  box(len/2,base/2,.25,len,base,.14,lobby);
  for(let floor=0;floor<rows;floor++){
   const y=base+floor*storey,wh=storey*.49;
   box(len/2,y+wh/2,.28,len-.03,wh,.1,glass);
   box(len/2,y+wh+.06,.36,len,.08,.12,joint);
   box(len/2,y+storey-.035,.32,len,.045,.1,pale);
  }
  // Slender bronze mullions, with no oversized white residential window frames.
  const bays=Math.max(1,Math.round(len/1.55));
  for(let bay=0;bay<=bays;bay++)box(bay*len/bays,(base+top)/2,.38,.065,top-base,.12,joint);
  box(len/2,b.height-.2,.35,len,.3,.45,bronze);
  if(nx>-.98&&len>10&&frontageFacesRoad(index,mx,mz,'교보생명')){
   const entry=Math.min(7,len*.25),u=len/2;
   for(const s of [-1,1])box(u+s*(entry/2+.2),PILOT_PIER.height/2,PILOT_PIER.out,PILOT_PIER.width,PILOT_PIER.height,PILOT_PIER.depth,bronze);
   box(u,3.8,1.4,entry+1.5,.2,2.8,bronze);box(u,1.85,.48,.08,3.7,.12,pale);
   for(const s of [-1,1])box(u+s*.3,1.45,.43,.045,.65,.08,pale);
  }
  // Plain lettering, not a copied logo; only the south face gets the distant identity sign.
  if(nz>.9&&len>25){sign('교보생명',mx+nx*.5,b.height-2.6,mz+nz*.5,nx,nz,12);sign('교보문고',mx+nx*.5,3.05,mz+nz*.5,nx,nz,6);}
 }
 if(entrance){
  const {at,start,width,top,columns,columnDepth,columnOffset,columnWidth,yaw}=entrance;
  const frame=new T.MeshStandardMaterial({color:'#493b36',roughness:.56,metalness:.25});
  const set=(u:number,y:number,out:number,w:number,h:number,d:number,mat:T.Material)=>{
   const p=at(u,out);batch.box(p.x,y,p.z,w,h,d,mat,yaw);
  };
  // Behind the external frame, the west elevation's entrance spans five bays.
  const mid=start+width/2;
  const back=-entrance.inset;
  group.add(buildKyoboLobby(batch,entrance));
  for(const u of [start,start+width])set(u,top/2,back/2,.15,top,-back+.2,frame);
  set(mid,top,back/2,width,.18,-back+.2,frame);
  set(mid,.25,back/2,width,.10,-back+.25,pale);
  for(const u of columns)set(u,top/2,columnOffset,columnWidth,top,columnDepth,frame);
  for(const h of [.50,.72,.98])set(mid,h*top,columnOffset,width+.7,.72,columnDepth,frame);
  // The poetry board changes seasonally. This edition belongs to the game.
  const board=start+width*.50,boardW=width*.45,boardH=top*.41;
  set(board,top*.80,1.63,boardW+.30,boardH+.25,.35,frame);
  set(board,top*.80,1.85,boardW,boardH,.15,pale);
  const pos=at(board,1.96),n=at(0,1),o=at(0,0);
  if(labels){
   const poster=streetBoard(boardW-.10,boardH-.08);
   poster.position.set(pos.x,top*.80,pos.z);poster.rotation.y=Math.atan2(n.x-o.x,n.z-o.z);group.add(poster);
  }
 }
 batch.flush(group);return group;
}
