import * as T from 'three';
import {mergeGeometries} from 'three/addons/utils/BufferGeometryUtils.js';
import {busHeaderSurface} from './bus-cab';
import type {BusService} from './traffic';

// Four strips of one atlas: front LED, rear LED, printed side number, and
// original non-commercial artwork for the panel between the wheel arches.
const artwork=new Map<string,{led:T.MeshBasicMaterial;print:T.MeshStandardMaterial}>();
export function busServiceKey(service:BusService){return [service.number,service.destination,service.via].join('/');}
function materials(service:BusService){
 const key=busServiceKey(service);
 const existing=artwork.get(key);if(existing)return existing;
 const c=document.createElement('canvas');c.width=1024;c.height=512;
 const ctx=c.getContext('2d')!;
 const text=(s:string,x:number,y:number,size:number,col:string,max:number,align:CanvasTextAlign='left')=>{
  ctx.textAlign=align;ctx.font='bold '+size+'px "Apple SD Gothic Neo", sans-serif';ctx.fillStyle=col;ctx.fillText(s,x,y,max);
 };
 ctx.fillStyle='#101514';ctx.fillRect(0,0,1024,256);
 text(service.number,25,110,128,'#e5f75d',284);
 text(service.destination,335,99,89,'#e5f75d',666);
 ctx.save();ctx.translate(512,0);ctx.scale(1.75,1);
 text(service.number,0,239,127,'#e5f75d',730,'center');ctx.restore();
 ctx.fillStyle='rgba(9,16,13,.48)';
 for(let x=0;x<c.width;x+=6)ctx.fillRect(x,0,1.4,256);
 for(let y=0;y<256;y+=6)ctx.fillRect(0,y,1024,1.4);
 ctx.fillStyle='#191e23';ctx.fillRect(0,256,1024,128);
 ctx.save();ctx.translate(512,0);ctx.scale(1.75,1);
 text(service.number,0,370,130,'#f5f5f0',640,'center');ctx.restore();
 ctx.fillStyle='#e8ede7';ctx.fillRect(0,384,1024,128);
 ctx.fillStyle='#2b6a68';ctx.fillRect(0,384,20,128);
 text('횡단보도 앞에서는 천천히',48,463,70,'#244e51',750);
 text('보행자 먼저',815,475,31,'#2a666a',180);
 for(let i=0;i<4;i++){ctx.fillStyle='#8cb3a2';ctx.fillRect(818+i*44,406,26,22);}
 // Extend each face's own edge colour into a 64 px gutter above and below
 // its artwork. Distant minification can sample the gutter without picking up
 // the neighbouring cream advertisement or dark destination surround.
 const padded=document.createElement('canvas');padded.width=1024;padded.height=1024;
 const pc=padded.getContext('2d')!;
 for(let row=0;row<4;row++){
  const y=row*128,target=row*256;
  pc.drawImage(c,0,y,1024,1,0,target,1024,64);
  pc.drawImage(c,0,y,1024,128,0,target+64,1024,128);
  pc.drawImage(c,0,y+127,1024,1,0,target+192,1024,64);
 }
 const map=new T.CanvasTexture(padded);map.colorSpace=T.SRGBColorSpace;map.anisotropy=4;
 const mats={led:new T.MeshBasicMaterial({map,toneMapped:false}),print:new T.MeshStandardMaterial({map,roughness:.66})};
 artwork.set(key,mats);return mats;
}
function strip(g:T.BufferGeometry,row:number){
 const uv=g.getAttribute('uv');
 for(let i=0;i<uv.count;i++)uv.setXY(i,.002+.996*uv.getX(i),1-(row+1)/4+64.5/1024+127/1024*uv.getY(i));
 return g;
}
function sidePlane(sign:number,z:number,y:number,w:number,h:number,row:number){
 return strip(new T.PlaneGeometry(w,h).rotateY(sign*Math.PI/2).translate(sign*1.267,y,z),row);
}
function joined(parts:T.BufferGeometry[]){
 const merged=mergeGeometries(parts);parts.forEach(p=>p.dispose());return merged;
}
export function serviceSigns(service:BusService,proxy=false){
 const {led,print}=materials(service);
 const front=proxy?new T.PlaneGeometry(2.01,.24).rotateY(Math.PI).translate(0,2.76,-5.055):busHeaderSurface();
 const leds=joined([strip(front,0),strip(new T.PlaneGeometry(.96,.24).translate(0,2.53,5.085),1)]);
 const printFaces=[-1,1].map(s=>sidePlane(s,2.68,1.66,1.22,.29,2));
 printFaces.push(sidePlane(-1,.09,1.02,4.05,.59,3));
 const group=new T.Group();
 group.add(new T.Mesh(leds,led),new T.Mesh(joined(printFaces),print));
 group.children[0].name='Bus LED service boards';group.children[1].name='Bus printed side panels';
 group.children[1].receiveShadow=true;return group;
}
