import * as T from 'three';
import {TessellateModifier} from 'three/addons/modifiers/TessellateModifier.js';

type XY=[number,number];
type Point=[number,number,number];
type Add=(g:T.BufferGeometry,m:T.Material)=>void;
const grille:XY[]=[[-.337,.805],[.337,.805],[.398,.785],[.469,.708],[.466,.672],[.359,.473],[.329,.452],[-.329,.452],[-.359,.473],[-.466,.672],[-.469,.708],[-.398,.785]];
const inlet:XY[]=[[.51,.418],[.524,.46],[.65,.56],[.706,.62],[.733,.619],[.793,.449],[.788,.413],[.559,.399]];
const lower:XY[]=[[-.301,.399],[.301,.399],[.369,.343],[.335,.337],[-.335,.337],[-.369,.343]];
const openings=[grille,lower,inlet,inlet.map(([x,y]):XY=>[-x,y]).reverse()];
const profile=[[.30,.079],[.35,.034],[.413,-.004],[.48,.005],[.57,.014],[.68,.001],[.775,.011],[.86,.045],[.9,.063]];
export function frontDepth(x:number,y:number){
 let i=1;while(i<profile.length-1&&y>profile[i][0])i++;
 const [lo,a]=profile[i-1],[hi,b]=profile[i];
 const bow=T.MathUtils.lerp(a,b,T.MathUtils.clamp((y-lo)/(hi-lo),0,1));
 return -2.30+.16*(x/.834)**2+bow*Math.max(0,1-(x/.834)**4);
}
function path(points:XY[]){return points.map(([x,y])=>new T.Vector2(x,y));}
function panel(points:XY[],holes:XY[][],offset:number){
 const shape=new T.Shape(path(points));shape.holes=holes.map(h=>new T.Path(path(h)));
 const base=new T.ShapeGeometry(shape),g=new TessellateModifier(.105,6).modify(base);
 base.dispose();const p=g.attributes.position,n=g.attributes.normal,normal=new T.Vector3();
 for(let i=0;i<p.count;i++){
  const x=p.getX(i),y=p.getY(i);
  p.setZ(i,frontDepth(x,y)+offset);
  normal.set((frontDepth(x+.001,y)-frontDepth(x-.001,y))/.002,(frontDepth(x,y+.001)-frontDepth(x,y-.001))/.002,-1).normalize();
  n.setXYZ(i,normal.x,normal.y,normal.z);
 }
 // ShapeGeometry winds towards +Z. The approaching driver sees the -Z face.
 for(let i=0;i<p.count;i+=3)for(const attr of [p,n]){
  const x=attr.getX(i+1),y=attr.getY(i+1),z=attr.getZ(i+1);
  attr.setXYZ(i+1,attr.getX(i+2),attr.getY(i+2),attr.getZ(i+2));attr.setXYZ(i+2,x,y,z);
 }
 return g;
}
export function sedanNose(ring:Point[]){
 return panel(ring.slice(0,-1).map(([x,y])=>[x,y]),openings,0);
}
function ribbon(rows:Point[][]){
 const g=new T.BufferGeometry(),idx:number[]=[],w=rows[0].length;
 for(let j=1;j<rows.length;j++)for(let i=1;i<w;i++){const a=(j-1)*w+i-1;idx.push(a,a+w,a+1,a+1,a+w,a+w+1);}
 g.setAttribute('position',new T.Float32BufferAttribute(rows.flat(2),3));g.setIndex(idx);g.computeVertexNormals();return g;
}
function centre(outline:XY[]):XY{
 return [outline.reduce((a,p)=>a+p[0],0)/outline.length,outline.reduce((a,p)=>a+p[1],0)/outline.length];
}
function insert(outline:XY[],lip:T.Material,black:T.Material,add:Add){
 const [cx,cy]=centre(outline),closed=[...outline,outline[0]];
 const rows=[[1.005,-.002],[.975,-.006],[.94,.008],[.908,.050]].map(([s,d])=>closed.map(([px,py]):Point=>{
  const x=cx+(px-cx)*s,y=cy+(py-cy)*s;return [x,y,frontDepth(x,y)+d];
 }));
 // Winding follows the viewer-facing outer flange down the intake throat.
 const clockwise=T.ShapeUtils.isClockWise(path(outline));
 if(!clockwise)rows.forEach(row=>row.reverse());
 add(ribbon(rows.slice(0,3)),lip);add(ribbon(rows.slice(2)),black);add(panel(outline,[],.055),black);
}
export function fitSedanFront(add:Add,dark:T.Material,alloy:T.Material,lamp:T.Material){
 const graphite=new T.MeshStandardMaterial({color:'#454a50',metalness:.53,roughness:.37,side:T.DoubleSide});
 const trim=new T.MeshStandardMaterial({color:'#9a9da1',metalness:.72,roughness:.30,side:T.DoubleSide});
 const glass=new T.MeshPhysicalMaterial({color:'#495963',metalness:.30,roughness:.17,clearcoat:1,side:T.DoubleSide});
 for(const o of openings)insert(o,o===grille?trim:graphite,dark,add);
 // Three edges per hexagon, shared with the adjacent cells. Clip the outer
 // cells to the cascading grille rather than drawing a rectangular grid.
 const [cx,cy]=centre(grille),border=grille.map(([x,y]):XY=>[cx+(x-cx)*.936,cy+(y-cy)*.936]);
 function clip(a:XY,b:XY){
  let lo=0,hi=1;
  for(let i=0;i<border.length;i++){
   const p=border[i],q=border[(i+1)%border.length],dx=q[0]-p[0],dy=q[1]-p[1];
   const da=dx*(a[1]-p[1])-dy*(a[0]-p[0]),db=dx*(b[1]-p[1])-dy*(b[0]-p[0]);
   if(da>0&&db>0)return;
   if(da>0)lo=Math.max(lo,da/(da-db));if(db>0)hi=Math.min(hi,da/(da-db));
  }
  if(hi<=lo)return;
  return [lo,hi].map(t=>[T.MathUtils.lerp(a[0],b[0],t),T.MathUtils.lerp(a[1],b[1],t)] as XY);
 }
 const bars:Point[]=[];const indices:number[]=[];
 for(let col=-9;col<=9;col++)for(let row=0;row<12;row++){
  const x=col*.05625,y=.435+row*.041+(Math.abs(col)%2)*.0205;
  const edges:XY[]=[[x+.0375,y],[x+.01875,y+.0205],[x-.01875,y+.0205],[x-.0375,y]];
  for(let j=0;j<3;j++){const pair=clip(edges[j],edges[j+1]);if(!pair)continue;
   const [a,b]=pair,dx=b[0]-a[0],dy=b[1]-a[1],len=Math.hypot(dx,dy);if(len<.001)continue;
   const k=bars.length;
   for(const [px,py] of pair)for(const side of [-1,1]){
    const xx=px-side*dy*.0033/len,yy=py+side*dx*.0033/len;
    bars.push([xx,yy,frontDepth(xx,yy)+.024+side*.0015]);
   }
   indices.push(k,k+1,k+2,k+1,k+3,k+2);
  }
 }
 const mesh=new T.BufferGeometry();mesh.setAttribute('position',new T.Float32BufferAttribute(bars.flat(),3));mesh.setIndex(indices);mesh.computeVertexNormals();add(mesh,graphite);
 function ellipsoid(x:number,y:number,z:number,rx:number,ry:number,rz:number,mat:T.Material){
  add(new T.SphereGeometry(1,16,9).scale(rx,ry,rz).translate(x,y,z),mat);
 }
 for(const side of [-1,1]){
  const stations=[[.42,.770,.026],[.505,.782,.081],[.625,.794,.121],[.744,.797,.132],[.806,.808,.116],[.858,.829,.097,-2.104],[.893,.853,.055,-2.024],[.906,.870,.007,-1.951]];
  const rows=[-.5,-.39,.42,.5].map((h,idx)=>stations.map(([xx,y,height,z]):Point=>{
   const yy=y+height*h;return [xx*side,yy,(z??frontDepth(xx,yy))-(idx===0||idx===3?.005:.017)];
  }));
  if(side<0)rows.forEach(r=>r.reverse());
  add(ribbon(rows),glass);
  add(ribbon([rows[0],rows[1]]),trim);
  // The reflector bowls point out through the swept face of the lens.
  for(const [xx,y,rx,ry] of [[.548,.785,.061,.036],[.689,.799,.062,.051]]){
   const x=xx*side,z=frontDepth(x,y)-.020;
   const slope=(frontDepth(x+.003,y)-frontDepth(x-.003,y))/.006;
   const axis=new T.Vector3(slope,0,-1).normalize();
   const turn=new T.Quaternion().setFromUnitVectors(new T.Vector3(0,0,1),axis);
   const pose=(g:T.BufferGeometry)=>g.applyQuaternion(turn).translate(x,y,z);
   const bowl=new T.LatheGeometry([[.38,0],[.56,.003],[.80,.012],[.96,.016],[1,.013]].map(([a,h])=>new T.Vector2(a,h)),24);
   add(pose(bowl.rotateX(Math.PI/2).scale(rx,ry,1)),trim);
   add(pose(new T.SphereGeometry(1,16,10).scale(rx*.50,ry*.54,.011)),xx>.6?lamp:glass);
   ellipsoid(x+axis.x*.006+side*.008,y+.007,z+axis.z*.009,.010,.005,.004,lamp);
  }
  // A narrow upper reflector and indicator vanes carry the lamp into the wing.
  const edge=stations.slice(1).map(([x,y,h,z]):Point=>[side*x,y+h*.35,(z??frontDepth(x,y+h*.35))-.019]);
  if(side<0)edge.reverse();
  add(ribbon([edge.map(([x,y,z]):Point=>[x,y-.007,z]),edge]),alloy);
  for(let j=0;j<5;j++){
   const x=.747+.014*j,y=.796+.002*j,z=frontDepth(x,y)-.018;
   add(new T.BoxGeometry(.008,.056-j*.006,.011).rotateZ(-side*.38).translate(x*side,y,z),trim);
  }
  for(let j=0;j<4;j++){
   const xx=.597+j*.031,y=.44+j*.034;
   const strip=[-.005,.005].map(h=>[-1,1].map(sign=>{
    const x=side*(xx+sign*(.065-j*.010));return [x,y+h,frontDepth(x,y+h)+.010] as Point;
   }));
   if(side<0)strip.forEach(row=>row.reverse());add(ribbon(strip),lamp);
  }
 }
 const mount=frontDepth(0,.55)-.004;
 add(new T.BoxGeometry(.54,.151,.043).translate(0,.55,mount+.020),dark);
 return mount-.002;
}
