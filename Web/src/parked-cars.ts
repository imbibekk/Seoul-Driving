import * as T from 'three';
import {mergeGeometries} from 'three/addons/utils/BufferGeometryUtils.js';
import {makeCar,type Road} from './city';

/** Lanes where residents park along the kerb: Seoul's villa alleys and minor streets (photographed in Mangwon-dong and Yeonnam-dong). */
const PARKING=new Set(['residential','living_street','unclassified','tertiary']);
/** Car-free or bus-only streets: Yonsei-ro in Sinchon is a transit mall (대중교통전용지구). */
const NO_PARKING=new Set(['연세로']);
/** Common Seoul car colours: white, silver, grey and black dominate, with the odd dark blue or red. */
const COLOURS=['#f2f2ef','#f2f2ef','#f2f2ef','#c4c7c9','#c4c7c9','#7a7e82','#1d1f22','#1d1f22','#2b3a55','#8a2a2a'];
type Spot={x:number;z:number;yaw:number;colour:string};

/** Deterministic spots on one side of narrow lanes, every ~6.5 m with gaps, away from the ends of each way (junctions). */
export function parkingSpots(roads:Road[],x:number,z:number,radius=180,max=240):Spot[]{
 const spots:Spot[]=[];
 for(const road of roads){if(!PARKING.has(road.kind)||NO_PARKING.has(road.name)||road.width<5.5||road.width>9||road.points.length<2)continue;
  if(!road.points.some(p=>Math.abs(p[0]-x)<radius&&Math.abs(p[1]-z)<radius))continue;
  // Utility poles stand on side road.id%2?1:-1; cars park on the other kerb.
  const side=road.id%2?-1:1;let total=0;const lengths=road.points.slice(1).map((p,i)=>Math.hypot(p[0]-road.points[i][0],p[1]-road.points[i][1]));total=lengths.reduce((a,b)=>a+b,0);
  let walked=0;
  for(let i=1;i<road.points.length;i++){const a=road.points[i-1],b=road.points[i],len=lengths[i-1];if(len<.05){continue;}const ux=(b[0]-a[0])/len,uz=(b[1]-a[1])/len,nx=uz*side,nz=-ux*side;
   for(let d=(6.5-walked%6.5)%6.5;d<len;d+=6.5){const along=walked+d;if(along<12||along>total-12)continue;
    const k=Math.round(along/6.5),h=Math.abs(Math.sin(road.id*12.9898+k*78.233)*43758.5453)%1;if(h>.42)continue;
    const off=road.width/2-1.05,px=a[0]+ux*d+nx*off,pz=a[1]+uz*d+nz*off;if(Math.hypot(px-x,pz-z)>radius)continue;
    spots.push({x:px,z:pz,yaw:Math.atan2(ux,-uz)+(h<.2?Math.PI:0),colour:COLOURS[Math.floor(h*1000)%COLOURS.length]});if(spots.length>=max)return spots;}
   walked+=len;}
 }
 return spots;
}

/** Parked cars around the player, drawn as instanced copies of the game's car model and solid to the player's car. */
export class ParkedCars{
 private parts:{mesh:T.InstancedMesh;tinted:boolean}[]=[];private spots:Spot[]=[];private fx=Infinity;private fz=Infinity;private revision=-1;
 constructor(private scene:T.Scene,private height:(x:number,z:number)=>number,private capacity=240){
  const car=makeCar('#ffffff');car.updateMatrixWorld(true);const byMat=new Map<T.Material,T.BufferGeometry[]>();
  car.traverse(o=>{if(!(o instanceof T.Mesh)||Array.isArray(o.material))return;let g=(o.geometry as T.BufferGeometry).clone().applyMatrix4(o.matrixWorld);if(g.index)g=g.toNonIndexed();for(const k of Object.keys(g.attributes))if(k!=='position'&&k!=='normal'&&k!=='uv')g.deleteAttribute(k);if(!g.getAttribute('normal'))g.computeVertexNormals();const list=byMat.get(o.material)||[];list.push(g);byMat.set(o.material,list);});
  for(const [mat,list] of byMat){const geometry=mergeGeometries(list);if(!geometry)continue;const m=(mat as T.MeshStandardMaterial).clone();const tinted=!!m.color&&!m.map&&m.color.getHex()===0xffffff;const mesh=new T.InstancedMesh(geometry,m,capacity);mesh.count=0;mesh.castShadow=false;mesh.receiveShadow=true;mesh.name='parked-cars';mesh.frustumCulled=false;scene.add(mesh);this.parts.push({mesh,tinted});}
 }
 needsUpdate(x:number,z:number,revision:number){return revision!==this.revision||Math.hypot(x-this.fx,z-this.fz)>60;}
 update(x:number,z:number,roads:Road[],revision:number){this.fx=x;this.fz=z;this.revision=revision;this.spots=parkingSpots(roads,x,z,180,this.capacity);
  const m=new T.Matrix4(),q=new T.Quaternion(),p=new T.Vector3(),s=new T.Vector3(1,1,1),c=new T.Color(),up=new T.Vector3(0,1,0);
  for(const {mesh,tinted} of this.parts){this.spots.forEach((spot,i)=>{q.setFromAxisAngle(up,-spot.yaw);p.set(spot.x,this.height(spot.x,spot.z),spot.z);mesh.setMatrixAt(i,m.compose(p,q,s));if(tinted)mesh.setColorAt(i,c.set(spot.colour));});
   mesh.count=this.spots.length;mesh.instanceMatrix.needsUpdate=true;if(mesh.instanceColor)mesh.instanceColor.needsUpdate=true;}}
 /** Collision circles near a point (the player's car), so parked cars are solid. */
 circles(near?:{x:number;z:number},range=40){return this.spots.filter(s=>!near||Math.hypot(s.x-near.x,s.z-near.z)<range).flatMap(s=>[-1.5,0,1.5].map(d=>({x:s.x+Math.sin(s.yaw)*d,z:s.z-Math.cos(s.yaw)*d,radius:.9})));}
}
