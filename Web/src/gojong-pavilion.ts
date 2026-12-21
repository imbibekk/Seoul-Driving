import * as T from 'three';
import {Batch,type Building} from './city';
import {BODY,ROOF,REMNANT,centre,openRing,terrace,fence,gateZ} from './gojong-layout';
import {masonry} from './materials';

const finish=(color:string,metalness=0)=>new T.MeshStandardMaterial({color,roughness:metalness ? .53 : .84,metalness});

// A four-sided tiled roof with upturned corners. The twelve outer points come
// from the separately mapped eaves, clockwise from the north-west corner.
function pavilionRoof(batch:Batch,perimeter:number[][],slate:T.Material,edge:T.Material,under:T.Material,ochre:T.Material){
 const apex=8.45;
 for(let face=0;face<4;face++){
  const p=Array.from({length:4},(_,i)=>perimeter[(face*3+i)%12]);
  const point=(u:number,t:number)=>{
   const lengths=[0,.25,.75,1],i=u<=.25?0:u<=.75?1:2;
   const v=(u-lengths[i])/(lengths[i+1]-lengths[i]);
   const x=p[i][0]+(p[i+1][0]-p[i][0])*v,z=p[i][1]+(p[i+1][1]-p[i][1])*v;
   const eave=5.65+.72*Math.pow(Math.abs(2*u-1),2.6);
   return new T.Vector3(x*(1-t),eave+(apex-eave)*(.32*t+.68*t*t),z*(1-t));
  };
  const width=44,depth=9,vertices:number[]=[],indices:number[]=[];
  for(let row=0;row<=depth;row++)for(let col=0;col<=width;col++){
   const v=point(col/width,row/depth);vertices.push(v.x,v.y,v.z);
   if(row&&col){const d=row*(width+1)+col,c=d-1,b=d-width-1,a=b-1;indices.push(a,b,c,b,d,c);}
  }
  const g=new T.BufferGeometry();g.setAttribute('position',new T.Float32BufferAttribute(vertices,3));g.setIndex(indices);g.computeVertexNormals();
  batch.add(g,slate);
  for(let c=0;c<width;c++){
   const u=c/width,course=Array.from({length:6},(_,i)=>point(u,i*.18));
   batch.add(new T.TubeGeometry(new T.CatmullRomCurve3(course),7,c===0?.105:.045,5,false),c%4===0?edge:slate);
   const a=point(u,0),b=point((c+1)/width,0);
   const soffit=[a,b,b.clone().multiply(new T.Vector3(.81,1,.81)),a.clone().multiply(new T.Vector3(.81,1,.81))];
   soffit[2].y-=.52;soffit[3].y-=.52;
   const s=new T.BufferGeometry().setFromPoints(soffit);s.setIndex([0,1,2,0,2,3]);s.computeVertexNormals();batch.add(s,under);
   // Rafter tails follow the eave flare and remain visible against the sky.
   if(c%2===0){
    const tip=point((c+.5)/width,0);
    tip.y-=.14;
    const foot=new T.Vector3(tip.x*.62,4.98,tip.z*.62);
    const axis=tip.clone().sub(foot);
    const rafter=new T.CylinderGeometry(.078,.10,axis.length(),8);
    rafter.applyQuaternion(new T.Quaternion().setFromUnitVectors(new T.Vector3(0,1,0),axis.clone().normalize()));
    const mid=tip.clone().add(foot).multiplyScalar(.5);batch.add(rafter.translate(mid.x,mid.y,mid.z),under);
    batch.add(new T.SphereGeometry(.068,8,5).translate(tip.x,tip.y,tip.z),ochre);
   }
   const cap=new T.SphereGeometry(.075,8,5).scale(1,.82,1).translate(a.x,a.y-.025,a.z);batch.add(cap,edge);
  }
 }
}

// Original model after Han Chun-seok's SMG photographs and the heritage record.
// Only the three named map records are replaced. All local coordinates are metres.
export function makeGojongPavilion(buildings:Building[],labels=true){
 const group=new T.Group();group.name='Gojong commemorative pavilion';
 const granite=(color:string)=>typeof document==='undefined'?finish(color):masonry('concrete_wall_006',color,1.4);
 const batch=new Batch(),stone=granite('#c3bdb0'),edgeStone=granite('#d6cfbe'),red=finish('#864535'),iron=finish('#303433',.35);
 const green=finish('#357068'),pine=finish('#274e45'),paint=finish('#cfa874'),slate=finish('#474b4b'),ridge=finish('#62645e');
 slate.side=pine.side=T.DoubleSide;
 const rock=finish('#5b5e59'),dark=finish('#332c29');
 const body=buildings.find(b=>b.id===BODY),roof=buildings.find(b=>b.id===ROOF),remnant=buildings.find(b=>b.id===REMNANT);
 const [cx,cz]=body?centre(body):[0,0];group.position.set(cx,0,cz);
 if(remnant){
  // Mapped historic masonry is just 0.5 m high, with a U-shaped open centre.
  const shape=new T.Shape(remnant.ring.map(([x,z])=>new T.Vector2(x-cx,cz-z)));
  const g=new T.ExtrudeGeometry(shape,{depth:.5,bevelEnabled:false}).rotateX(-Math.PI/2);batch.add(g,stone);
 }
 if(!body){batch.flush(group);return group;}
 const box=(x:number,y:number,z:number,w:number,h:number,d:number,m:T.Material)=>batch.box(x,y,z,w,h,d,m);
 const post=(x:number,y:number,z:number,rt:number,rb:number,h:number,m:T.Material,n=12)=>
  batch.add(new T.CylinderGeometry(rt,rb,h,n).translate(x,y,z),m);
 const ball=(x:number,y:number,z:number,w:number,h:number,d:number,m:T.Material)=>
  batch.add(new T.SphereGeometry(1,10,8).scale(w,h,d).translate(x,y,z),m);
 const four=(along:number,out:number,fn:(x:number,z:number,ew:boolean)=>void)=>{
  for(const side of [-1,1]){fn(along,side*out,true);fn(side*out,along,false);}
 };
 const beam=(along:number,out:number,y:number,length:number,h:number,depth:number,m:T.Material)=>
  four(along,out,(x,z,ew)=>box(x,y,z,ew?length:depth,h,ew?depth:length,m));
 box(0,.375,0,11.35,.75,11.35,stone);box(0,.89,0,terrace*2,.34,terrace*2,edgeStone);
 box(0,1.12,0,8.8,.30,8.8,stone);
 for(let i=0;i<4;i++)box(0,.40+i*.15,6.60-i*.35,2.65,.29,.53,edgeStone);
 const columns=[-3.75,-1.25,1.25,3.75];
 for(const x of columns)for(const z of columns){
  if(Math.abs(x)<3&&Math.abs(z)<3)continue;
  post(x,1.61,z,.31,.37,.69,edgeStone,8);post(x,3.09,z,.235,.28,2.42,red);
 }
 for(const u of [-2.5,0,2.5]){
  beam(u,3.75,2.06,2.32,.13,.14,red);
  for(let n=-5;n<=5;n++)beam(u+n*.196,3.75,1.75,.052,.77,.06,red);
 }
 for(let i=0;i<4;i++)beam(0,3.78+i*.16,4.30+i*.24,7.93+i*.42,.23,.34,i%2?green:red);
 for(let i=-5;i<=5;i++){
  const u=i*.78;
  for(let tier=0;tier<3;tier++){
   beam(u,3.88+tier*.26,4.61+tier*.26,.34+tier*.13,.22,.58+tier*.16,green);
   beam(u,4.15+tier*.32,4.65+tier*.26,.20,.072,.08,tier===1?red:paint);
  }
 }
 box(0,5.06,0,8.5,.22,8.5,pine);
 for(let i=-3;i<=3;i++){
  box(i*1.2,4.90,0,.085,.12,8.22,green);
  box(0,4.88,i*1.2,8.22,.09,.08,green);
 }
 // The roof is wide enough to expose a painted underside from the road.
 const corners=[[-7.6,-7.7],[-7.6,7.7],[7.6,7.7],[7.6,-7.7]];
 const fallback=corners.flatMap(([x,z],i)=>[0,.25,.75].map(t=>[x+(corners[(i+1)%4][0]-x)*t,z+(corners[(i+1)%4][1]-z)*t]));
 let perimeter=fallback;
 if(roof){
  const r=openRing(roof.ring).map(([x,z])=>[x-cx,z-cz]);
  if(r.length===12){
   if(r.reduce((sum,[x,z],i)=>sum+x*r[(i+1)%12][1]-z*r[(i+1)%12][0],0)>0)r.reverse();
   const northwest=r.reduce((best,p,i)=>p[0]+p[1]<r[best][0]+r[best][1]?i:best,0);
   perimeter=r.slice(northwest).concat(r.slice(0,northwest));
  }
 }
 pavilionRoof(batch,perimeter,slate,ridge,pine,paint);
 post(0,8.48,0,.37,.48,.27,rock);ball(0,8.77,0,.29,.31,.29,rock);post(0,9.06,0,.035,.16,.31,ridge);
 // The stele stands on a carved tortoise. Its silhouette shows between the open bays.
 ball(0,1.54,0,1.23,.39,.94,rock);ball(0,1.60,.99,.31,.26,.45,rock);
 box(0,2.87,0,1.15,2.18,.37,rock);ball(0,4.03,0,.76,.25,.35,rock);
 for(const side of [-1,1]){
  box(side*terrace,1.64,0,.18,.17,terrace*2,edgeStone);
  if(side<0)box(0,1.64,-terrace,terrace*2,.17,.18,edgeStone);
  box(side*3.44,1.64,terrace,4.1,.17,.18,edgeStone);
 }
 for(let i=-3;i<=3;i++)four(i*1.7,terrace,(x,z)=>{
  if(Math.abs(x)<1.4&&z>5)return;
  post(x,1.43,z,.15,.21,.8,stone,8);post(x,1.88,z,.08,.22,.20,edgeStone,8);
 });
 // Mansemun is south-facing, with an arched stone head over iron leaves.
 for(const side of [-1,1]){
  box(side*1.6,1.25,gateZ,.48,2.50,.58,edgeStone);
  box(side*2.72,1.10,gateZ,.35,1.72,.44,stone);
  ball(side*1.63,2.58,gateZ,.23,.26,.21,edgeStone);
 }
 const arch=new T.Shape();arch.absarc(0,2.28,1.84,0,Math.PI,false);arch.absarc(0,2.28,1.39,Math.PI,0,true);arch.closePath();
 batch.add(new T.ExtrudeGeometry(arch,{depth:.48,bevelEnabled:false,curveSegments:24}).translate(0,0,gateZ-.24),edgeStone);
 // A narrow raised moulding puts the arch in relief against the court.
 for(const r of [1.45,1.78]){
  const mould=new T.TorusGeometry(r,.037,6,38,Math.PI);
  batch.add(mould.translate(0,2.28,gateZ+.26),stone);
 }
 for(const side of [-1,1])for(let row=0;row<3;row++){
  const curl=new T.TorusGeometry(.126,.016,5,18,Math.PI*1.77);
  batch.add(curl.translate(side*.75,1.65+row*.42,gateZ+.06),iron);
 }
 post(0,4.19,gateZ,.19,.29,.22,stone);ball(0,4.40,gateZ,.18,.20,.15,edgeStone);
 for(let i=-7;i<=7;i++){const x=i*.19,top=2.23+Math.sqrt(Math.max(0,1.35**2-x*x));box(x,(.25+top)/2,gateZ,.032,top-.25,.055,iron);}
 function fenceRun(x1:number,z1:number,x2:number,z2:number){
  const ew=z1===z2,length=Math.hypot(x2-x1,z2-z1),count=Math.ceil(length/.23);
  for(let i=0;i<=count;i++){
   const t=i/count,post=i%8===0||i===count,w=post ? .072 : .026;
   box(x1+(x2-x1)*t,post ? .79 : .88,z1+(z2-z1)*t,w,post?1.58:1.14,w,iron);
  }
  for(const y of [.42,1.30])box((x1+x2)/2,y,(z1+z2)/2,ew?length:.055,.055,ew ? .055 : length,iron);
 }
 for(const side of [-1,1]){fenceRun(side*fence,-fence,side*fence,gateZ);fenceRun(side*1.46,gateZ,side*fence,gateZ);}
 fenceRun(-fence,-fence,fence,-fence);box(0,1.28,gateZ,2.8,.07,.08,iron);
 box(0,4.54,4.67,2.70,.76,.17,dark);
 batch.flush(group);
 if(labels&&typeof document!=='undefined'){
  function panel(word:string,w:number,h:number,x:number,y:number,z:number,fg:string,bg?:string){
   const c=document.createElement('canvas');c.width=512;c.height=112;const ctx=c.getContext('2d')!;
   if(bg){ctx.fillStyle=bg;ctx.fillRect(0,0,512,112);ctx.strokeStyle=fg;ctx.lineWidth=2;ctx.strokeRect(8,7,496,98);}
   ctx.fillStyle=fg;ctx.font='bold 81px serif';ctx.textAlign='center';ctx.fillText(word,256,86);
   const map=new T.CanvasTexture(c);map.colorSpace=T.SRGBColorSpace;
   const m=new T.MeshStandardMaterial({map,roughness:.78,transparent:!bg,alphaTest:bg?0:.28});
   const sign=new T.Mesh(new T.PlaneGeometry(w,h),m);sign.position.set(x,y,z);group.add(sign);
  }
  panel('殿碑念紀',2.58,.62,0,4.54,4.77,'#d6b574','#302b27');
  panel('門歲萬',.89,.27,0,3.87,gateZ+.27,'#78726b');

 }
 return group;
}
