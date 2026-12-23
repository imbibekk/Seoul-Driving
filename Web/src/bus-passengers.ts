import * as T from 'three';

import {busHead,busFaceMaterial,busPassenger,busRiderMaterial} from './bus-heads';

type Add=(g:T.BufferGeometry,color:string,mat?:T.Material)=>void;
const up=new T.Vector3(0,1,0);

// Seat-local metres. Riders face the nose (-Z), with both feet on the deck.
// Head height, posture, clothing and occupancy are illustrative.
export function seatedRider(add:Add,x:number,deck:number,z:number,seed:number){
 const coats=['#5a6978','#726153','#68685a','#455256','#8a7978','#465d78','#787373'];
 const shirts=['#b9b9ae','#879299','#aaa09a','#809093'];
 const skins=['#c19981','#ae8976','#c6a58b','#b89581'];
 const variation=Math.imul(seed+103,0x7feb352d)>>>0;
 const coat=coats[seed%coats.length],skin=skins[(variation>>>11)%skins.length],pants=seed%2?'#39404a':'#494744';
 const scale=.95+(seed%9)*.012,lean=(seed%3)*.035,turn=((seed%5)-2)*.13;
 const facing=new T.Matrix4().makeRotationY(turn).scale(new T.Vector3(scale,scale,scale));
 facing.setPosition(x,deck+.45,z);
 const append=(g:T.BufferGeometry,c:string)=>add(g.applyMatrix4(facing),c);
 function oval(cx:number,cy:number,cz:number,w:number,h:number,d:number,c:string){
  append(new T.SphereGeometry(1,12,9).scale(w,h,d).translate(cx,cy,cz),c);
 }
 function limb(a:number[],b:number[],r1:number,r2:number,c:string){
  const start=new T.Vector3(...a),end=new T.Vector3(...b),dir=end.clone().sub(start);
  const g=new T.CylinderGeometry(r2,r1,dir.length(),9).applyQuaternion(new T.Quaternion().setFromUnitVectors(up,dir.normalize()));
  append(g.translate(...start.lerp(end,.5).toArray()),c);
 }
 const native=busPassenger(variation>>>9);
 // Fitted jacket with a narrow neck and sloping shoulders.
 const profile=[[.01,.15],[.08,.18],[.29,.185],[.42,.211],[.47,.185],[.51,.077]];
 const jacket=new T.LatheGeometry(profile.map(([y,r])=>new T.Vector2(r,y)),14).scale(1,1,.70).rotateX(-lean*.9);
 if(!native)append(jacket,coat);else jacket.dispose();oval(0,.019,-.019,.177,.10,.16,pants);
 for(const side of [-1,1]){
  const hip=[side*.095,.015,-.04],knee=[side*.105,-.025,-.345],ankle=[side*.108,-.36/scale,-.36];
  limb(hip,knee,.090,.073,pants);limb(knee,ankle,.071,.047,pants);
  oval(ankle[0],-.398/scale,-.410,.057,.046,.114,'#353639');
  if(native)continue;
  const shoulder=[side*.171,.418,-lean*.29],elbow=[side*.197,.174,-.075-lean],wrist=[side*.095,.100,-.248-lean];
  limb(shoulder,elbow,.069,.052,coat);limb(elbow,wrist,.049,.034,coat);
  oval(wrist[0],wrist[1],wrist[2]-.019,.041,.031,.049,skin);
 }
 if(native){add(native.scale(.94,.94,.94).translate(0,-.015,-.035).applyMatrix4(facing),'#ffffff',busRiderMaterial);return;}
 if(seed%3===1)append(new T.BoxGeometry(.079,.012,.147).rotateX(-.35).translate(.036,.126,-.263-lean),'#30363a');
 oval(0,.466,-.07-lean,.073,.046,.062,shirts[(variation>>>15)%4]);
 oval(0,.534,-lean,.063,.086,.063,skin);
 const detailed=busHead(variation>>>7);
 if(detailed){
  const base=new T.Vector3(0,.495,-lean);
  detailed.rotateY(turn*.8).translate(...base.toArray()).applyMatrix4(facing);
  add(detailed,'#ffffff',busFaceMaterial);
  return;
 }
 const headY=.681,headZ=-.025-lean;
 oval(0,headY,headZ,.103,.145,.110,skin);
 oval(0,headY-.012,headZ-.098,.023,.035,.033,skin);
 const hair=seed%4===0?'#50463f':'#322f2e';
 append(new T.SphereGeometry(1,14,9,0,Math.PI*2,0,Math.PI*.54).scale(.108,.134,.117).rotateX(.16).translate(0,headY+.024,headZ+.002),hair);
 if(seed%3===0)oval(0,headY-.042,headZ+.062,.108,.13,.072,hair);
}
