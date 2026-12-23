import * as T from 'three';
import {settleSnow} from './settled-snow';
import {texture} from './materials';
import {TREE_GRATE_WIDTH} from './tree-clearance';
import {autumnTint,foliageMaterial,foliageBare} from './vegetation';
/**
 * Procedural 3D street trees for Seoul, one branching skeleton per species of the street-tree register
 * (0 ginkgo, 1 plane tree, 2 zelkova, 3 cherry, 4 fringe tree, 5 Korean red pine, 6 other).
 * Silhouettes follow reference photographs of Seoul streets:
 *  - ginkgo (은행나무): single straight leader, sparse ascending limbs, narrow cone, knobbly short twigs;
 *  - plane tree (양버즘나무): stout trunk forking at ~3 m into a few heavy spreading limbs, camouflage bark;
 *  - zelkova (느티나무): short trunk splitting into many upright limbs that fan out into a vase;
 *  - cherry / fringe tree: low, rounded and spreading; red pine: leaning red trunk with a flat, layered top.
 * Branches are real tapered tubes, so winter crowns read as branch structure rather than painted cards;
 * leaf (or fine twig) cards cluster only on terminal shoots.
 */
type Habit={leader:boolean;fork:number;limbs:number;limbAngle:number;limbLen:number;children:number[];childAngle:number;ratio:number;levels:number;up:number[];wiggle:number;trunkR:number;card:number;cardsPerTip:number;lean:number;cone:number};
const HABITS:Habit[]=[
 {leader:true,fork:.2,limbs:13,limbAngle:.85,limbLen:.36,children:[0,4,3,2],childAngle:.62,ratio:.5,levels:3,up:[0,.32,.25,.15],wiggle:.12,trunkR:.03,card:1.25,cardsPerTip:2,lean:0,cone:.82},
 {leader:false,fork:.3,limbs:4,limbAngle:.66,limbLen:.46,children:[0,5,4,3],childAngle:.72,ratio:.58,levels:3,up:[0,.14,-.02,-.1],wiggle:.22,trunkR:.042,card:1.7,cardsPerTip:3,lean:.04,cone:0},
 {leader:false,fork:.22,limbs:7,limbAngle:.52,limbLen:.6,children:[0,4,4,3],childAngle:.55,ratio:.5,levels:3,up:[0,.08,.04,0],wiggle:.16,trunkR:.022,card:1.5,cardsPerTip:3,lean:.02,cone:0},
 {leader:false,fork:.28,limbs:5,limbAngle:.9,limbLen:.5,children:[0,4,3,3],childAngle:.7,ratio:.55,levels:3,up:[0,.05,-.05,-.1],wiggle:.25,trunkR:.04,card:1.4,cardsPerTip:3,lean:.06,cone:0},
 {leader:false,fork:.32,limbs:5,limbAngle:.6,limbLen:.45,children:[0,4,3,3],childAngle:.62,ratio:.55,levels:3,up:[0,.12,.05,0],wiggle:.2,trunkR:.035,card:1.4,cardsPerTip:3,lean:.03,cone:0},
 {leader:true,fork:.5,limbs:10,limbAngle:1.25,limbLen:.3,children:[0,4,3,0],childAngle:.75,ratio:.5,levels:2,up:[0,.18,.35,0],wiggle:.3,trunkR:.032,card:1.8,cardsPerTip:3,lean:.16,cone:.55},
 {leader:false,fork:.3,limbs:5,limbAngle:.62,limbLen:.5,children:[0,4,4,3],childAngle:.62,ratio:.55,levels:3,up:[0,.12,.05,-.02],wiggle:.2,trunkR:.038,card:1.5,cardsPerTip:3,lean:.03,cone:0},
];
// The municipal register distinguishes these smaller understory trees from
// avenue elms. Dimensions in the tile palette are visual estimates.
HABITS.push(
 {...HABITS[4],fork:.09,limbs:7,limbAngle:.70,limbLen:.54,trunkR:.018,card:1.35}, // 무궁화
 {...HABITS[3],fork:.24,limbs:5,limbAngle:.91,limbLen:.52,trunkR:.026}, // 때죽나무
 {...HABITS[3],fork:.23,limbs:6,limbAngle:.85,limbLen:.58,trunkR:.031}, // 단풍나무
 {...HABITS[2],fork:.31,limbs:5,limbAngle:.63,limbLen:.60,trunkR:.032} // 느릅나무
);
/** Reference model height (m); instances scale to their own height. */
export const MODEL_HEIGHT=10;
const BARK=['#b2a798','#c9c2b2','#bab2a4','#86706a','#b0a798','#d89a78','#aa9f92','#9a9185','#aea296','#9e998e','#a49884'].map(c=>new T.Color(c));
const whiteBarkTint=new T.Color(0xffffff);
const UP=new T.Vector3(0,1,0);
function lcg(seed:number){return ()=>(seed=(seed*16807)%2147483647)/2147483647;}

class Builder{
 pos:number[]=[];nor:number[]=[];uv:number[]=[];idx:number[]=[];colors:number[]=[];
 /** Tapered tube through a polyline; consecutive rings share orientation to avoid twisting. */
 tube(pts:T.Vector3[],radii:number[],sides:number,rootFlare=false){
  const base=this.pos.length/3;let along=0;let normal=new T.Vector3();
  for(let i=0;i<pts.length;i++){
   const d=(i<pts.length-1?pts[i+1].clone().sub(pts[i]):pts[i].clone().sub(pts[i-1])).normalize();
   if(i===0){normal=Math.abs(d.y)<.95?new T.Vector3().crossVectors(d,UP).normalize():new T.Vector3(1,0,0);}else{normal.sub(d.clone().multiplyScalar(normal.dot(d))).normalize();along+=pts[i].distanceTo(pts[i-1]);}
   const binormal=new T.Vector3().crossVectors(d,normal);
   const basal=rootFlare?Math.max(0,1-Math.max(0,pts[i].y)/1.15):0;
   for(let s=0;s<=sides;s++){const a=s/sides*Math.PI*2,n=normal.clone().multiplyScalar(Math.cos(a)).addScaledVector(binormal,Math.sin(a));
    // Fluting widens where the trunk enters the soil and dies out by waist height.
    const fluted=basal>0&&sides>=12;
    const lobe=fluted?.34+.23*Math.cos(3*a+.7)+.12*Math.sin(2*a):.34;
    const radius=radii[i]*(1+basal*basal*lobe);
    this.pos.push(pts[i].x+n.x*radius,pts[i].y+n.y*radius,pts[i].z+n.z*radius);
    if(fluted){
     const derivative=-.69*Math.sin(3*a+.7)+.24*Math.cos(2*a);
     const tangent=binormal.clone().multiplyScalar(Math.cos(a)).addScaledVector(normal,-Math.sin(a));
     n.addScaledVector(tangent,-basal*basal*derivative/(1+basal*basal*lobe));
    }
    if(basal>0)n.addScaledVector(d,2*basal*lobe*radii[i]/1.15).normalize();
    this.nor.push(n.x,n.y,n.z);this.uv.push(s/sides,along/1.6);}
  }
  for(let i=0;i<pts.length-1;i++)for(let s=0;s<sides;s++){const a=base+i*(sides+1)+s,b=a+sides+1;this.idx.push(a,a+1,b,a+1,b+1,b);}
 }
 /** Three outward faces converge at the woody tip. */
 shoot(root:T.Vector3,tip:T.Vector3,radius:number){
  const axis=tip.clone().sub(root).normalize();
  const radial=new T.Vector3().crossVectors(axis,Math.abs(axis.y)<.97?UP:new T.Vector3(1,0,0)).normalize();
  const start=this.pos.length/3;
  for(let i=0;i<3;i++){
   const n=radial.clone().applyAxisAngle(axis,i*2*Math.PI/3);
   this.pos.push(root.x+n.x*radius,root.y+n.y*radius,root.z+n.z*radius);
   this.nor.push(n.x,n.y,n.z);
  }
  for(let i=0;i<3;i++){
   const n=radial.clone().applyAxisAngle(axis,(i+.5)*2*Math.PI/3);
   this.pos.push(tip.x,tip.y,tip.z);this.nor.push(n.x,n.y,n.z);
   this.idx.push(start+i,start+(i+1)%3,start+3+i);
  }
 }
 /** Align the painted stem with its twig. UV (0.5, 0.04) is the stem base. */
 card(root:T.Vector3,dir:T.Vector3,size:number,rnd:()=>number){
  const radial=new T.Vector3(root.x,0,root.z).normalize();
  const along=dir.clone().multiplyScalar(.52).addScaledVector(radial,.60);
  along.y+=rnd()*.50-.56;
  if(along.lengthSq()<.001)along.copy(UP);
  along.normalize();
  const across=new T.Vector3().crossVectors(along,Math.abs(along.y)>.96?new T.Vector3(1,0,0):UP).normalize();
  across.applyAxisAngle(along,(rnd()-.5)*2.1);
  const halfWidth=size*(.40+rnd()*.10),base=this.pos.length/3,tone=.82+rnd()*.17;
  for(const [u,v] of [[0,0],[1,0],[1,1],[0,1]]){
   const p=root.clone().addScaledVector(across,(2*u-1)*halfWidth).addScaledVector(along,(v-.04)*size);
   this.pos.push(p.x,p.y,p.z);this.uv.push(u,v);
   const normal=new T.Vector3(p.x,1.5+(p.y-5)*.55,p.z).normalize();
   this.nor.push(normal.x,normal.y,normal.z);
   const exposure=Math.min(1,.54+.055*Math.hypot(p.x,p.z)+.032*Math.max(0,p.y-3));
   const shade=tone*exposure*(.76+.24*v);this.colors.push(shade,shade,shade*.98);
  }
  this.idx.push(base,base+1,base+2,base,base+2,base+3);
 }
 geometry(){const g=new T.BufferGeometry();g.setAttribute('position',new T.Float32BufferAttribute(this.pos,3));g.setAttribute('normal',new T.Float32BufferAttribute(this.nor,3));if(this.uv.length)g.setAttribute('uv',new T.Float32BufferAttribute(this.uv,2));if(this.colors.length)g.setAttribute('color',new T.Float32BufferAttribute(this.colors,3));g.setIndex(this.idx);g.computeBoundingBox();g.computeBoundingSphere();return g;}
}

export type TreeModel={wood:T.BufferGeometry;cards:T.BufferGeometry;radius:number;height:number};
// Four branching habits retain the ascending zelkova vase. All dimensions
// are inferred, including the higher clear stem on the more upright trees.
const zelkovaForms=[
 {fork:.22,limbs:7,angle:.59,lean:.055,spread:.32},
 {fork:.31,limbs:5,angle:.48,lean:.085,spread:.22},
 {fork:.19,limbs:6,angle:.74,lean:.11,spread:.43},
 {fork:.27,limbs:5,angle:.64,lean:.065,spread:.36}
];
/** Build one species at the given level of detail (0 near, 1 far). Deterministic for tests and caching. */
export type Lod=0|1|2;
export function growTree(species:number,lod:Lod=0,variant=0):TreeModel{
 const h=HABITS[species]??HABITS[6],seed=1009+species*7919+variant*4093,rnd=lcg(seed),H=MODEL_HEIGHT,wood=new Builder(),cards=new Builder();
 const form=species===2?zelkovaForms[variant%zelkovaForms.length]:undefined;
 const stemRadii:number[]=[];
 const maxLevel=lod===2?1:lod?Math.max(1,h.levels-1):h.levels,sides=lod===2?[4,3,3,3]:lod?[5,3,3,3]:[12,6,4,3],segs=lod===2?[3,2,2,2]:lod?[4,3,2,2]:[8,6,4,3];
 const branch=(origin:T.Vector3,dir:T.Vector3,len:number,r0:number,level:number,tipR:number,path:number,trunk?:{rings:T.Vector3[];widths:number[]})=>{
  const rnd=lcg(path);
  const n=[8,6,4,3][level],pts=[origin.clone()],radii=[r0];let d=dir.clone(),p=origin.clone();
  // Let a scaffold branch open out from the fork, then turn its
  // tip upward. Solve the full branch curve before sampling any LOD.
  const sweep=form&&level===1?Math.sin(path*.713)*.35:0;
  for(let i=1;i<=n;i++){
   if(form&&level===1){
    d.applyAxisAngle(UP,sweep/n);
    d.addScaledVector(UP,form.spread*(i/n-.48)*5/n);
   }
   d.addScaledVector(UP,h.up[level]*1.2/n).add(new T.Vector3(rnd()-.5,(rnd()-.5)*.5,rnd()-.5).multiplyScalar(h.wiggle*(level?1:.25)/Math.sqrt(n))).normalize();
   p=p.clone().addScaledVector(d,len/n);pts.push(p);radii.push(r0+(tipR-r0)*i/n);
  }
  const draw=segs[level],steps=Array.from({length:draw+1},(_,i)=>Math.round(i*n/draw));
  const rings=steps.map(i=>pts[i]),widths=steps.map(i=>radii[i]);
  if(level===0){rings.unshift(new T.Vector3(0,-.25,0));widths.unshift(r0*1.45);}
  // Sweep across the main fork in one piece so bark and normals follow
  // the bend from the base into the limb without a rim or a texture seam.
  if(trunk)wood.tube(trunk.rings.concat(rings.slice(1)),trunk.widths.concat(widths.slice(1)),sides[0],true);
  else if(level!==0||h.leader)wood.tube(rings,widths,sides[level],level===0);
  const at=(t:number)=>{
   // Place each fork and spray on the rendered chord even when distant
   // trees skip intermediate rings of the authored branch curve.
   const f=t*n;
   let i=0;while(i<draw-1&&steps[i+1]<f)i++;
   const a=steps[i],b=steps[i+1],k=(f-a)/(b-a);
   return {p:pts[a].clone().lerp(pts[b],k),d:pts[b].clone().sub(pts[a]).normalize(),r:T.MathUtils.lerp(radii[a],radii[b],k)};
  };
  if(level>=maxLevel){
   const count=lod===2?h.cardsPerTip+1:lod?h.cardsPerTip+1:h.cardsPerTip,size=h.card*(lod===2?2.6:lod?1.5:1);
   for(let k=0;k<count;k++){const s=at(.3+.7*(k+rnd())/count);cards.card(s.p,s.d,size*(.8+rnd()*.45),rnd);stemRadii.push(s.r);}
   return;
  }
  const count=level===0?(form?.limbs??h.limbs):h.children[level]||0;let azimuth=rnd()*Math.PI*2;
  for(let c=0;c<count;c++){
   azimuth+=2.39996+(rnd()-.5)*.5;
   let t:number,angle:number,length:number;
   if(level===0&&h.leader){t=h.fork+(1-h.fork)*.94*(c+.3+rnd()*.4)/count;const rel=(t-h.fork)/(1-h.fork);angle=h.limbAngle*(1-.3*rel)+(rnd()-.5)*.25;length=H*h.limbLen*(1-h.cone*rel)*(.8+rnd()*.4);}
   else if(level===0){t=form ? .59+.41*rnd() : .92+rnd()*.08;angle=(form?.angle??h.limbAngle)+(rnd()-.5)*(species===2?.54:.3);length=H*h.limbLen*(.82+rnd()*.36);}
   else{t=.28+.7*(c+rnd()*.8)/count;angle=h.childAngle+(rnd()-.5)*.35;length=len*h.ratio*(1.1-.45*t)*(.8+rnd()*.4);}
   const continuation=level===0&&!h.leader&&c===count-1;
   if(continuation){t=1;angle*=.50;}
   const s=at(t),axis=s.d,a=Math.abs(axis.y)<.95?new T.Vector3().crossVectors(axis,UP).normalize():new T.Vector3(1,0,0),b=new T.Vector3().crossVectors(axis,a);
   const side=a.multiplyScalar(Math.cos(azimuth)).addScaledVector(b,Math.sin(azimuth)),childDir=axis.clone().multiplyScalar(Math.cos(angle)).addScaledVector(side,Math.sin(angle)).normalize();
   const cr=continuation?s.r:Math.max(.012,s.r*(level===0?(h.leader?.42:form?1/Math.sqrt(form.limbs):.68):.6));
   branch(s.p,childDir,length,cr,level+1,Math.max(.006,cr*(level+1>=h.levels?.25:.45)),(path*113+(c+1)*379)%2147483646+1,continuation?{rings,widths}:undefined);
  }
 };
 // Trunk: short for forking species, nearly full height for central-leader species. Slight lean and root flare.
 const leanAmount=form?.lean??h.lean;
 const lean=new T.Vector3((rnd()-.5)*leanAmount*2,1,(rnd()-.5)*leanAmount*2).normalize(),r0=H*h.trunkR;
 const trunkLen=h.leader?H*.93:H*(form?.fork??h.fork);
 branch(new T.Vector3(0,.3,0),lean,trunkLen,r0,0,h.leader?r0*.18:r0*.78,seed);
 const w=wood.geometry(),c=cards.geometry(),box=new T.Box3().union(w.boundingBox!).union(c.boundingBox!);
 c.userData.stemRadii=new Float32Array(stemRadii);
 return {wood:w,cards:c,radius:Math.max(-box.min.x,box.max.x,-box.min.z,box.max.z)*.85,height:box.max.y};
}

// Shared local scans. Brown bark is an approximation for furrowed ginkgo and elm.
const scan:Record<number,string>={0:'bark_brown_01',1:'bark_platanus',2:'japanese_zelkova_bark',3:'sakura_bark',4:'japanese_zelkova_bark',6:'trident_maple_bark',7:'japanese_zelkova_bark',8:'bark_brown_01',9:'trident_maple_bark',10:'bark_brown_01'};
// Build bare shoots on demand from the same attachment points as summer sprays.
const winterGeometry=new WeakMap<T.BufferGeometry,T.BufferGeometry>();
const twigMaterial=settleSnow(new T.MeshStandardMaterial({color:'#665547',roughness:.98}),'branch');
export function bareShoots(cards:T.BufferGeometry,lod:Lod){
 const cached=winterGeometry.get(cards);if(cached)return cached;
 const p=cards.getAttribute('position'),twigs=new Builder(),vertex=(i:number)=>new T.Vector3().fromBufferAttribute(p,i);
 for(let i=0;i<p.count;i+=4){
  const left=vertex(i),right=vertex(i+1),base=left.clone().lerp(right,.5);
  const tip=vertex(i+3).lerp(vertex(i+2),.5);
  const root=base.clone().lerp(tip,.04),fork=root.clone().lerp(tip,.56);
  const side=right.sub(left).multiplyScalar((i%8===0?.19:-.19));
  const radius=Math.min(cards.userData.stemRadii[i/4]*.80,lod===0?.019:lod===1?.028:.042);
  twigs.shoot(root,tip,radius);
  if(lod===0||lod===1&&i%8===0)twigs.shoot(fork,fork.clone().lerp(tip,.64).add(side),radius*.55);
 }
 const geometry=twigs.geometry();winterGeometry.set(cards,geometry);return geometry;
}
const barkMaps=new Map<number,T.Texture>();
/** Fallback bark for species without a scanned material. */
function barkTexture(species:number){let map=barkMaps.get(species);if(map||typeof document==='undefined')return map;
 const canvas=document.createElement('canvas');canvas.width=128;canvas.height=256;const c=canvas.getContext('2d')!,rnd=lcg(77+species);
 const base=species===5?'#b07858':'#9a9288';c.fillStyle=base;c.fillRect(0,0,128,256);
  for(let i=0;i<46;i++){const x=rnd()*128,w=1+rnd()*3.5;c.strokeStyle=`rgba(30,24,20,${.25+rnd()*.35})`;c.lineWidth=w;c.beginPath();c.moveTo(x,0);let y=0,xx=x;while(y<256){y+=10+rnd()*22;xx+=(rnd()-.5)*7;c.lineTo(xx,y);}c.stroke();}
  for(let i=0;i<260;i++){c.fillStyle=`rgba(${rnd()<.5?255:20},${rnd()<.5?250:18},${rnd()<.5?240:15},${.05+rnd()*.08})`;c.fillRect(rnd()*128,rnd()*256,2+rnd()*6,2+rnd()*10);}
 map=new T.CanvasTexture(canvas);map.wrapS=map.wrapT=T.RepeatWrapping;map.colorSpace=T.SRGBColorSpace;map.anisotropy=4;barkMaps.set(species,map);return map;}

let needles:T.MeshStandardMaterial|undefined;
/** Korean red pine keeps dark needle tufts all year, so it does not follow the deciduous season material. */
function needleMaterial(){if(needles)return needles;let map:T.Texture|undefined;
 if(typeof document!=='undefined'){const canvas=document.createElement('canvas');canvas.width=canvas.height=128;const c=canvas.getContext('2d')!,rnd=lcg(4242);c.lineCap='round';
  for(let i=0;i<34;i++){const cx=20+rnd()*88,cy=20+rnd()*88;for(let k=0;k<26;k++){const a=rnd()*Math.PI*2,l=6+rnd()*12;c.strokeStyle=`hsl(${95+rnd()*30} ${28+rnd()*18}% ${16+rnd()*16}%)`;c.lineWidth=1.3;c.beginPath();c.moveTo(cx,cy);c.lineTo(cx+Math.cos(a)*l,cy+Math.sin(a)*l);c.stroke();}}
  map=new T.CanvasTexture(canvas);map.colorSpace=T.SRGBColorSpace;}
 needles=new T.MeshStandardMaterial({alphaTest:.4,side:T.DoubleSide,alphaToCoverage:true,roughness:1,color:'#d8dccb'});if(map)needles.map=map;needles.userData.sharedFoliage=true;settleSnow(needles,'branch');return needles;}

type SurfaceHeight=(x:number,z:number)=>number|undefined;
/** Fit a thin grate to five points on the actual sidewalk. At a curb break or
 * mixed ground the tree keeps its bare planting opening. */
export function grateMatrix(x:number,z:number,yaw:number,surface:SurfaceHeight,m:T.Matrix4){
 const c=Math.cos(yaw),s=Math.sin(yaw),h=TREE_GRATE_WIDTH/2;
 const centre=surface(x,z);if(centre===undefined)return false;
 const at=(u:number,v:number)=>surface(x+c*u-s*v,z+s*u+c*v);
 const a=at(-h,-h),b=at(h,-h),d=at(-h,h),e=at(h,h);
 if(a===undefined||b===undefined||d===undefined||e===undefined)return false;
 const mid=(a+b+d+e)/4,sx=(b+e-a-d)/(4*h),sz=(d+e-a-b)/(4*h);
 if(Math.abs(centre-mid)>.012||Math.abs(a+e-b-d)>.025||Math.hypot(sx,sz)>.12)return false;
 const top=Math.max(centre,mid+Math.abs(a+e-b-d)/4)+.005;
 m.set(c,0,-s,x, sx,1,sz,top, s,0,c,z, 0,0,0,1);
 return true;
}
let grateMap:T.Texture|undefined;
function grateTexture(){
 if(grateMap||typeof document==='undefined')return grateMap;
 const size=256,c=document.createElement('canvas');c.width=c.height=size;
 const g=c.getContext('2d')!,rnd=lcg(1471);g.fillStyle='#686960';g.fillRect(0,0,size,size);
 // Five rings of drainage slots with solid ribs. Dirt collects in the slots
 // and in the circular opening left around the living trunk.
 g.lineWidth=7;
 for(let r=55;r<166;r+=21){
  const sectors=Math.max(12,Math.round(r*.22));
  for(let i=0;i<sectors;i++){
   const a=i*2*Math.PI/sectors,b=(i+.76)*2*Math.PI/sectors;
   g.strokeStyle='#34372f';g.beginPath();g.arc(128,129,r,a,b);g.stroke();
   g.lineWidth=1.3;g.strokeStyle='#929083';g.beginPath();g.arc(128,128,r+4,a,b);g.stroke();g.lineWidth=7;
  }
 }
 g.fillStyle='#494236';g.beginPath();g.arc(128,128,45,0,Math.PI*2);g.fill();
 for(let i=0;i<5300;i++){
  g.fillStyle=i%2?'rgba(25,22,17,.16)':'rgba(215,202,171,.14)';
  g.fillRect(rnd()*size,rnd()*size,1+rnd()*1.5,1+rnd()*1.3);
 }
 g.strokeStyle='#56564d';g.lineWidth=4;g.strokeRect(3,3,250,250);
 g.fillStyle='#36392f';g.fillRect(126,4,2,79);g.fillRect(126,173,2,79);
 grateMap=new T.CanvasTexture(c);grateMap.colorSpace=T.SRGBColorSpace;grateMap.anisotropy=8;return grateMap;
}
const models=new Map<string,TreeModel>();
export function treeModel(species:number,lod:Lod,variant=0){const key=`${species}:${lod}:${variant}`;let m=models.get(key);if(!m){m=growTree(species,lod,variant);models.set(key,m);}return m;}
const woodMats=new Map<number,T.MeshStandardMaterial>();
function woodMaterial(species:number){let m=woodMats.get(species);if(!m){m=settleSnow(new T.MeshStandardMaterial({roughness:.95}),'branch');const asset=scan[species];
 if(asset&&typeof document!=='undefined'){
  m.map=texture(asset+'_diffuse',true);m.normalMap=texture(asset+'_nor_gl');m.normalScale.set(.55,.55);
 }else{m.map=barkTexture(species)??null;}woodMats.set(species,m);}return m;}
let headlessCards:T.MeshStandardMaterial|undefined;
// Seasonal leaf textures are drawn on a canvas; headless (tests) falls back to a plain material.
const cardMaterial=(species:number)=>species===5?needleMaterial():typeof document==='undefined'?(headlessCards??=new T.MeshStandardMaterial({side:T.DoubleSide})):foliageMaterial();

/** One tree instance: position of the trunk base, total height (m), crown radius (m), species, optional pit yaw (+1). */
export type TreeInstance={x:number;y:number;z:number;height:number;radius:number;species:number;pit:number;registered?:boolean;fallback?:boolean;tint?:[number,number,number]};
/** Resolve overlapping sources after all visible tiles have been collected. Street pits
 * occupy physical space, while two unmapped understory stems can naturally grow together. */
export function mergeTreeLocations(authored:TreeInstance[],mapped:TreeInstance[]){
 const spatial=new Map<string,TreeInstance[]>(),result:TreeInstance[]=[];
 const sorted=(a:TreeInstance,b:TreeInstance)=>a.x-b.x||a.z-b.z||a.species-b.species;
 const registered=mapped.filter(t=>t.pit||t.registered).sort(sorted);
 function insert(tree:TreeInstance,protect:boolean){
  const ix=Math.floor(tree.x/2),iz=Math.floor(tree.z/2);
  for(let x=ix-1;x<=ix+1;x++)for(let z=iz-1;z<=iz+1;z++){
   if(spatial.get(x+'_'+z)?.some(t=>{
    const separateSoilRecords=t.registered&&tree.registered&&!t.pit&&!tree.pit;
    const distanceSquared=(t.x-tree.x)**2+(t.z-tree.z)**2;
    return separateSoilRecords?distanceSquared<.01:distanceSquared<4;
   }))return;
  }
  result.push(tree);
  if(protect){const key=ix+'_'+iz,bin=spatial.get(key)??[];bin.push(tree);spatial.set(key,bin);}
 }
 for(const t of authored.filter(t=>!t.fallback).sort(sorted))insert(t,true);
 for(const t of registered)insert(t,true);
 for(const t of authored.filter(t=>t.fallback).sort(sorted)){
  // A surveyed tree within one planting interval owns this part of the row.
  const ix=Math.floor(t.x/2),iz=Math.floor(t.z/2);
  let surveyed=false;
  for(let x=ix-4;x<=ix+4&&!surveyed;x++)for(let z=iz-4;z<=iz+4&&!surveyed;z++)
   surveyed=spatial.get(x+'_'+z)?.some(p=>(p.pit||p.registered)&&(p.x-t.x)**2+(p.z-t.z)**2<49)??false;
  if(!surveyed)insert(t,true);
 }
 for(const t of mapped)if(!t.pit&&!t.registered)insert(t,false);
 return result;
}

// Hash decimetre survey coordinates independently of stream order.
function treeHash(x:number,z:number){
 let h=Math.imul(Math.round(x*10),0x9e3779b1)^Math.imul(Math.round(z*10),0x85ebca77);
 h=Math.imul(h^(h>>>16),0x7feb352d);
 return (h^(h>>>15))>>>0;
}
/** Near trees (<140 m) get full branching, mid-distance a lighter skeleton, far (>450 m) trunk, limbs and a few large crown cards.
 * Only near trees cast shadows. Re-partitioned as the player moves. */
export class TreePool{
 private items:TreeInstance[]=[];private meshes=new Map<string,{wood:T.InstancedMesh;cards:T.InstancedMesh}>();private pit?:T.InstancedMesh;private knit?:T.InstancedMesh;
 private fx=Infinity;private fz=Infinity;private paving?:SurfaceHeight;
 constructor(private scene:T.Object3D,private nearRadius=140,private shadows=true){}
 get placements():readonly TreeInstance[]{return this.items;}
 set(items:TreeInstance[]){this.items=items;this.layout();}
 /** Tile data: trunks (7 floats: x, ground, z, trunk height, girth, pit, species) and crown matrices (16 floats). */
 sync(tiles:{trunks?:Float32Array|number[];trees?:Float32Array|number[];treeColors?:Float32Array|number[]}[],allows:(x:number,z:number,pit:number)=>boolean=()=>true,authored:TreeInstance[]=[]){
  const items:TreeInstance[]=[],m=new T.Matrix4(),p=new T.Vector3(),q=new T.Quaternion(),s=new T.Vector3();
  for(const t of tiles){if(!t.trunks||!t.trees)continue;const n=Math.min(t.trunks.length/7,t.trees.length/16),colored=t.treeColors&&t.treeColors.length===n*3;
   for(let i=0;i<n;i++){const k=t.trunks,x=k[i*7],g=k[i*7+1],z=k[i*7+2];
    const encoded=k[i*7+5],pit=Math.max(0,encoded);
    if(!allows(x,z,pit))continue;
    m.fromArray(t.trees,i*16).decompose(p,q,s);
    items.push({x,y:g,z,height:Math.max(3,p.y+1.25*s.y-g),radius:Math.max(1,s.x),species:k[i*7+6]|0,pit,registered:encoded!==0,tint:colored?[t.treeColors![i*3],t.treeColors![i*3+1],t.treeColors![i*3+2]]:undefined});}}
  this.items=mergeTreeLocations(authored.filter(t=>allows(t.x,t.z,t.pit)),items);this.layout();
 }
 /** Cheap per-frame call: re-partitions level of detail after the player has moved 35 m. */
 focus(x:number,z:number){if(Math.hypot(x-this.fx,z-this.fz)<35)return;this.fx=x;this.fz=z;this.layout();}
 private mesh(species:number,lod:Lod,count:number,variant:number,sector:number){const key=`${species}:${lod}:${variant}:${sector}`;let entry=this.meshes.get(key);
  const model=treeModel(species,lod,variant),bare=species!==5&&foliageBare();
  const geometry=bare?bareShoots(model.cards,lod):model.cards,material=bare?twigMaterial:cardMaterial(species);
  if(entry&&entry.wood.instanceMatrix.count>=count){entry.cards.geometry=geometry;entry.cards.material=material;return entry;}
  if(entry){for(const mesh of [entry.wood,entry.cards]){this.scene.remove(mesh);mesh.dispose();}}
  const capacity=2**Math.ceil(Math.log2(Math.max(8,count)));
  const wood=new T.InstancedMesh(model.wood,woodMaterial(species),capacity),cards=new T.InstancedMesh(geometry,material,capacity);
  wood.userData.omitWetReflection=cards.userData.omitWetReflection=lod===2;
  wood.name=`tree-wood-${species}-${lod}`+(variant>1?"-form-"+variant:variant?"-alternate":"");cards.name=`tree-crown-${species}-${lod}`+(variant>1?"-form-"+variant:variant?"-alternate":"");wood.castShadow=cards.castShadow=this.shadows&&lod===0;wood.receiveShadow=cards.receiveShadow=true;
  this.scene.add(wood,cards);entry={wood,cards};this.meshes.set(key,entry);return entry;}
 layout(){
  const buckets=new Map<string,TreeInstance[]>(),near=this.nearRadius;
  for(const t of this.items){
   const distance=Math.hypot(t.x-this.fx,t.z-this.fz),lod=distance<near?0:distance<450?1:2;
   const species=HABITS[t.species]?t.species:6;
   const variant=species===2?treeHash(t.x,t.z)%zelkovaForms.length:
    [0,1,6,10].includes(species)?Math.abs(Math.round(t.x*17+t.z*3))%2:0;
   const sector=lod===2&&this.shadows?Math.floor((Math.atan2(t.z-this.fz,t.x-this.fx)/Math.PI+1)*4)%8||0:0,key=`${species}:${lod}:${variant}:${sector}`;
   let list=buckets.get(key);if(!list)buckets.set(key,list=[]);list.push(t);
  }
  for(const [key,entry] of this.meshes)if(!buckets.has(key)){entry.wood.count=entry.cards.count=0;}
  const m=new T.Matrix4(),q=new T.Quaternion(),pos=new T.Vector3(),scale=new T.Vector3(),col=new T.Color();
  for(const [key,list] of buckets){const [species,lod,variant,sector]=key.split(':').map(Number) as [number,Lod,number,number],model=treeModel(species,0,variant),entry=this.mesh(species,lod,list.length,variant,sector);
   list.forEach((t,i)=>{const turn=treeHash(t.x,t.z)/4294967296;q.setFromAxisAngle(UP,turn*Math.PI*2);const sy=t.height/model.height,sxz=sy*Math.min(1.3,Math.max(.75,t.radius/(model.radius*sy)));
    pos.set(t.x,t.y-.1,t.z);scale.set(sxz,sy,sxz);m.compose(pos,q,scale);entry.wood.setMatrixAt(i,m);entry.cards.setMatrixAt(i,m);
    const vary=.88+.24*((turn*13)%1);col.copy(scan[species]?whiteBarkTint:BARK[species]??BARK[6]).multiplyScalar(vary);entry.wood.setColorAt(i,col);
    if(entry.cards.material===twigMaterial)col.setScalar(vary);
    else{const leaf=(species===5?null:autumnTint(species))??t.tint??[1,1,1];col.setRGB(leaf[0]*vary,leaf[1]*vary,leaf[2]*vary);}entry.cards.setColorAt(i,col);});
   for(const mesh of [entry.wood,entry.cards]){mesh.count=list.length;mesh.instanceMatrix.needsUpdate=true;if(mesh.instanceColor)mesh.instanceColor.needsUpdate=true;mesh.computeBoundingSphere();}}
  this.layoutPits();
  // Winter yarn installations are local events. Use the mapped axis of Sinsa
  // Garosu-gil, where the photographed installation was on roadside ginkgos.
  const knits=foliageBare()?this.items.filter(t=>t.pit&&t.species===0&&t.z>=5567&&t.z<=6254
    &&Math.abs(t.x-(4004+(t.z-5567)*.131))<12):[];
  if(!knits.length){if(this.knit)this.knit.count=0;return;}
  if(!this.knit||this.knit.instanceMatrix.count<knits.length){if(this.knit){this.scene.remove(this.knit);this.knit.dispose();}const mat=new T.MeshStandardMaterial({roughness:.95,map:knitTexture()??null});this.knit=new T.InstancedMesh(new T.CylinderGeometry(1,1,1,12,1,true),mat,2**Math.ceil(Math.log2(knits.length)));this.knit.name='tree-knits';this.knit.receiveShadow=true;this.scene.add(this.knit);}
  const tones=['#ffffff','#f3e2c4','#e8f0f6','#f6dede'];knits.forEach((t,i)=>{const r=.11+t.height*.011;q.setFromAxisAngle(UP,0);pos.set(t.x,t.y+1.6,t.z);scale.set(r,1.25,r);this.knit!.setMatrixAt(i,m.compose(pos,q,scale));this.knit!.setColorAt(i,col.set(tones[i%tones.length]));});
  this.knit.count=knits.length;this.knit.instanceMatrix.needsUpdate=true;if(this.knit.instanceColor)this.knit.instanceColor.needsUpdate=true;this.knit.computeBoundingSphere();
 }
 /** Paving builds independently of streamed trees as the camera moves. */
 setPaving(surface:SurfaceHeight){this.paving=surface;this.layoutPits();}
 private layoutPits(){
  let count=0;
  const m=new T.Matrix4(),fallback=(y:number)=>()=>y;
  for(const t of this.items){
   if(!t.pit||!grateMatrix(t.x,t.z,t.pit-1,this.paving??fallback(t.y),m))continue;
   if(!this.pit||count===this.pit.instanceMatrix.count){
    const previous=this.pit,capacity=previous?previous.instanceMatrix.count*2:64;
    const mesh=new T.InstancedMesh(previous?.geometry??new T.PlaneGeometry(TREE_GRATE_WIDTH,TREE_GRATE_WIDTH).rotateX(-Math.PI/2),
     previous?.material??new T.MeshStandardMaterial({color:'#c0bcb4',map:grateTexture()??null,roughness:.87,metalness:.15}),capacity);
    if(previous){mesh.instanceMatrix.array.set(previous.instanceMatrix.array);this.scene.remove(previous);previous.dispose();}
    mesh.name='tree-pits';mesh.receiveShadow=true;this.scene.add(mesh);this.pit=mesh;
   }
   this.pit.setMatrixAt(count++,m);
  }
  if(this.pit){this.pit.count=count;this.pit.instanceMatrix.needsUpdate=true;this.pit.computeBoundingSphere();}
 }

}

let knitMap:T.Texture|undefined;
/** Striped knit: bold bands of red, yellow, blue, green and cream with a stitch texture, as on Seoul's winter tree sweaters. */
function knitTexture(){if(knitMap)return knitMap;if(typeof document==='undefined')return undefined;const c=document.createElement('canvas');c.width=64;c.height=128;const x=c.getContext('2d')!;
 const bands=['#c8333a','#f0c43a','#2f6db3','#3b9a57','#efe6d0','#e0752e','#7a4aa0'];let y=0,k=0;while(y<128){const h=8+(k*7)%14;x.fillStyle=bands[k%bands.length];x.fillRect(0,y,64,h);y+=h;k++;}
 x.fillStyle='rgba(0,0,0,.18)';for(let yy=0;yy<128;yy+=4)for(let xx=(yy/4)%2*4;xx<64;xx+=8)x.fillRect(xx,yy,4,2);
 knitMap=new T.CanvasTexture(c);knitMap.colorSpace=T.SRGBColorSpace;knitMap.wrapS=T.RepeatWrapping;return knitMap;}
