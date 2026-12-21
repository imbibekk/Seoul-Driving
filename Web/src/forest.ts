import * as T from 'three';
import {mergeGeometries} from 'three/addons/utils/BufferGeometryUtils.js';
import {seasonFor} from './natural-ground';
import {TreePool,type TreeInstance} from './trees';
// Seoul's hills are Korean red pine (소나무) over oak (참나무). Pines keep their dark crowns year-round;
// oaks turn russet in autumn and stand bare and brown-grey through winter.
const BROADLEAF:Record<string,string[]>={winter:['#6c5f52','#75685a','#5f574e'],spring:['#7d9a52','#6e8c48','#86a35a'],summer:['#4b6b35','#55753b','#416030'],autumn:['#9a6634','#a87a3c','#86592f']};
const PINE=['#2c4428','#33492b','#283d25','#3a5030'];
function jitter(g:T.BufferGeometry,amount:number,seed:number){const p=g.getAttribute('position');for(let i=0;i<p.count;i++){const k=Math.sin(i*12.9898+seed)*43758.5453;const n=(k-Math.floor(k))-.5;p.setXYZ(i,p.getX(i)*(1+n*amount),p.getY(i)*(1+n*amount*.5),p.getZ(i)*(1-n*amount));}g.computeVertexNormals();return g;}
/** Unit-height Korean red pine: tall, slightly leaning reddish trunk under flat, irregular umbrella crowns. */
export function pineGeometry(){const trunk=new T.CylinderGeometry(.018,.035,.72,4,1,true).translate(0,.36,0);trunk.rotateZ(.06);
 const lower=jitter(new T.IcosahedronGeometry(.24,1).scale(1,.42,1).translate(.03,.7,0),.3,1),upper=jitter(new T.IcosahedronGeometry(.17,1).scale(1,.5,1).translate(.06,.86,.04),.3,2);
 return colorize(trunk,'#8a5638',[lower,upper]);}
/** Unit-height broadleaf: trunk under a lumpy two-part crown. */
export function broadleafGeometry(){const trunk=new T.CylinderGeometry(.03,.05,.45,4,1,true).translate(0,.225,0);
 const a=jitter(new T.IcosahedronGeometry(.3,1).scale(1,.78,1).translate(0,.62,0),.35,3),b=jitter(new T.IcosahedronGeometry(.2,1).translate(.12,.8,-.05),.35,4);
 return colorize(trunk,'#5d5145',[a,b]);}
function colorize(trunk:T.BufferGeometry,trunkColor:string,crown:T.BufferGeometry[]){
 const paint=(g:T.BufferGeometry,c:T.Color)=>{const g2=g.index?g.toNonIndexed():g;g2.deleteAttribute('uv');const n=g2.getAttribute('position').count,col=new Float32Array(n*3);for(let i=0;i<n;i++)c.toArray(col,i*3);g2.setAttribute('color',new T.BufferAttribute(col,3));return g2;};
 // Crown vertices are white so the per-instance colour tints only the foliage; the trunk keeps its bark colour.
 const parts=[paint(trunk,new T.Color(trunkColor).multiplyScalar(2.2)),...crown.map(g=>paint(g,new T.Color(1,1,1)))];const merged=mergeGeometries(parts);parts.forEach(p=>p.dispose());return merged;}

/** Hill trees within this distance are drawn as full branching trees (trees.ts); farther ones as cheap instanced crowns. */
export const FOREST_NEAR=320,FOREST_NEAR_MAX=2500;
export class ForestPool{
 private near:TreePool;private arrays:Float32Array[]=[];private fx=Infinity;private fz=Infinity;
 private meshes:[T.InstancedMesh|undefined,T.InstancedMesh|undefined]=[undefined,undefined];
 private material=new T.MeshStandardMaterial({vertexColors:true,roughness:.95});
 private season='winter';
 constructor(private scene:T.Scene,month=new Date(Date.now()+9*3600000).getUTCMonth()+1){this.season=seasonFor(month);this.near=new TreePool(scene,120,false);}
 /** Re-partitions near and far hill trees after the player has moved 60 m. */
 focus(x:number,z:number){if(Math.hypot(x-this.fx,z-this.fz)<60)return;this.fx=x;this.fz=z;this.sync(this.arrays);}
 setMonth(month:number,arrays:Float32Array[]){const s=seasonFor(month);if(s===this.season)return;this.season=s;this.sync(arrays);}
 sync(arrays:Float32Array[]){this.arrays=arrays;
  // Nearest hill trees become real species models: Korean red pine (5) and oak, drawn with the broadleaf habit (6).
  const near:(TreeInstance&{d:number})[]=[],isNear=(a:Float32Array,i:number)=>Math.hypot(a[i]-this.fx,a[i+2]-this.fz)<FOREST_NEAR;
  for(const a of arrays)for(let i=0;i<a.length;i+=5)if(isNear(a,i)){const h=a[i+3],kind=a[i+4];near.push({x:a[i],y:a[i+1]-.4,z:a[i+2],height:Math.max(4,h),radius:h*(kind?.42:.34),species:kind?6:5,pit:0,d:Math.hypot(a[i]-this.fx,a[i+2]-this.fz)});}
  near.sort((a,b)=>a.d-b.d);const kept=near.slice(0,FOREST_NEAR_MAX),cut=kept.length?kept[kept.length-1].d:0;this.near.set(kept);
  const skip=(a:Float32Array,i:number)=>isNear(a,i)&&Math.hypot(a[i]-this.fx,a[i+2]-this.fz)<=cut&&kept.length>0;
  const counts=[0,0];for(const a of arrays)for(let i=0;i<a.length;i+=5)if(!skip(a,i))counts[a[i+4]]++;
  const matrix=new T.Matrix4(),q=new T.Quaternion(),pos=new T.Vector3(),scale=new T.Vector3(),color=new T.Color(),up=new T.Vector3(0,1,0);
  for(const kind of [0,1] as const){
   let mesh=this.meshes[kind];const count=counts[kind];
   if(!count){if(mesh)mesh.count=0;continue;}
   if(!mesh||mesh.instanceMatrix.count<count){if(mesh){this.scene.remove(mesh);mesh.dispose();mesh.geometry.dispose();}
    mesh=new T.InstancedMesh(kind?broadleafGeometry():pineGeometry(),this.material,2**Math.ceil(Math.log2(count)));mesh.castShadow=false;mesh.receiveShadow=true;mesh.userData.omitWetReflection=true;mesh.name=kind?'forest-broadleaf':'forest-pine';this.meshes[kind]=mesh;this.scene.add(mesh);}
   const palette=kind?BROADLEAF[this.season]:PINE;let n=0;
   for(const a of arrays)for(let i=0;i<a.length;i+=5){if(a[i+4]!==kind||skip(a,i))continue;const h=a[i+3],r=Math.abs(Math.sin(a[i]*.37+a[i+2]*.71));
    // Trees sink slightly so crowns stay grounded on the 50 m terrain triangles.
    pos.set(a[i],a[i+1]-.4,a[i+2]);q.setFromAxisAngle(up,r*Math.PI*2);const w=h*(kind?1.05+r*.35:.9+r*.45);scale.set(w,h,w);
    mesh.setMatrixAt(n,matrix.compose(pos,q,scale));color.set(palette[Math.floor(r*997)%palette.length]).multiplyScalar(.85+.3*((r*31)%1));mesh.setColorAt(n,color);n++;}
   mesh.count=n;mesh.instanceMatrix.needsUpdate=true;if(mesh.instanceColor)mesh.instanceColor.needsUpdate=true;mesh.computeBoundingSphere();
  }
 }
 dispose(){for(const m of this.meshes)if(m){this.scene.remove(m);m.dispose();m.geometry.dispose();}this.material.dispose();}
}
