import * as T from 'three';
import {GLTFLoader} from 'three/addons/loaders/GLTFLoader.js';
import {MeshoptDecoder} from 'three/addons/libs/meshopt_decoder.module.js';
/**
 * The view from behind the wheel, ported from the native build (MetroCockpit.inl, DriverInstruments.h, glass.ush).
 * Models come from pipeline/bake_cockpit.mjs. The seat sits at the driver's eye; exported models face +x.
 */
export const SEAT_LAYER=1;
/** The driver's eye in car space: left seat, 1.2 m up. */
export const EYE=new T.Vector3(-.36,1.2,.19);
const FACE=new T.Matrix4().makeRotationY(Math.PI/2),rad=Math.PI/180;
export function engineHz(speed:number,pedal:number){const v=Math.abs(speed),ratio=speed<0?7.25:v<7?7.6:v<13?4.62:v<19?3.25:2.43;return Math.max(17,Math.min(155,23.4+ratio*v+Math.abs(pedal)*7));}
export function gear(speed:number){return speed<-.05?'R':speed<.05?'P':speed<7?'D1':speed<13?'D2':speed<19?'D3':'D4';}
/** Head sway, engine speed and the wiper cycle. */
export class DriverHead{
 phase=0;waiting=0;pitch=0;side=0;travel=0;last=0;rpm=702;active=false;rest=0;
 update(dt:number,v:number,turn:number,rain:number,pedal:number){
  dt=Math.max(0,Math.min(.12,dt));const f=1-Math.exp(-dt*6),accel=dt>0?(v-this.last)/dt:0;
  this.pitch+=(Math.max(-1.2,Math.min(.85,accel*.115))-this.pitch)*f;
  this.side+=(Math.max(-.023,Math.min(.023,turn*v*v*.00175))-this.side)*f;
  this.rpm+=(engineHz(v,pedal)*30-this.rpm)*f;this.travel+=dt*Math.abs(v);this.last=v;this.waiting-=dt;
  if(rain>0&&this.waiting<=0)this.active=true;
  if(this.active){this.phase+=dt*(.74+.46*rain);if(this.phase>=1){this.active=false;this.phase=0;this.waiting=rain>0?2*(1-rain)**3:0;}}
  this.rest=this.active?0:this.rest+dt;
 }
 /** Degrees from the resting position. */
 get blade(){return 39*(1-Math.cos(this.phase*Math.PI*2));}
 get bounce(){return Math.min(Math.abs(this.last)*.00039,.004)*(Math.sin(this.travel*1.79)+.55*Math.sin(this.travel*3.58));}
}
/** Vertical angle that keeps the native 99 degrees across, within what a tall phone screen can show. */
export function seatFov(aspect:number){return Math.max(48,Math.min(78,2*Math.atan(Math.tan(49.5*rad)/aspect)/rad));}
const glassFragment=`
uniform float seconds,storm,stroke,rest,day;varying vec2 vUv;
void main(){
 // Age each cleared sector from the most recent pass of either blade.
 vec2 q=vec2(-.58+1.86*vUv.x,(1.-vUv.y)*.744-.024);float age=10.;
 for(int i=0;i<2;i++){vec2 r=vec2(.224+.715*float(i)-q.x,q.y);float angle=atan(r.y,r.x),reach=length(r);
  if(reach>.106&&reach<.692&&angle>0.&&angle<1.362){float phase=acos(clamp(1.-angle/.681,-1.,1.))/6.2831853;float prev=stroke>=1.-phase?1.-phase:stroke>=phase?phase:-phase;age=min(age,(stroke-prev)/(.74+.46*storm)+rest);}}
 float grow=clamp((age-.022)*(.32+storm*.83),0.,1.),amount=0.,light=0.;
 for(int n=0;n<2;n++){
  vec2 cell=q*(n==0?34.:81.)+vec2(float(n)*18.9,float(n)*3.71);
  vec3 f=fract(vec3(floor(cell).xyx)*vec3(.1031,.11369,.13787));f+=dot(f,f.yzx+19.19);f=fract((f.xxy+f.yzz)*f.zyx);
  float life=fract(seconds*(.12+f.z*.27)+f.y);vec2 centre=.19+.62*f.xy;centre.y-=pow(life,5.)*.27;
  vec2 at=fract(cell)-centre;at.y*=.83-.22*life;float radius=(.064+.14*f.z)*smoothstep(0.,.18,life),dist=length(at)/max(radius,.001);
  float seen=smoothstep(f.x-.09,f.x+.11,grow*storm)*smoothstep(0.,.1,life)*(1.-smoothstep(.83,1.,life));
  float spec=(1.-smoothstep(0.,.53,length(at/max(radius,.001)-vec2(-.22,-.44))))*1.42,edge=smoothstep(.62,.95,dist);
  float a=seen*(1.-smoothstep(.70,1.15,dist))*(.34+.53*edge+.41*spec);
  if(a>.01)light=spec+edge*.45+.014;amount=max(amount,a);
 }
 gl_FragColor=vec4(vec3(.78,.91,1.)*light*mix(.10,.75,day),amount*.94*clamp(storm*8.,0.,1.));
}`;
type SeatRoad={points:number[][];width:number;kind:string;maxspeed?:string|number|null};
/** The mapped limit of the road under the car, if the map has one. */
export function limitAt(roads:Iterable<SeatRoad>,x:number,z:number):number|undefined{
 let best=Infinity,limit:number|undefined;
 for(const r of roads){if(/foot|path|steps|cycle|pedestrian/.test(r.kind))continue;
  for(let i=1;i<r.points.length;i++){const [ax,az]=r.points[i-1],[bx,bz]=r.points[i],dx=bx-ax,dz=bz-az,t=Math.max(0,Math.min(1,((x-ax)*dx+(z-az)*dz)/(dx*dx+dz*dz||1))),d=Math.hypot(ax+dx*t-x,az+dz*t-z);
   if(d<best&&d<r.width/2+2){best=d;limit=Number.parseInt(String(r.maxspeed??''),10)||undefined;}}}
 return limit;
}
export type SeatState={dt:number;speed:number;steering:number;pedal:number;rain:number;day:number;x:number;z:number;yaw:number;place:string;roads:SeatRoad[];route?:number[][]};
export class DriverSeat{
 readonly object=new T.Group();readonly head=new DriverHead();ready=false;
 private loading?:Promise<void>;private wheel=new T.Group();private arms:T.Group[]=[];private glass?:T.ShaderMaterial;
 private dials?:CanvasRenderingContext2D;private map?:CanvasRenderingContext2D;private screens:T.CanvasTexture[]=[];private feeds:T.MeshBasicMaterial[]=[];private glow:T.MeshStandardMaterial[]=[];
 private rear=new T.WebGLRenderTarget(672,260,{type:T.HalfFloatType,samples:0});private rearView=new T.PerspectiveCamera(48,672/260,.3,600);
 private limit?:number;private limitAtTime=-1e9;private mapAt=-1e9;private rearAt=-1e9;private clock=0;private look={yaw:0,pitch:0,held:false};
 private quat=new T.Quaternion();private spot=new T.Vector3();
 constructor(private scene:T.Scene){this.object.name='Driver seat';this.object.visible=false;this.object.userData.omitWetReflection=true;scene.add(this.object);}
 load(){return this.loading??=(async()=>{
  const gltf=await new GLTFLoader().setMeshoptDecoder(MeshoptDecoder).loadAsync('./models/cockpit.glb');gltf.scene.updateMatrixWorld(true);
  const screen=(h:number)=>{const c=document.createElement('canvas');c.width=640;c.height=h;const t=new T.CanvasTexture(c);t.colorSpace=T.SRGBColorSpace;t.flipY=false;t.anisotropy=8;this.screens.push(t);return {ctx:c.getContext('2d')!,t};};
  const cluster=screen(260),nav=screen(360);this.dials=cluster.ctx;this.map=nav.ctx;
  // The feed spans the whole view behind the car; each mirror shows its own flipped part of it.
  const feed=(x0:number,x1:number,y0:number,y1:number)=>{const m=new T.MeshBasicMaterial({map:this.rear.texture,side:T.DoubleSide,fog:false});m.onBeforeCompile=s=>{s.vertexShader=s.vertexShader.replace('#include <uv_vertex>',`#include <uv_vertex>\n vMapUv=vec2(${x0.toFixed(3)}+(${(x1-x0).toFixed(3)})*uv.x,1.-(${y0.toFixed(3)}+(${(y1-y0).toFixed(3)})*uv.y));`);};m.customProgramCacheKey=()=>`mirror${x0}`;return m;};
  const special:Record<string,T.Material>={M_DashCluster:new T.MeshBasicMaterial({map:cluster.t,side:T.DoubleSide,fog:false}),M_DashMap:new T.MeshBasicMaterial({map:nav.t,side:T.DoubleSide,fog:false}),M_DashMirror:feed(.81,.19,.247,.642),M_DashWing:feed(.996,.676,.29,.691),
   M_DashRain:this.glass=new T.ShaderMaterial({uniforms:{seconds:{value:0},storm:{value:0},stroke:{value:0},rest:{value:0},day:{value:1}},vertexShader:'varying vec2 vUv;void main(){vUv=uv;gl_Position=projectionMatrix*modelViewMatrix*vec4(position,1.);}',fragmentShader:glassFragment,transparent:true,depthWrite:false,side:T.DoubleSide})};
  this.feeds=Object.entries(special).filter(([k])=>k!=='M_DashRain').map(([,m])=>m as T.MeshBasicMaterial);
  const plain=new Map<string,T.Material>(),material=(m:T.MeshStandardMaterial)=>{
   if(special[m.name])return special[m.name];let made=plain.get(m.name);if(made)return made;
   const s=new T.MeshStandardMaterial({color:m.color,roughness:m.roughness,metalness:m.metalness,side:T.DoubleSide,envMapIntensity:1.1});
   if(m.name==='M_DashAccent'){s.emissive.copy(m.color);this.glow.push(s);}
   if(m.name==='M_DashHood'){s.color.set('#33617a').multiplyScalar(.5);s.envMapIntensity=1;}
   // Fine leather grain, fading before it can shimmer.
   if(m.name==='M_DashLeather')s.onBeforeCompile=p=>{p.vertexShader='varying vec3 vHide;\n'+p.vertexShader.replace('#include <begin_vertex>','#include <begin_vertex>\n vHide=position;');
    p.fragmentShader='varying vec3 vHide;\n'+p.fragmentShader.replace('#include <color_fragment>',`#include <color_fragment>
     vec3 hide=vHide*HIDE;vec3 hf=fract(floor(hide)*.1031);hf+=dot(hf,hf.yzx+33.33);diffuseColor.rgb*=1.+(fract((hf.x+hf.y)*hf.z)-.5)*.34*clamp(2.-length(fwidth(hide)),0.,1.);`.replace('HIDE','420.'));};
   plain.set(m.name,s);return s;};
  const part=(name:string)=>{const g=new T.Group();gltf.scene.traverse(o=>{if(!(o instanceof T.Mesh))return;let n:T.Object3D|null=o;while(n&&n.name.replace(/_\d+$/,'')!==name)n=n.parent;if(!n)return;
    const mesh=new T.Mesh(o.geometry,material(o.material as T.MeshStandardMaterial));mesh.matrixAutoUpdate=false;mesh.matrix.multiplyMatrices(FACE,o.matrixWorld);mesh.layers.set(SEAT_LAYER);mesh.frustumCulled=false;
    const see=mesh.material as T.Material;mesh.receiveShadow=!see.transparent;mesh.castShadow=see instanceof T.MeshStandardMaterial;if(see.transparent)mesh.renderOrder=20;g.add(mesh);});return g;};
  this.wheel.add(part('CarSteering'));this.wheel.position.set(0,-.331,-.47);this.wheel.rotation.order='XYZ';
  const bonnet=part('CarBonnet');bonnet.scale.set(.988,1,1);
  this.object.add(part('Cockpit'),this.wheel,bonnet);
  for(let i=0;i<2;i++){const arm=part('WindscreenArm');arm.position.set(.224+.715*i,-.194,-.965);this.arms.push(arm);this.object.add(arm);}
  this.ready=true;
 })();}
 /** Turn the head while the pointer is held; it returns to the road afterwards. */
 turnHead(dx:number,dy:number){this.look.held=true;this.look.yaw=Math.max(-1.38,Math.min(1.38,this.look.yaw-dx*.004));this.look.pitch=Math.max(-.38,Math.min(.31,this.look.pitch-dy*.003));}
 releaseHead(){this.look.held=false;}
 hide(){this.object.visible=false;}
 /** Places the seat in the car and the camera at the driver's eye. */
 place(car:T.Object3D,chassis:T.Object3D,camera:T.PerspectiveCamera,s:SeatState,now:number){
  const h=this.head;h.update(s.dt,s.speed,s.steering,s.rain,s.pedal);this.clock+=s.dt;
  if(!this.look.held){const back=Math.exp(-s.dt*5);this.look.yaw*=back;this.look.pitch*=back;}
  car.updateMatrixWorld(true);chassis.getWorldQuaternion(this.object.quaternion);this.object.position.copy(EYE).applyMatrix4(chassis.matrixWorld);this.object.visible=true;
  this.wheel.rotation.set(-20*rad,0,-s.steering*240*rad);
  this.arms.forEach(arm=>arm.quaternion.setFromAxisAngle(this.spot.set(1,0,0),48*rad).multiply(this.quat.setFromAxisAngle(this.spot.set(0,0,1),-h.blade*rad)));
  const u=this.glass!.uniforms;u.seconds.value=this.clock;u.storm.value=s.rain;u.stroke.value=h.phase;u.rest.value=h.rest;u.day.value=s.day;
  const dim=1-s.day;for(const g of this.glow)g.emissiveIntensity=.45-.2*dim;
  this.feeds.forEach((m,i)=>m.color.setScalar((i<2?1.05:.85)*(1-(i<2?.62:.1)*dim)));
  this.object.updateMatrixWorld(true);
  camera.position.set(h.side,h.bounce,0).applyMatrix4(this.object.matrixWorld);
  camera.quaternion.copy(this.object.quaternion).multiply(this.quat.setFromEuler(new T.Euler((-7.8+h.pitch)*rad+this.look.pitch,-2*rad+this.look.yaw,-h.side*37*rad,'YXZ')));
  this.drawDials(s);if(now-this.mapAt>110){this.mapAt=now;if(now-this.limitAtTime>500){this.limitAtTime=now;this.limit=limitAt(s.roads,s.x,s.z);}this.drawMap(s);}
 }
 /** The scene behind the car, refreshed a few times a second. */
 reflect(renderer:T.WebGLRenderer,now:number,every:number){
  if(!this.object.visible||now-this.rearAt<every)return;this.rearAt=now;
  const c=this.rearView;c.quaternion.copy(this.object.quaternion).multiply(this.quat.setFromEuler(new T.Euler(-4*rad,Math.PI,0,'YXZ')));c.position.set(.36,.02,2.5).applyMatrix4(this.object.matrixWorld);c.updateMatrixWorld();
  const target=renderer.getRenderTarget(),auto=renderer.shadowMap.autoUpdate;renderer.shadowMap.autoUpdate=false;
  try{renderer.setRenderTarget(this.rear);renderer.clear();renderer.render(this.scene,c);}finally{renderer.setRenderTarget(target);renderer.shadowMap.autoUpdate=auto;}
 }
 private drawDials(s:SeatState){
  const c=this.dials!,ink='#3fefdc',ice='#edf8ff',word=(t:string,x:number,y:number,px:number,colour:string)=>{c.font=`600 ${px}px "DM Sans",sans-serif`;c.fillStyle=colour;c.fillText(t,x,y);};
  c.fillStyle='#02050a';c.fillRect(0,0,640,260);c.textAlign='center';c.textBaseline='middle';
  for(let j=0;j<44;j++){const u=j/43,x=180+u*280,y=47+22*(1-u)**5;c.strokeStyle=j>38?'#ff6a4a':j<this.head.rpm*.0094?ink:'#2c4050';c.lineWidth=4;c.beginPath();c.moveTo(x,y);c.lineTo(x+2,y+11);c.stroke();}
  word(String(Math.round(Math.abs(s.speed)*3.6)),320,122,84,this.limit&&Math.abs(s.speed)*3.6>this.limit+1?'#ff6a4a':ice);word('km/h',320,184,22,ink);word(gear(s.speed),208,131,34,ink);
  c.strokeStyle='#ff6a4a';c.lineWidth=6;c.beginPath();c.arc(432,128,32,0,7);c.stroke();word(this.limit?String(this.limit):'--',432,130,28,ice);
  c.strokeStyle=ink;c.lineWidth=2.6;for(const x of [136,409]){c.beginPath();c.moveTo(x,188);c.lineTo(x+95,188);c.stroke();}
  this.screens[0].needsUpdate=true;
 }
 private drawMap(s:SeatState){
  const c=this.map!,k=2.6,ink='#3fefdc';c.fillStyle='#2c4050';c.fillRect(0,0,640,360);c.save();c.translate(320,202);c.rotate(-s.yaw);c.scale(k,k);c.translate(-s.x,-s.z);c.lineCap=c.lineJoin='round';
  const line=(p:number[][],from=0,to=p.length)=>{c.beginPath();for(let i=from;i<to;i++)c.lineTo(p[i][0],p[i][1]);c.stroke();};
  for(const r of s.roads){if(/foot|path|steps|cycle|pedestrian/.test(r.kind))continue;c.strokeStyle=r.width<4.5?'#557080':'#8aa2b0';c.lineWidth=Math.max(1.2,Math.min(8.5,r.width));line(r.points);}
  if(s.route){c.strokeStyle=ink;c.lineWidth=5;line(s.route);}
  c.restore();
  for(const [w,colour] of [[27,'#02050a'],[14,ink]] as const){c.strokeStyle=colour;c.lineWidth=w*.6;c.lineJoin='round';c.beginPath();c.moveTo(298,217);c.lineTo(320,173);c.lineTo(342,217);c.stroke();}
  c.fillStyle='#02050a';c.fillRect(0,0,640,64);c.textBaseline='middle';c.textAlign='left';c.font='600 32px "DM Sans","Apple SD Gothic Neo",sans-serif';c.fillStyle='#edf8ff';c.fillText(s.place,24,34);
  c.textAlign='right';c.fillStyle=ink;c.fillText(new Date().toLocaleTimeString('en-GB',{timeZone:'Asia/Seoul',hour:'2-digit',minute:'2-digit'}),616,34);c.fillRect(0,350,640,4);
  this.screens[1].needsUpdate=true;
 }
}
