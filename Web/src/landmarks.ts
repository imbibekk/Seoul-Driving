import * as T from 'three';
import {mapFile} from './startup';
import {mergeGeometries} from 'three/addons/utils/BufferGeometryUtils.js';
import type {Terrain} from './terrain';
import type {Ring} from './city';
export const replacementHeights:Record<string,number>={'w914963586-0':555,'w64989671-0':252};
const activeReplacements=new Set<string>();
export function replacementHeight(id:string){return activeReplacements.has(id)?replacementHeights[id]:undefined;}
export const landmarkDestinations=[{name:'Lotte World Tower · 롯데월드타워',center:[11086.765,6841.645]},{name:'N Seoul Tower · 남산서울타워',center:[992.27,2525.45]},{name:'63 Building · 63빌딩',center:[-3242.255,6028.14]},{name:'Mapo market & stadium · 마포농수산물시장',center:[-6874,1180]}];
export async function makeLandmarks(terrain:Terrain,source?:{id:string;ring:Ring;height:number}[]){
 let records=source;if(!records){const response=await mapFile('./data/landmarks.json');if(!response.ok)throw Error('Landmark geometry unavailable');records=await response.json() as {id:string;ring:Ring;height:number}[];}const group=new T.Group();
 const silver=new T.MeshStandardMaterial({color:'#c1c9cb',metalness:.7,roughness:.35}),glass=new T.MeshPhysicalMaterial({color:'#6c98a7',metalness:.55,roughness:.18,clearcoat:1}),white=new T.MeshStandardMaterial({color:'#dddcd4',roughness:.65}),dark=new T.MeshStandardMaterial({color:'#293f48',metalness:.45,roughness:.2}),gold=new T.MeshPhysicalMaterial({color:'#b9a16d',metalness:.75,roughness:.22,clearcoat:1});
 const buckets=new Map<T.Material,T.BufferGeometry[]>();const add=(g:T.BufferGeometry,m:T.Material)=>{const items=buckets.get(m)||[];items.push(g);buckets.set(m,items);};
 const lotte=landmarkDestinations[0].center,base=terrain.height(lotte[0],lotte[1]);const vertices:number[]=[],ribs:T.BufferGeometry[]=[];
 const p=(a:number,t:number)=>{const c=Math.cos(a),s=Math.sin(a),scale=1-.83*Math.pow(t,1.35);return new T.Vector3(lotte[0]+Math.sign(c)*Math.pow(Math.abs(c),.65)*39*scale,base+555*t,lotte[1]+Math.sign(s)*Math.pow(Math.abs(s),.65)*35*scale);};
 for(let level=0;level<123;level++)for(let side=0;side<64;side++){const a=side/64*Math.PI*2,b=(side+1)/64*Math.PI*2,p0=p(a,level/123),p1=p(b,level/123),p2=p(b,(level+1)/123),p3=p(a,(level+1)/123);vertices.push(...p0.toArray(),...p2.toArray(),...p1.toArray(),...p0.toArray(),...p3.toArray(),...p2.toArray());}
 for(let side=0;side<64;side++)vertices.push(lotte[0],base+555,lotte[1],...p((side+1)/64*Math.PI*2,1).toArray(),...p(side/64*Math.PI*2,1).toArray());
 const shell=new T.BufferGeometry();shell.setAttribute('position',new T.Float32BufferAttribute(vertices,3));shell.computeVertexNormals();add(shell,glass);
 for(let side=0;side<40;side++){const points=Array.from({length:25},(_,i)=>p(side/40*Math.PI*2,i/24));ribs.push(new T.TubeGeometry(new T.CatmullRomCurve3(points),48,.17,4,false));}
 const ribGeometry=mergeGeometries(ribs);ribs.forEach(g=>g.dispose());add(ribGeometry,silver);
 const linePoint=(a:number,t:number)=>{const q=p(a,t);q.x=lotte[0]+(q.x-lotte[0])*1.003;q.z=lotte[1]+(q.z-lotte[1])*1.003;return q;};const floors:number[]=[];for(let level=1;level<123;level++)for(let side=0;side<64;side++)floors.push(...linePoint(side/64*Math.PI*2,level/123).toArray(),...linePoint((side+1)/64*Math.PI*2,level/123).toArray());const floorGeometry=new T.BufferGeometry();floorGeometry.setAttribute('position',new T.Float32BufferAttribute(floors,3));group.add(new T.LineSegments(floorGeometry,new T.LineBasicMaterial({color:'#9eb2ba',transparent:true,opacity:.55})));
 const tower=landmarkDestinations[1].center,ground=terrain.height(tower[0],tower[1]);const cylinder=(rt:number,rb:number,h:number,y:number,mat:T.Material)=>{const g=new T.CylinderGeometry(rt,rb,h,48);g.translate(tower[0],ground+y,tower[1]);add(g,mat);};
 cylinder(3.7,6,100,50,white);cylinder(15,5,9,101,white);cylinder(15,15,15,113,dark);cylinder(16,16,.8,106,white);cylinder(16,16,.8,113.5,white);cylinder(16,16,.8,121,white);cylinder(9,15,9,125.5,white);cylinder(4,9,6.2,132.6,white);cylinder(.35,2,101,186.2,white);
 for(let i=0;i<40;i++){const a=i/40*Math.PI*2,g=new T.CylinderGeometry(.09,.09,15,4);g.translate(tower[0]+15*Math.cos(a),ground+113,tower[1]+15*Math.sin(a));add(g,silver);}
 for(let i=0;i<8;i++)cylinder(2.2-i*.17,2.2-i*.17,.6,142+i*11,white);
 const b63=records.find(r=>r.id==='w64989671-0');if(b63){const shape=new T.Shape(b63.ring.map(p=>new T.Vector2(p[0],-p[1]))),g63=new T.ExtrudeGeometry(shape,{depth:252,bevelEnabled:false});g63.rotateX(-Math.PI/2);const base63=terrain.height(-3242.255,6028.14);g63.translate(0,base63,0);add(g63,gold);
 const winding=Math.sign(b63.ring.reduce((sum,p,i)=>sum+p[0]*b63.ring[(i+1)%b63.ring.length][1]-b63.ring[(i+1)%b63.ring.length][0]*p[1],0));const lines:number[]=[];for(let i=0;i<b63.ring.length;i++){const a=b63.ring[i],b=b63.ring[(i+1)%b63.ring.length],length=Math.hypot(b[0]-a[0],b[1]-a[1]);if(length<.01)continue;const nx=(b[1]-a[1])/length*winding*.15,nz=-(b[0]-a[0])/length*winding*.15;for(let n=0;n<length;n+=2.4){const x=a[0]+(b[0]-a[0])*n/length+nx,z=a[1]+(b[1]-a[1])*n/length+nz;lines.push(x,base63,z,x,base63+252,z);}for(let y=4;y<252;y+=4)lines.push(a[0]+nx,base63+y,a[1]+nz,b[0]+nx,base63+y,b[1]+nz);}const grid=new T.BufferGeometry();grid.setAttribute('position',new T.Float32BufferAttribute(lines,3));group.add(new T.LineSegments(grid,new T.LineBasicMaterial({color:'#756848'})));activeReplacements.add('w64989671-0');}
 // Night lighting, as in night photographs: N Seoul Tower's white shaft is floodlit and its observatory glows warm,
 // with a red aviation beacon on the mast; Lotte World Tower and the 63 Building show lit floors through their glass.
 const beacon=new T.MeshBasicMaterial({color:'#ff2a1a'});add(new T.SphereGeometry(.9,8,6).translate(tower[0],ground+237,tower[1]),beacon);
 const glow:[T.MeshStandardMaterial,string,number][]=[[white,'#eef2ff',.5],[dark,'#ffc77a',1.1],[glass,'#d8e2ea',.16],[gold,'#e3b768',.2]];
 group.userData.setNight=(night:boolean)=>{for(const [m,c,k] of glow){m.emissive.set(c);m.emissiveIntensity=night?k:0;}beacon.visible=night;};group.userData.setNight(false);
 activeReplacements.add('w914963586-0');for(const [mat,items] of buckets){const geometry=mergeGeometries(items);items.forEach(g=>g.dispose());const mesh=new T.Mesh(geometry,mat);mesh.castShadow=mesh.receiveShadow=true;group.add(mesh);}return group;
}
