import * as T from 'three';
import {RoundedBoxGeometry} from 'three/addons/geometries/RoundedBoxGeometry.js';

type Add=(geometry:T.BufferGeometry,color:string,material?:T.Material)=>void;
type Point=(u:number,v:number)=>T.Vector3;

/** A gridded skin, wound toward the viewer standing in front of the bus. */
function skin(point:Point,cols=12,rows=3){
 const vertices:number[]=[],uv:number[]=[],indices:number[]=[];
 for(let j=0;j<=rows;j++)for(let i=0;i<=cols;i++){
  const u=i/cols,v=j/rows;vertices.push(...point(u,v).toArray());uv.push(1-u,v);
  if(i<cols&&j<rows){const a=j*(cols+1)+i,b=a+cols+1;indices.push(a,b,a+1,a+1,b,b+1);}
 }
 const g=new T.BufferGeometry();g.setAttribute('position',new T.Float32BufferAttribute(vertices,3));g.setAttribute('uv',new T.Float32BufferAttribute(uv,2));g.setIndex(indices);g.computeVertexNormals();return g;
}
const rubber='#23292d';
function front(u:number,v:number){
 // Wide through the middle, drawn inward at the sill. Corners return toward the door pillars.
 const half=1.065+.125*v+.085*Math.sin(Math.PI*v);
 return new T.Vector3(u*half,1.19+1.42*v+.105*Math.pow(u,6)*(1-v),
  -5.085+.077*v+.253*Math.pow(u,4));
}
function fascia(x:number,y:number){
 const z=-5.10+.22*Math.pow(x/1.225,4)+.025*Math.pow((y-.84)/.42,2);
 return new T.Vector3(x,y,z);
}
function between(lower:(u:number)=>T.Vector3,upper:(u:number)=>T.Vector3){
 return skin((s,t)=>lower(s*2-1).lerp(upper(s*2-1),t));
}
export function busHeaderSurface(){
 return skin((s,t)=>front((s*2-1)*.89,1).add(new T.Vector3(0,.035+t*.24,-.014+.022*t)),16,1);
}
export function buildBusCab(add:Add,color:string,glass:T.Material,lamps:T.Material,headPart:Add|null=add,figure=true){
 function box(x:number,y:number,z:number,w:number,h:number,d:number,c:string,r=0){
  const geometry=r?new RoundedBoxGeometry(w,h,d,1,r):new T.BoxGeometry(w,h,d);
  add(geometry.translate(x,y,z),c);
 }
 function rod(start:T.Vector3,end:T.Vector3,radius:number,c:string){
  const axis=end.clone().sub(start),g=new T.CylinderGeometry(radius,radius,axis.length(),6);
  g.applyQuaternion(new T.Quaternion().setFromUnitVectors(new T.Vector3(0,1,0),axis.normalize()));
  add(g.translate(...start.clone().lerp(end,.5).toArray()),c);
 }
 const sill=(u:number)=>front(u,0);
 add(between(u=>fascia(u*1.205,.47),sill),color);
 add(between(u=>fascia(u*1.205,.44),u=>fascia(u*1.205,.56)),'#363c42');
 add(between(u=>fascia(u*.67,.865),u=>fascia(u*.67,.905+.034*Math.abs(u))),'#c6c9c8');
 add(between(u=>front(u,1),u=>front(u,1).add(new T.Vector3(0,.33,.035))),rubber);
 add(between(u=>front(u,1).add(new T.Vector3(0,.33,.035)),u=>new T.Vector3(u*1.18,3.045,-4.70)),color);
 for(const side of [-1,1]){
  // Sweep the painted shoulders around the windscreen into each cab side.
  const edge=(v:number)=>front(side,v);
  const wrap=(a:T.Vector3,b:T.Vector3,c:T.Vector3,d:T.Vector3,tint:string)=>{
   add(skin((s,t)=>{const u=side>0?s:1-s;return a.clone().lerp(b,u).lerp(c.clone().lerp(d,u),t);},2,3),tint);
  };
  wrap(fascia(side*1.205,.47),new T.Vector3(side*1.22,.47,-4.69),sill(side),new T.Vector3(side*1.22,1.31,-4.69),color);
  add(skin((s,t)=>edge(t).lerp(new T.Vector3(side*1.22,edge(t).y,-4.69),side>0?s:1-s),3,6),color);
  wrap(edge(1),new T.Vector3(side*1.22,2.61,-4.69),edge(1).add(new T.Vector3(0,.33,.035)),new T.Vector3(side*1.2,2.95,-4.69),color);
 }
 // Perimeter frit around a single laminated pane. Leave the centre open to the cab.
 const inset=.964,lower=.045,upper=.975;
 const pane=(a:number,b:number,lo:number,hi:number,c:string,m?:T.Material)=>add(skin((s,t)=>front(T.MathUtils.lerp(a,b,s),T.MathUtils.lerp(lo,hi,t))),c,m);
 pane(-1,1,0,lower,rubber);pane(-1,1,upper,1,rubber);pane(-1,-inset,lower,upper,rubber);pane(inset,1,lower,upper,rubber);
 pane(-inset,inset,lower,upper,'#ffffff',glass);
 for(const x of [-.51,.51]){
  const w=(u:number,v:number)=>front(u,v).add(new T.Vector3(0,0,-.022));
  rod(w(x-.08,.037),w(x+.14,.38),.012,rubber);
  rod(w(x-.13,.03),w(x+.09,.36),.009,rubber);
  rod(w(x+.14,.16),w(x+.14,.60),.016,'#20262b');
 }
 for(const side of [-1,1]){
  // Triangular lenses wrap around each lower corner, with two reflectors inside.
  const lens=(s:number,t:number,shrink:number,offset:number)=>{
   const v=T.MathUtils.lerp(shrink,1-shrink,t),u=T.MathUtils.lerp(shrink,1-shrink,side>0?s:1-s);
   const x=side*T.MathUtils.lerp(.84+.20*v,1.174,u),p=fascia(x,.59+.48*v);
   p.z-=offset;return p;
  };
  add(skin((u,v)=>lens(u,v,0,.012),4,3),'#394048');
  add(skin((u,v)=>lens(u,v,.065,.019),4,3),'#909a9f');
  for(const [u,v,r] of [[.57,.27,.074],[.61,.64,.052]]){
   const p=lens(u,v,.065,.03);
   add(new T.SphereGeometry(1,12,8).scale(r,r*.69,.029).translate(p.x,p.y,p.z),'#fff3cf',lamps);
  }
  const p=front(side*.94,1);
  add(new T.SphereGeometry(1,10,6).scale(.051,.033,.033).translate(p.x,p.y+.31,p.z+.009),'#ffb24b',lamps);
 }
 box(0,.68,-5.106,.47,.20,.029,'#e0ad42',.009);
 // Driver and dash sit on the vehicle's left, behind the actual pane.
 box(0,1.26,-4.60,2.06,.19,.47,'#3c4549',.065);
 box(-.57,1.51,-3.84,.52,.68,.15,'#384953',.065);
 box(-.57,1.10,-3.99,.52,.13,.48,'#354f63',.055);
 box(-.57,.83,-3.97,.19,.48,.21,'#404a4b');
 box(-.57,.616,-4.36,.63,.255,.58,'#444b50',.025);
 box(-.57,1.21,-4.06,.40,.18,.37,'#293944',.07);
 for(const side of [-1,1]){
  const hip=new T.Vector3(-.57+side*.11,1.24,-4.04),knee=new T.Vector3(hip.x,1.17,-4.34),ankle=new T.Vector3(hip.x,.82,-4.39);
  rod(hip,knee,.098,'#303a46');rod(knee,ankle,.072,'#29353e');
  box(ankle.x,.795,ankle.z-.05,.14,.095,.22,'#2a2f34',.035);
 }
 if(figure){
 const shirt=[[1.27,.15],[1.33,.184],[1.53,.205],[1.68,.229],[1.71,.204],[1.763,.086]];
 add(new T.LatheGeometry(shirt.map(([y,r])=>new T.Vector2(r,y)),16).scale(1,1,.72).translate(-.57,0,-4.02),'#495f73');
 box(-.57,1.566,-4.163,.019,.19,.014,'#344657',.006);
 for(const side of [-1,1]){
  const collar=new T.BoxGeometry(.084,.072,.019).rotateZ(side*.40);
  add(collar.translate(-.57+side*.051,1.718,-4.108),'#536b7b');
 }
 box(-.67,1.635,-4.148,.077,.032,.012,'#909b9c',.005);
 box(-.57,1.775,-4.042,.115,.11,.11,'#a67f6b',.028);
 if(headPart){
  const head=new T.Vector3(-.57,1.988,-4.055);
  headPart(new T.SphereGeometry(1,14,10).scale(.117,.155,.122).translate(...head.toArray()),'#bd9479');
  headPart(new T.SphereGeometry(1,14,8,0,Math.PI*2,0,Math.PI*.52).scale(.122,.139,.125).translate(head.x,head.y+.026,head.z),'#332e2b');
  headPart(new T.SphereGeometry(1,8,6).scale(.029,.037,.035).translate(head.x,head.y-.006,head.z-.111),'#ae8974');
  for(const side of [-1,1])headPart(new T.BoxGeometry(.032,.009,.009).translate(head.x+side*.044,head.y+.026,head.z-.116),'#51453f');
 }
 for(const side of [-1,1]){
  const shoulder=new T.Vector3(-.57+side*.175,1.73,-4.055),elbow=new T.Vector3(-.57+side*.21,1.55,-4.18),hand=new T.Vector3(-.57+side*.19,1.62,-4.43);
  rod(shoulder,elbow,.061,'#526e82');rod(elbow,hand,.043,'#b79077');
  add(new T.SphereGeometry(.045,8,6).translate(...hand.toArray()),'#b79077');
 }
 }
 add(new T.TorusGeometry(.196,.018,8,24).rotateX(.75).translate(-.57,1.62,-4.43),'#30373b');
 box(-.57,1.44,-4.49,.10,.30,.10,'#3c4245');
}
