import * as T from 'three';
import {mergeGeometries} from 'three/addons/utils/BufferGeometryUtils.js';

const palette=['#232936','#39485b','#524654','#3d5050','#b5b1a8','#72574f'];
const vertical=new T.Vector3(0,1,0);
function canopy(){
 const cloth:number[]=[],ribs:T.BufferGeometry[]=[];
 function point(panel:number,t:number,r:number){
  const a=2*Math.PI*panel/8,b=a+Math.PI/4;
  const x=T.MathUtils.lerp(Math.cos(a),Math.cos(b),t)*r,z=T.MathUtils.lerp(Math.sin(a),Math.sin(b),t)*r;
  const belly=Math.sin(Math.PI*t)*r*.042;
  return new T.Vector3(x,-.24*r-.76*r*r+belly,z);
 }
 for(let p=0;p<8;p++){
  for(let row=0;row<4;row++)for(let i=0;i<4;i++){
   const a=point(p,i/4,row/4),b=point(p,(i+1)/4,row/4),c=point(p,(i+1)/4,(row+1)/4),d=point(p,i/4,(row+1)/4);
   if(row)cloth.push(...a.toArray(),...b.toArray(),...c.toArray());
   cloth.push(...a.toArray(),...c.toArray(),...d.toArray());
  }
  for(let r=0;r<4;r++){
   const a=point(p,0,r/4),b=point(p,0,(r+1)/4),dir=b.clone().sub(a);
   const rib=new T.CylinderGeometry(.007,.005,dir.length(),5);
   rib.applyQuaternion(new T.Quaternion().setFromUnitVectors(vertical,dir.normalize()));
   ribs.push(rib.translate(...a.lerp(b,.5).toArray()));
  }
 }
 const panels=new T.BufferGeometry();panels.setAttribute('position',new T.Float32BufferAttribute(cloth,3));panels.computeVertexNormals();
 const frame=mergeGeometries(ribs);ribs.forEach(g=>g.dispose());return {panels,frame};
}

export class RainUmbrellas {
 readonly group=new T.Group();
 private solid:T.InstancedMesh;private clear:T.InstancedMesh;private ribs:T.InstancedMesh;private shaft:T.InstancedMesh;
 private axis=new T.Object3D();private tip=new T.Vector3();private matrix=new T.Matrix4();
 private color=new T.Color();private scale=new T.Vector3();
 constructor(capacity:number){
  const {panels,frame}=canopy();
  const metal=new T.MeshStandardMaterial({color:'#656c71',roughness:.37,metalness:.48});
  const nylon=new T.MeshStandardMaterial({roughness:.46,side:T.DoubleSide});
  const pvc=new T.MeshPhysicalMaterial({color:'#dce6e7',roughness:.23,clearcoat:.7,transparent:true,opacity:.31,depthWrite:false,side:T.DoubleSide,forceSinglePass:true});
  this.solid=new T.InstancedMesh(panels,nylon,capacity);this.solid.castShadow=true;
  this.clear=new T.InstancedMesh(panels,pvc,capacity);this.ribs=new T.InstancedMesh(frame,metal,capacity);
  const tube=new T.CylinderGeometry(.008,.008,1,8).translate(0,.5,0);
  const grip=new T.CylinderGeometry(.018,.019,.16,8).translate(0,.018,0);
  const handle=mergeGeometries([tube,grip]);tube.dispose();grip.dispose();
  this.shaft=new T.InstancedMesh(handle,metal,capacity);
  this.solid.name='Fabric umbrellas';this.clear.name='Clear umbrellas';this.group.name='Rain umbrellas';
  this.group.add(this.solid,this.clear,this.ribs,this.shaft);
  for(const m of [this.solid,this.clear,this.ribs,this.shaft]){m.frustumCulled=false;m.receiveShadow=true;m.count=0;}
 }
 reset(raining:boolean){
  this.group.visible=raining;this.solid.count=this.clear.count=this.ribs.count=this.shaft.count=0;
 }
 add(hand:T.Vector3,yaw:number,size:number,seed:number,open:number){
  const axis=this.axis,span=.48+(seed%7)*.008,length=(.60+.20*open)*size;
  axis.position.copy(hand);
  // First close the fabric above the hand, then lower it away from the face.
  const spread=T.MathUtils.smoothstep(open,.38,1),tilt=1-T.MathUtils.smoothstep(open,0,.55);
  axis.rotation.set(-.06-tilt*2.98,yaw,-.17*open,'YXZ');
  this.matrix.compose(hand,axis.quaternion,this.scale.set(size,length,size));
  this.shaft.setMatrixAt(this.shaft.count++,this.matrix);
  this.tip.set(0,length,0).applyQuaternion(axis.quaternion).add(hand);
  const radius=T.MathUtils.lerp(.042,span,spread)*size;
  this.matrix.compose(this.tip,axis.quaternion,this.scale.set(radius,(.40-.16*spread)*size,radius));
  const transparent=seed%4===0&&open>.02;
  const cover=transparent?this.clear:this.solid;
  cover.setMatrixAt(cover.count,this.matrix);
  if(!transparent)cover.setColorAt(cover.count,this.color.set(seed%4===0?'#a6b3b5':palette[seed%palette.length]));
  cover.count++;
  this.ribs.setMatrixAt(this.ribs.count++,this.matrix);
 }
 finish(){
  for(const m of [this.solid,this.clear,this.ribs,this.shaft])if(m.count)m.instanceMatrix.needsUpdate=true;
  if(this.solid.count&&this.solid.instanceColor)this.solid.instanceColor.needsUpdate=true;
 }
}
