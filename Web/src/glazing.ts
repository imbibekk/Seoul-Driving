import {isOpenRoof} from './canopies';
import * as T from 'three';
import type {Building} from './city';
/**
 * Window glass for the browser edition, adapted from the native build's Tools/facade.ush.
 *
 * Each pane traces the view ray into a furnished room and reflects the buildings across the street. The native build samples a
 * city-wide silhouette texture for those reflections. Here a height field is drawn from the footprints that are already loaded.
 */
const SIZE=1024,SPAN=1536,LOW=-60,RANGE=640;
export const cityField={map:{value:new T.DataTexture(new Uint8Array(4),1,1) as T.Texture},rect:{value:new T.Vector3(0,0,SPAN)},on:{value:0},allowed:true};
cityField.map.value.needsUpdate=true;
/** Altitude (m) as an 8-bit level; 0 is reserved for open ground. */
export const fieldLevel=(top:number)=>Math.max(1,Math.min(255,Math.round((top-LOW)/RANGE*255)));
export class CityField{
 private canvas=document.createElement('canvas');private texture:T.CanvasTexture;private x=Infinity;private z=Infinity;private revision=-1;
 constructor(){this.canvas.width=this.canvas.height=SIZE;const t=this.texture=new T.CanvasTexture(this.canvas);t.colorSpace=T.NoColorSpace;t.flipY=false;t.generateMipmaps=false;t.minFilter=t.magFilter=T.LinearFilter;}
 update(x:number,z:number,revision:number,buildings:()=>Iterable<Building>,ground:(x:number,z:number)=>number){
  if(revision===this.revision&&Math.hypot(x-this.x,z-this.z)<260)return;
  this.x=x;this.z=z;this.revision=revision;const c=this.canvas.getContext('2d')!,k=SIZE/SPAN,half=SPAN/2;
  c.setTransform(1,0,0,1,0,0);c.fillStyle='#000';c.fillRect(0,0,SIZE,SIZE);c.setTransform(k,0,0,k,(half-x)*k,(half-z)*k);
  const near:[number,Building][]=[];
  for(const b of buildings()){const p=b.ring[0];if(!p||Math.abs(p[0]-x)>half+60||Math.abs(p[1]-z)>half+60||isOpenRoof(b)||b.type==='construction')continue;near.push([ground(p[0],p[1])+b.height,b]);}
  near.sort((a,b)=>a[0]-b[0]);
  for(const [top,b] of near){const v=fieldLevel(top);c.fillStyle=`rgb(${v},${v},${v})`;c.beginPath();b.ring.forEach((p,i)=>i?c.lineTo(p[0],p[1]):c.moveTo(p[0],p[1]));c.fill();}
  this.texture.needsUpdate=true;cityField.map.value=this.texture;cityField.rect.value.set(x,z,SPAN);cityField.on.value=cityField.allowed?1:0;
 }
}

/** Needs windowHash and windowTangent from window-lighting.ts. */
export const glazingGLSL=`
uniform sampler2D uCityField;uniform vec3 uCityRect;uniform float uCityOn;
/** Daylit room behind the pane: back wall, side walls, ceiling fixtures, floor, furniture and blinds. */
vec3 daylitRoom(vec3 world,vec3 n,vec3 plan,vec3 toEye,float home){
 float key=abs(plan.x);vec2 tangent=windowTangent(n);
 vec2 size=vec2(3.2,1./max(plan.z,.05));
 vec2 cell=vec2(dot(world.xz,tangent)/size.x,(world.y-plan.y)*plan.z),grid=floor(cell),q=fract(cell);
 vec2 footprint=fwidth(cell);float blur=smoothstep(.22,.8,max(footprint.x,footprint.y));
 float suite=windowHash(vec2(floor((grid.x+mod(key,5.))/3.),grid.y+key)),seed=windowHash(grid+vec2(key,11.)),kit=windowHash(grid.yx+vec2(3.7,key)),floorKey=windowHash(vec2(key,grid.y));
 vec3 bulb=mix(mix(vec3(.80,.92,1.),vec3(1.,.92,.80),floorKey),vec3(1.,.74,.48),max(home,step(.86,suite)));
 float occupied=mix(step(.36,floorKey*.5+suite*.5)*step(.1,seed),step(.72,seed),home);
 vec3 mean=vec3(.030,.037,.042)+bulb*occupied*.035;
 if(blur>.995)return mean;
 // Refraction flattens steep views, as in the native material.
 vec2 slope=vec2(-dot(toEye.xz,tangent),-toEye.y)/max(.06,dot(toEye.xz,n.xz));slope*=inversesqrt(1.+.122*dot(slope,slope));
 vec2 at=q*size,travel=mix(at,size-at,step(0.,slope))/max(vec2(.0001),abs(slope));
 float depth=mix(4.7,3.5,home),reach=min(depth,min(travel.x,travel.y));
 vec2 hit=(at+slope*reach)/size;
 // Daylight falls off with depth into the room; ceiling lighting takes over at the back.
 float day=exp(-reach*.42);
 vec3 room=vec3(.028,.033,.036)+vec3(.105,.118,.126)*day+bulb*occupied*.085;
 if(reach>=depth-.001){
  room*=.55+.4*hit.y;
  if(abs(hit.x-.42)<.22&&abs(hit.y-.57)<.15)room*=mix(.35,1.5,step(.5,kit));
  if(hit.x>.84&&hit.y<.74)room*=.35;
 }else if(travel.x<travel.y){
  room*=.62+.34*hit.y;if(hit.y<.05)room*=.55;
 }else if(slope.y>0.){
  vec2 lamp=abs(fract(vec2(hit.x*2.,reach*.55)+vec2(.12*kit,floorKey*.4))-.5);
  float fixture=(1.-smoothstep(.08,.1,lamp.y))*step(lamp.x,.34);
  room=room*1.15+bulb*occupied*fixture*mix(.85,.3,home);
 }else room*=.42;
 // Desks, monitors, shelving and sofas on a plane 1.2 m behind the glass.
 vec2 item=(at+slope*1.2)/size;
 if(reach>1.2&&item.x>0.&&item.x<1.&&item.y>0.&&item.y<1.){
  if(home>.5){
   if(abs(item.x-.55)<.36&&item.y<.3)room*=.34;
   if(abs(item.x-.2)<.018&&item.y<.66)room*=.3;
   if(abs(item.x-.2)<.09&&abs(item.y-.65)<.06)room=bulb*(.09+.35*occupied);
  }else if(kit>.55){
   float d=fract(item.x*2.);
   if(item.y<.27)room*=.4;
   if(abs(d-.45)<.22&&abs(item.y-.42)<.085)room=vec3(.014,.02,.024);
   if(abs(d-.45)<.028&&abs(item.y-.31)<.05)room*=.2;
  }else if(kit>.3){if(item.y<.2||abs(item.x-kit)<.02)room*=.35;}
  else if(item.y<.64&&abs(item.x-.76)<.15)room*=.45;
 }
 // Curtains in homes, roller and slatted blinds in offices.
 float cover=step(.62,seed)*(.14+.7*suite);
 if(home>.5){
  float cloth=step(min(q.x,1.-q.x),.06+.42*suite*step(.35,seed));
  room=mix(room,vec3(.31,.295,.27)*(.72+.18*sin(q.x*62.+seed*5.)),cloth*.88);
 }else if(q.y>1.-cover){
  float slat=mix(.8,.55+.45*step(.35,fract(at.y*18.)),1.-smoothstep(.004,.02,footprint.y));
  room=mix(room,vec3(.27,.275,.265)*slat,.9);
 }
 return mix(room,mean,blur);
}
/** Radiance and coverage of the buildings mirrored in a pane. a = how much of the sky they hide. */
vec4 mirroredCity(vec3 world,vec3 n,vec3 ray,vec3 sunColor,vec3 sunDir,float night){
 float flat2=length(ray.xz);if(uCityOn<.5||flat2<.12)return vec4(0.);
 vec2 dir=ray.xz/flat2,origin=world.xz+n.xz*4.5;float incline=ray.y/flat2,cover=0.,dist=0.,top=0.,prev=4.;
 for(int i=0;i<16;i++){
  float t=4.+float(i)*(3.1+.62*float(i));vec2 p=(origin+dir*t-uCityRect.xy)/uCityRect.z+.5;
  if(p.x<0.||p.y<0.||p.x>1.||p.y>1.)break;
  float v=textureLod(uCityField,p,0.).r;
  if(v>.002){float roof=v*${RANGE}.+(${LOW}.);float c=smoothstep(-1.,1.5,roof-world.y-incline*t);if(c>cover){cover=c;dist=t;top=roof;}if(c>.99)break;}
  prev=t;
 }
 if(cover<.01)return vec4(0.);
 // The mirrored façade: floors and bays at real scale, sunlit or shaded according to which way it faces.
 vec2 at=origin+dir*dist;float y=world.y+incline*dist;
 vec2 f=vec2(dot(at,vec2(dir.y,-dir.x))/3.3,y/3.5),o=abs(fract(f)-.5),fw=fwidth(f);
 float bay=mix(1.-smoothstep(.34,.38,o.x),.72,smoothstep(.12,.45,fw.x))*mix(1.-smoothstep(.29,.33,o.y),.62,smoothstep(.12,.45,fw.y));
 float id=windowHash(floor(at/38.)+vec2(floor(top*.2),7.));
 vec3 wall=mix(vec3(.34,.325,.30),vec3(.15,.165,.18),step(.42,id))*(.75+.5*id);
 float lit=clamp(dot(vec2(-dir.x,-dir.y),sunDir.xz)*1.2,0.,1.);
 vec3 light=vec3(.30,.34,.40)+sunColor*lit*.17;
 vec3 c=mix(wall*light,vec3(.055,.075,.09)+vec3(.05,.06,.07)*id,bay);
 // After dark the same façades show whole lit floors broken up by suites, as in window-lighting.ts.
 if(night>.001){
  float shift=floor(id*97.),floorOn=windowHash(vec2(floor(f.y),shift)),suiteOn=windowHash(vec2(floor(f.x/4.),floor(f.y)+shift));
  float on=mix(step(.62,floorOn)*step(.2,suiteOn),.32,smoothstep(.3,1.2,max(fw.x,fw.y)));
  c=mix(c,wall*.012+mix(vec3(.80,.93,1.),vec3(1.,.74,.48),step(.72,suiteOn))*bay*on*.62,night);
 }
 return vec4(c,cover);
}
`;
