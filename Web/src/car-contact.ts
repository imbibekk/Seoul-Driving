import {roadSurfaceLift} from './jongno-junction';
import {busAxles,sedanAxles,type Axles} from './vehicle-wheels';
import * as T from 'three';

// The underbody casts a broad, soft contact shadow. Each tire has a smaller,
// denser patch at the axle position, including on pale crossing paint.
function contactMaterial(width:number,length:number,axles:Axles){
 const n=128,rgba=new Uint8Array(n*n*4);
 for(let j=0;j<n;j++)for(let i=0;i<n;i++){
  const x=((i+.5)/n-.5)*width,z=(.5-(j+.5)/n)*length;
  const body=.59*Math.exp(-2.0*((2.35*x/width)**4+(2.32*z/length)**4));
  const dx=(Math.abs(x)-axles.halfTrack)/(.49*axles.radius),dz=Math.min(Math.abs(z-axles.front),Math.abs(z-axles.rear))/(.86*axles.radius);
  const tire=.9*Math.exp(-(dx*dx+dz*dz)*1.9);
  rgba[(i+j*n)*4+3]=Math.round(255*(1-(1-body)*(1-tire)));
 }
 const map=new T.DataTexture(rgba,n,n);map.minFilter=map.magFilter=T.LinearFilter;map.needsUpdate=true;
 return new T.MeshBasicMaterial({map,transparent:true,depthWrite:false,polygonOffset:true,polygonOffsetFactor:-3,polygonOffsetUnits:-3});
}
const decalLift=.030;
export function makeCarContact(width=2.5,length=5.3,axles=sedanAxles){
 const mesh=new T.Mesh(new T.PlaneGeometry(width,length,4,8).rotateX(-Math.PI/2),contactMaterial(width,length,axles));
 mesh.name='Car underbody contact';mesh.userData.omitWetReflection=true;return mesh;
}
export function makeBusContact(){return makeCarContact(3.2,11.1,busAxles);}
export function trafficContact(capacity:number,bus=false){
 const base=bus?makeBusContact():makeCarContact();
 const m=new T.InstancedMesh(base.geometry.translate(0,decalLift,0),base.material,capacity);
 m.count=0;m.frustumCulled=false;m.name=bus?'Bus tire contact':'Sedan tire contact';m.userData.omitWetReflection=true;return m;
}
export function updateCarContact(mesh:T.Mesh,x:number,z:number,yaw:number,height:(x:number,z:number)=>number){
 const base=height(x,z),c=Math.cos(yaw),s=Math.sin(yaw),p=mesh.geometry.getAttribute('position');
 mesh.position.set(x,base,z);mesh.rotation.set(0,-yaw,0);
 for(let i=0;i<p.count;i++){const xx=p.getX(i),zz=p.getZ(i),wx=x+c*xx-s*zz,wz=z+s*xx+c*zz;p.setY(i,height(wx,wz)-base+roadSurfaceLift(wx,wz)+decalLift);}
 p.needsUpdate=true;mesh.geometry.computeBoundingSphere();
}
