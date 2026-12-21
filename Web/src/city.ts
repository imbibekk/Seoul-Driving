import {gateFrame} from './sungnyemun-layout';
import {buildingWindowPlan,type WindowPlan} from './window-lighting';
import {KYOBO_ID,kyoboEntrance,kyoboApron,kyoboRoadsideLawns,kyoboForecourtHeight} from './kyobo-entrance';
import {boulevardVerge,SEJONG_SIGN_Z} from './boulevard-fixtures';
import {kyoboPlanting} from './kyobo-lawns';
import {buildUijeongbu} from './uijeongbu';
import {buildWoldae} from './woldae';
import {sajikPalaceCurb} from './sajik-junction';
import {makeGojongPavilion} from './gojong-pavilion';
import {isGojongPart,gojongColliders} from './gojong-layout';
import {seoulBus} from './seoul-bus';
import {detailedCar} from './sedan';
import {inSeongsu} from './facade-profile';
import * as T from 'three';
import type {TreeInstance} from './trees';
import {ROOF_ANCHORS} from './anchor-roofs';
import {styleMaterial} from './world-style';
import {groundSeason} from './natural-ground';
import {heritageGround,urbanGround,masonry} from './materials';
import {foliageGeometry,foliageMaterial} from './vegetation';
import {RoundedBoxGeometry} from 'three/addons/geometries/RoundedBoxGeometry.js';
import {mergeGeometries} from 'three/addons/utils/BufferGeometryUtils.js';
import {obstacle, type Obstacle, project} from './simulation';
export type Ring=number[][];
export interface Building{fenceLines?:Ring[];id:number;name:string;en:string;ring:Ring;holes?:Ring[];height:number;heightKnown:boolean;palace:boolean;type:string;
 /** From the national building register (GIS건물통합정보): rc, brick, block, stone, wood, steel. */ structure?:string;/** Completion (사용승인) year. */ year?:number;/** Registered storeys above ground. */ floors?:number}
export interface Road{bridge?:boolean;layer?:number;id:number;name:string;kind:string;width:number;points:Ring;oneway:boolean;/** Registered lanes, both directions (국가표준노드링크). */lanes?:number;/** Registered speed limit, km/h. */maxspeed?:number}
export interface MapData{buildings:Building[];roads:Road[];areas:{id:number;name:string;kind:string;ring:Ring}[];timestamp:string;waterways:{name:string;points:Ring;width:number}[]}
const material=(c:T.ColorRepresentation)=>new T.MeshStandardMaterial({color:c,roughness:.86});
const stone=material('#d1cbb8'), dark=material('#404a46'), roof=material('#303b40'), wood=material('#965148'), teal=material('#426e62'), grass=material('#9cae78'), asphalt=material('#66716c'), line=material('#eee8cf'), soil=material('#c9cbb5'), gold=material('#b89b53'), granite=material('#8f8c84'), plaster=material('#e6e0d2'), timber=material('#5c3d2b'), hanji=material('#ece2c8'), lattice=material('#7a5a43'), parcRed=material('#c8352a');
export class Batch {
 buckets=new Map<T.Material,T.BufferGeometry[]>();
 add(g:T.BufferGeometry,m:T.Material){if(!m.userData.keepUv)g.deleteAttribute('uv');if(g.index)g=g.toNonIndexed();const a=this.buckets.get(m)||[];a.push(g);this.buckets.set(m,a);}
 box(x:number,y:number,z:number,w:number,h:number,d:number,m:T.Material,yaw=0){const g=new T.BoxGeometry(w,h,d);g.rotateY(yaw);g.translate(x,y,z);this.add(g,m);}
 cylinder(x:number,y:number,z:number,r:number,h:number,m:T.Material){const g=new T.CylinderGeometry(r,r,h,8);g.translate(x,y,z);this.add(g,m);}
 flush(group:T.Group){for(const [m,gs] of this.buckets){if(!gs.length)continue;const g=mergeGeometries(gs);const mesh=new T.Mesh(g,m);mesh.castShadow=true;mesh.receiveShadow=true;group.add(mesh);gs.forEach(g=>g.dispose());}this.buckets.clear();}
}
function shape(ring:Ring,holes:Ring[]=[]){const s=new T.Shape(ring.map(p=>new T.Vector2(p[0],-p[1])));s.holes=holes.map(r=>new T.Path(r.map(p=>new T.Vector2(p[0],-p[1]))));return s;}
export function surface(batch:Batch,ring:Ring,y:number,mat:T.Material,holes:Ring[]=[]){if(ring.length<3)return;const g=new T.ShapeGeometry(shape(ring,holes));g.rotateX(-Math.PI/2);g.translate(0,y,0);batch.add(g,mat);}
export function strip(batch:Batch,a:number[],b:number[],width:number,y:number,mat:T.Material,offset=0){const dx=b[0]-a[0],dz=b[1]-a[1],l=Math.hypot(dx,dz);if(l<.05)return;batch.box((a[0]+b[0])/2+dz/l*offset,y,(a[1]+b[1])/2-dx/l*offset,width,.055,l,mat,Math.atan2(dx,dz));}
const seedOf=(b:Building)=>{let seed=0;for(const c of String(b.id))seed=(seed*31+c.charCodeAt(0))>>>0;return seed;};
/** Wall texture family. With register data: brick-built houses and 1980s–2000s villas (often brick-faced over concrete) get brick,
 * steel-framed towers glass; otherwise by mapped use. 0 brick, 1 apartment white, 2 beige tile, 3 grey retail, 4 glass, 5 grey. */
export function buildingStyle(b:Building){const seed=seedOf(b),st=b.structure,y=b.year||0;
 if(b.height<=30&&!['apartments','residential'].includes(b.type)&&inSeongsu(b))return 0;
 if(b.type==='apartments'&&b.height>=25)return 1;
 if(st==='steel'&&b.height>30)return 4;
 if(b.type==='office'||b.height>45)return 4;
 if(st==='brick'||st==='block')return 0;
 if(st==='rc'&&b.height<=18&&['house','apartments','retail'].includes(b.type))return y>=1985&&y<2006?(seed%2?0:2):y>=2006?(seed%2?5:2):(seed%3?2:3);
 // Mid- and high-rise commercial blocks (Teheran-ro, Jongno, Yeouido) are clad in glass, granite or ceramic tile, never
 // residential brick: newer ones mostly glass, 1985–2000 granite/tile/glass, older ones tile and grey render.
 if(b.height>18&&!['apartments','house','detached','residential','terrace'].includes(b.type))return y>=2000?(seed%3?4:5):y>=1985?[5,2,4,3][seed%4]:[2,3,5][seed%3];
 return b.type==='apartments'?1:['house','detached','residential'].includes(b.type)?0:['commercial','retail'].includes(b.type)?3:seed%6;}
/** Per-building wall tint (multiplies the façade texture). Seoul apartment complexes are painted as one scheme — cream, beige, pale grey,
 * salmon, sage or blue-grey — so the tint is seeded by the register's complex name and every block of a complex matches. Older
 * buildings (completion year) read darker and greyer from decades of weathering; new ones are clean. Small per-building variation
 * keeps rows of ordinary buildings from looking cloned. Glass curtain walls are left untinted. */
export function wallTint(b:Building&{complex?:string},style:number):[number,number,number]{
 if(style===4)return [1,1,1];const seed=seedOf(b),y=b.year||0;
 const age=!y?.94:y<1980?.83:y<1995?.89:y<2010?.96:1.01;
 let r=1,g=1,bl=1;
 if(style===1){const key=(b.complex||'').trim();let h=0;for(const c of key||String(b.id))h=(h*33+c.charCodeAt(0))>>>0;
  const pal:[number,number,number][]=[[1,.94,.82],[.97,.88,.74],[.9,.92,.94],[1,.86,.78],[.88,.95,.85],[.84,.9,.98],[1,1,1],[.95,.9,.86]];[r,g,bl]=pal[h%pal.length];}
 const v=.96+((seed>>>3)%9)*.01,warm=y&&y<1990?.02:0;
 return [Math.min(1.05,r*age*v+warm),Math.min(1.05,g*age*v),Math.min(1.05,bl*age*v-warm)];}
/** Hanok: low wood-built (일반목구조) houses and shops. In Seoul's register these are the pre-1970s urban hanok (Ikseon-dong, Jongno,
 * Seongbuk, Donam-dong), old houses registered without a completion year, and the rebuilt hanok of Bukchon and Eunpyeong Hanok Village.
 * Other wooden structures (sheds, kiosks: use 'yes') count only when dated before 1975. */
export function isHanok(b:Building&{roof?:string}){const y=b.year||0;
 // New two-storey hanok (2010s), as built in Eunpyeong Hanok Village (은평한옥마을): wood structure, 8–11 m, built since 2010.
 if(isModernHanok(b))return true;
 if(b.structure!=='wood'||b.height>8||b.ring.length<3)return false;
 // The aerial photo settles it where sampled (scripts/classify_roofs_aerial.py): a dark clay-tile roof is a hanok, a coated or metal roof is not.
 if(b.roof)return b.roof==='tile'&&b.type!=='industrial';
 return ['house','retail'].includes(b.type)||(b.type==='yes'&&y>0&&y<1975);}
/** Roof colour seen from above. Seoul's low-rise flat roofs are mostly coated in green waterproofing urethane, with bare concrete,
 * older dark cement-tile roofs on pre-1990 brick houses, grey slabs on tall blocks and blue-grey metal decks on industrial sheds. */
export function roofColor(b:Building){const r=seedOf(b)%100,y=b.year||0;
 if(b.type==='industrial')return r<60?'#7d8c97':'#a3a7a5';
 if(b.height>24||['office','hotel'].includes(b.type))return r<50?'#a9aba6':'#bdbfba';
 if((b.structure==='brick'||b.structure==='block')&&y&&y<1990&&r<35)return r<20?'#5d6166':'#7a4f45';
 if(['house','apartments','retail','yes'].includes(b.type))return r<58?(r<20?'#5f8d72':r<40?'#6e9b80':'#7fa68c'):r<85?'#a7aaa3':'#8f928d';
 return '#a7aaa3';}
/** One- or two-storey hanok: lime-plaster walls on the real footprint under a curved, dark clay-tile hip roof oriented to the footprint. */
export function isModernHanok(b:Building){return b.structure==='wood'&&b.type==='house'&&(b.year||0)>=2010&&b.height>8&&b.height<=11&&b.ring.length>=3;}
export function hanokHouse(batch:Batch,ring:Ring,holes:Ring[]|undefined,base:number,storeys=1){
 const n=ring.length,cx=ring.reduce((s,p)=>s+p[0],0)/n,cz=ring.reduce((s,p)=>s+p[1],0)/n;let sxx=0,szz=0,sxz=0;for(const p of ring){const dx=p[0]-cx,dz=p[1]-cz;sxx+=dx*dx;szz+=dz*dz;sxz+=dx*dz;}
 const angle=.5*Math.atan2(2*sxz,sxx-szz),ux=Math.cos(angle),uz=Math.sin(angle);let L=0,D=0;for(const p of ring){const dx=p[0]-cx,dz=p[1]-cz;L=Math.max(L,Math.abs(dx*ux+dz*uz));D=Math.max(D,Math.abs(-dx*uz+dz*ux));}
 const wallH=storeys>1?5.6:2.9,s=new T.Shape(ring.map(p=>new T.Vector2(p[0],-p[1])));s.holes=(holes||[]).map(r=>new T.Path(r.map(p=>new T.Vector2(p[0],-p[1]))));
 const wall=new T.ExtrudeGeometry(s,{depth:wallH,bevelEnabled:false});wall.rotateX(-Math.PI/2);wall.translate(0,base,0);batch.add(wall,plaster);
 // Façade along every footprint edge: granite plinth (기단), timber posts and a beam under the eaves, paper-lattice windows (창호) between
 // posts, and one wooden gate (대문) on the longest edge. Capped per house to keep the alleys cheap.
 let area2=0;for(let i=0;i<n;i++){const a=ring[i],b=ring[(i+1)%n];area2+=a[0]*b[1]-b[0]*a[1];}const out=area2>0?-1:1;let longest=0,li=0;for(let i=0;i<n;i++){const a=ring[i],b=ring[(i+1)%n],l=Math.hypot(b[0]-a[0],b[1]-a[1]);if(l>longest){longest=l;li=i;}}
 let budget=26;for(let i=0;i<n&&budget>0;i++){const a=ring[i],b=ring[(i+1)%n],dx=b[0]-a[0],dz=b[1]-a[1],L=Math.hypot(dx,dz);if(L<1.2)continue;const tx=dx/L,tz=dz/L,nx=-tz*out,nz=tx*out,yaw=Math.atan2(-tz,tx);
  const at=(t:number,o:number)=>[a[0]+tx*t+nx*o,a[1]+tz*t+nz*o];let [mx,mz]=at(L/2,.12);
  batch.box(mx,base+.4,mz,L+.3,.8,.36,granite,yaw);[mx,mz]=at(L/2,.08);batch.box(mx,base+wallH-.2,mz,L+.2,.32,.2,timber,yaw);budget-=2;
  const bays=Math.max(1,Math.round(L/2.6)),bay=L/bays,gate=i===li&&L>3?Math.floor(bays/2):-1;
  for(let k=0;k<=bays&&budget>0;k++){const [px,pz]=at(k*bay,.1);batch.box(px,base+.5+(wallH-.7)/2,pz,.22,wallH-.7,.22,timber,yaw);budget--;}
  for(let k=0;k<bays&&budget>0;k++){const [cx2,cz2]=at((k+.5)*bay,.05);if(k===gate){batch.box(cx2,base+.5+1.05,cz2,Math.min(1.8,bay-.4),2.1,.12,timber,yaw);budget--;continue;}
   if((i+k)%3===2)continue;const w=Math.min(1.6,bay-.6);batch.box(cx2,base+1.55,cz2,w,1.0,.06,hanji,yaw);batch.box(cx2,base+1.55,cz2,.07,1.0,.09,lattice,yaw);budget-=2;
   if(storeys>1){batch.box(cx2,base+4.15,cz2,w,1.0,.06,hanji,yaw);batch.box(cx2,base+4.15,cz2,.07,1.0,.09,lattice,yaw);}}
  if(storeys>1){const [bx,bz]=at(L/2,.09);batch.box(bx,base+3.0,bz,L+.2,.26,.2,timber,yaw);}}
 // Hip-and-gable roof (팔작지붕) as in Bukchon photographs: a concave slope that sags between eave and ridge, an eave line that
 // curves up toward each corner (앙곡) with the corners kicked up and out (추녀), dark clay tiles (기와) laid in rows running down
 // the slope, exposed rafter ends under the eaves, and a heavy ridge (용마루) striped with white lime mortar.
 const hw=L+1.0,hd=D+1.0,rise=Math.min(3.4,1.3+D*.34),ridge=Math.max(.6,hw-hd*.9),pos:number[]=[],uvs:number[]=[],SEG=6,TS=[0,.18,.38,.6,.8,1];
 const corners=(w:number,d:number)=>[[-w,-d],[w,-d],[w,d],[-w,d]];
 const ringAt=(t:number)=>{const k=1-t,w=ridge+(hw-ridge)*k,d=hd*k,y=rise*(1-Math.pow(k,1.7)),c=corners(w,d),pts:number[][]=[];
  for(let e=0;e<4;e++){const a=c[e],b=c[(e+1)%4],len=Math.hypot(b[0]-a[0],b[1]-a[1]);for(let j=0;j<SEG;j++){const sj=j/SEG,edge=Math.pow(Math.abs(2*sj-1),2.5),kick=Math.pow(k,3)*(.15+.85*edge);
    const px=a[0]+(b[0]-a[0])*sj,pz=a[1]+(b[1]-a[1])*sj,out=edge*.35*Math.pow(k,3),r=Math.hypot(px,pz)||1;pts.push([px+px/r*out,y+kick*.75,pz+pz/r*out,len*sj,len/SEG]);}}
  return pts;};
 const rings=TS.map(ringAt),N=4*SEG;let slope=0;const vAt=[0];for(let i=1;i<rings.length;i++){slope+=Math.hypot(rings[i][0][1]-rings[i-1][0][1],(hd*(TS[i]-TS[i-1])));vAt.push(slope);}
 for(let i=0;i<rings.length-1;i++)for(let j=0;j<N;j++){const jn=(j+1)%N,a=rings[i][j],b=rings[i][jn],c=rings[i+1][jn],d=rings[i+1][j];const ua=a[3],ub=jn%SEG===0?ua+a[4]:b[3];
  pos.push(a[0],a[1],a[2],c[0],c[1],c[2],b[0],b[1],b[2],a[0],a[1],a[2],d[0],d[1],d[2],c[0],c[1],c[2]);uvs.push(ua,vAt[i],ub,vAt[i+1],ub,vAt[i],ua,vAt[i],ua,vAt[i+1],ub,vAt[i+1]);}
 const roofG=new T.BufferGeometry();roofG.setAttribute('position',new T.Float32BufferAttribute(pos,3));roofG.setAttribute('uv',new T.Float32BufferAttribute(uvs,2));roofG.computeVertexNormals();
 const yaw=Math.atan2(-uz,ux),place=(g:T.BufferGeometry,y=0)=>{g.rotateY(yaw);g.translate(cx,base+wallH+y,cz);return g;};batch.add(place(roofG),giwa());
 // Rafter band (서까래) and fascia under the eave, then the ridge with white mortar stripes and raised ends (망와).
 for(const [w2,d2,along] of [[hw-.35,0,true],[0,hd-.35,false]] as const)for(const sgn of [-1,1]){const g=new T.BoxGeometry(along?2*(hw-.5):.32,.26,along?.32:2*(hd-.5));g.translate(along?0:sgn*w2,.12,along?sgn*(hd-.35):0);batch.add(place(g),timber);}
 batch.add(place(new T.BoxGeometry(2*ridge+.7,.42,.52),rise+.14),dark);
 for(const sgn of [-1,1]){batch.add(place(new T.BoxGeometry(2*ridge+.5,.12,.06).translate(0,0,sgn*.27),rise+.02),plaster);batch.add(place(new T.BoxGeometry(.3,.5,.56).translate(sgn*(ridge+.35),0,0),rise+.36),dark);}
}
const hedgeGreen=material('#3a5530'),hedgeKerb=material('#a9a69c');
/** Apartment blocks in Seoul complexes stand in planting beds (화단): a granite kerb and clipped boxwood/azalea hedges about 2 m
 * out from the wall, broken where paths reach the entrances (photographed in Gangnam and Jamsil complexes). */
/** Planted beds (화단) inside small mapped gardens, as photographed in Seoul apartment grounds and roadside beds: a clipped boxwood
 * (회양목) row along the edge and mounded royal azalea (철쭉) clumps filling the bed, dull olive-brown in winter. Deterministic, capped per tile. */
const boxwood=material('#3b5530'),azalea=material('#5e5b37'),azaleaDark=material('#4a4f2e');
export function shrubBeds(batch:Batch,areas:{kind:string;ring:Ring}[],height:(x:number,z:number)=>number,cap=1400){
 let placed=0;const inside=(x:number,z:number,r:Ring)=>{let c=false;for(let i=0,j=r.length-1;i<r.length;j=i++){const a=r[i],b=r[j];if((a[1]>z)!==(b[1]>z)&&x<(b[0]-a[0])*(z-a[1])/(b[1]-a[1])+a[0])c=!c;}return c;};
 const mound=(x:number,z:number,r:number,hgt:number,m:T.Material,k:number)=>{const g=new T.IcosahedronGeometry(1,1);g.scale(r,hgt,r*(.85+.3*((k*7)%10)/10));g.rotateY(k);g.translate(x,height(x,z)+hgt*.55,z);batch.add(g,m);placed++;};
 for(const area of areas){if(area.kind!=='garden'||area.ring.length<3||placed>=cap)continue;const r=area.ring;let A=0;for(let i=0,j=r.length-1;i<r.length;j=i++)A+=(r[j][0]*r[i][1]-r[i][0]*r[j][1]);A=Math.abs(A)/2;if(A<6||A>3000)continue;
  // Boxwood row: clipped cushions every 0.9 m just inside the edge.
  let cx=0,cz=0;for(const p of r){cx+=p[0]/r.length;cz+=p[1]/r.length;}
  for(let i=0;i<r.length&&placed<cap;i++){const a=r[i],b=r[(i+1)%r.length],L=Math.hypot(b[0]-a[0],b[1]-a[1]);for(let d=.45;d<L;d+=.9){const t=d/L;let x=a[0]+(b[0]-a[0])*t,z=a[1]+(b[1]-a[1])*t;const ix=cx-x,iz=cz-z,il=Math.hypot(ix,iz)||1;x+=ix/il*.5;z+=iz/il*.5;mound(x,z,.55,.42,boxwood,i+d);if(placed>=cap)break;}}
  // Azalea mounds on a jittered 1.7 m grid inside.
  const xs=r.map(p=>p[0]),zs=r.map(p=>p[1]);let k=0;
  for(let x=Math.min(...xs)+1.2;x<Math.max(...xs)-1;x+=1.7)for(let z=Math.min(...zs)+1.2;z<Math.max(...zs)-1;z+=1.7){k++;const h=Math.abs(Math.sin(x*12.99+z*78.23)*43758.5)%1;if(h<.25)continue;const jx=x+(h-.5)*.8,jz=z+((h*7)%1-.5)*.8;if(!inside(jx,jz,r)||placed>=cap)continue;mound(jx,jz,.75+h*.35,.5+h*.25,h<.6?azalea:azaleaDark,k);}}
}
/** Courtyard walls (담장) in hanok lanes, as photographed in Bukchon: where a lane passes a hanok lot without a house wall fronting it,
 * the frontage is a wall about 2 m high: a granite base, white plaster above and a small tiled cap (기와 담장). The map has no wall lines,
 * so walls are inferred: only on narrow lanes, only where a hanok stands within 9 m behind the kerb, and never in front of a house wall. */
const LANES=new Set(['residential','living_street','footway','pedestrian','service','unclassified']);
export function hanokWalls(batch:Batch,hanoks:{ring:Ring}[],roads:{kind:string;width:number;points:number[][]}[],height:(x:number,z:number)=>number,cap=4000){
 if(hanoks.length<8)return 0;const grid=new Map<string,Ring[]>(),C=10,key=(x:number,z:number)=>`${Math.floor(x/C)}_${Math.floor(z/C)}`;
 for(const h of hanoks){const xs=h.ring.map(p=>p[0]),zs=h.ring.map(p=>p[1]);for(let i=Math.floor(Math.min(...xs)/C);i<=Math.floor(Math.max(...xs)/C);i++)for(let j=Math.floor(Math.min(...zs)/C);j<=Math.floor(Math.max(...zs)/C);j++){const k=`${i}_${j}`;(grid.get(k)||grid.set(k,[]).get(k)!).push(h.ring);}}
 const nearest=(x:number,z:number)=>{let best=Infinity;const ci=Math.floor(x/C),cj=Math.floor(z/C);for(let i=ci-1;i<=ci+1;i++)for(let j=cj-1;j<=cj+1;j++)for(const r of grid.get(`${i}_${j}`)||[]){let inside=false;for(let a=0,b=r.length-1;a<r.length;b=a++){const p=r[a],q=r[b];if((p[1]>z)!==(q[1]>z)&&x<(q[0]-p[0])*(z-p[1])/(q[1]-p[1])+p[0])inside=!inside;const dx=q[0]-p[0],dz=q[1]-p[1],t=Math.max(0,Math.min(1,((x-p[0])*dx+(z-p[1])*dz)/(dx*dx+dz*dz||1)));best=Math.min(best,Math.hypot(p[0]+dx*t-x,p[1]+dz*t-z));}if(inside)return 0;}return best;};
 let n=0;
 for(const road of roads){if(!LANES.has(road.kind)||road.width>7||road.points.length<2)continue;
  for(const side of [-1,1]){let run:number[][]=[];
   const flush=()=>{if(run.length>=3&&n<cap){for(let i=1;i<run.length;i++){const a=run[i-1],b=run[i],L=Math.hypot(b[0]-a[0],b[1]-a[1]);if(L<.2)continue;const mx=(a[0]+b[0])/2,mz=(a[1]+b[1])/2,y=height(mx,mz),yaw=-Math.atan2(b[1]-a[1],b[0]-a[0]);
     batch.box(mx,y+.4,mz,L+.02,.8,.42,granite,yaw);batch.box(mx,y+1.4,mz,L+.02,1.2,.32,plaster,yaw);batch.box(mx,y+2.12,mz,L+.04,.24,.62,giwaKey,yaw);batch.box(mx,y+2.3,mz,L+.04,.12,.18,giwaKey,yaw);n++;}}run=[];};
   for(let i=1;i<road.points.length;i++){const a=road.points[i-1],b=road.points[i],L=Math.hypot(b[0]-a[0],b[1]-a[1]);if(L<.1)continue;const ux=(b[0]-a[0])/L,uz=(b[1]-a[1])/L,nx=-uz*side,nz=ux*side,off=road.width/2+.45;
    for(let d=0;d<L;d+=1){const x=a[0]+ux*d+nx*off,z=a[1]+uz*d+nz*off,dist=nearest(x,z);
     // A house wall is right here (< 1.4 m) or nothing hanok-like behind (> 9 m): no wall. A probe a few metres in confirms a lot, not a lane mouth.
     const behind=nearest(x+nx*4,z+nz*4);if(dist>1.4&&dist<9&&behind<6)run.push([x,z]);else flush();}}
   flush();}}
 return n;}
export function hedgeRing(batch:Batch,ring:Ring,base:number){
 const n=ring.length;let area2=0;for(let i=0;i<n;i++){const a=ring[i],b=ring[(i+1)%n];area2+=a[0]*b[1]-b[0]*a[1];}const out=area2>0?-1:1;
 let budget=40;for(let i=0;i<n&&budget>0;i++){const a=ring[i],b=ring[(i+1)%n],dx=b[0]-a[0],dz=b[1]-a[1],L=Math.hypot(dx,dz);if(L<6)continue;const tx=dx/L,tz=dz/L,nx=-tz*out,nz=tx*out,yaw=Math.atan2(-tz,tx);
  let u=1.6,k=0;while(u<L-1.6&&budget>0){const seg=Math.min(L-1.6-u,4+((i*7+k*3)%4));if(seg<1.2)break;const cu=u+seg/2,cx=a[0]+tx*cu+nx*2.1,cz=a[1]+tz*cu+nz*2.1;
   batch.box(cx,base+.12,cz,seg+.3,.24,1.6,hedgeKerb,yaw);{const g=new T.CapsuleGeometry(.5,Math.max(.1,seg-1),3,8);g.rotateZ(Math.PI/2);g.scale(1,.8,1.05);for(let v=0,pa=g.getAttribute('position');v<pa.count;v++){const n=Math.sin(pa.getX(v)*7.1+pa.getY(v)*5.3+pa.getZ(v)*6.7)*.035;pa.setXYZ(v,pa.getX(v)*(1+n*.2),pa.getY(v)+n,pa.getZ(v)*(1+n));}g.computeVertexNormals();g.rotateY(yaw);g.translate(cx,base+.62,cz);batch.add(g,hedgeGreen);}budget-=2;u+=seg+(k%3===1?2.4:.35);k++;}}
}
/** Dongdaemun Design Plaza (Zaha Hadid, 2014): a windowless, curving shell of silver aluminium panels with a planted roof.
 * Built from the real footprint as a rounded extrusion; the key colour is swapped for a metallic panel material on the main thread. */
export const DDP_IDS=new Set(['r10647068-0']),DDP_KEY=0xb8bdc1;
const ddpShell=material('#b8bdc1'),ddpRoof=material('#71865a');
export function ddpBuilding(batch:Batch,ring:Ring,holes:Ring[]|undefined,base:number,h:number){
 const shape=new T.Shape(ring.map(p=>new T.Vector2(p[0],-p[1])));shape.holes=(holes||[]).map(r=>new T.Path(r.map(p=>new T.Vector2(p[0],-p[1]))));
 const bevel=Math.min(7,h*.35),body=new T.ExtrudeGeometry(shape,{depth:Math.max(1,h-bevel*2),bevelEnabled:true,bevelSize:bevel*.9,bevelThickness:bevel,bevelOffset:-bevel*.9,bevelSegments:6,curveSegments:4});
 body.rotateX(-Math.PI/2);body.translate(0,base+bevel,0);batch.add(body,ddpShell);
 const roof=new T.ShapeGeometry(shape);roof.rotateX(-Math.PI/2);roof.scale(1,1,1);roof.translate(0,base+h+.05,0);
 // Shrink the planted roof towards the centroid so the curved metal edge shows around it.
 const n=ring.length,cx=ring.reduce((a,p)=>a+p[0],0)/n,cz=ring.reduce((a,p)=>a+p[1],0)/n,pa=roof.getAttribute('position');for(let i=0;i<pa.count;i++)pa.setXYZ(i,cx+(pa.getX(i)-cx)*.88,pa.getY(i),cz+(pa.getZ(i)-cz)*.88);batch.add(roof,ddpRoof);}
/** Elevated stations (Line 2 at Konkuk Univ., Line 4 on Sanggye-ro) are mapped as a 9.9 m station footprint straddling the road.
 * In photographs the platforms ride on a concrete deck over the traffic, carried on piers, with glazed platform screens. */
const MAIN_ROADS=new Set(['trunk','primary','secondary','tertiary']);
function inRing(x:number,z:number,ring:Ring){let c=false;for(let i=0,j=ring.length-1;i<ring.length;j=i++){const a=ring[i],b=ring[j];if((a[1]>z)!==(b[1]>z)&&x<(b[0]-a[0])*(z-a[1])/(b[1]-a[1])+a[0])c=!c;}return c;}
export function isElevatedStation(b:Building,roads:Road[]){return b.type==='train_station'&&b.height<=12&&((b as Building&{overpass?:boolean}).overpass||roads.some(r=>MAIN_ROADS.has(r.kind)&&r.points.some(p=>inRing(p[0],p[1],b.ring))));}
const stationDeck=material('#b9bab5'),stationGlass=material('#5f7680'),stationPier=material('#a9aaa5');
export function elevatedStation(batch:Batch,ring:Ring,base:number,h:number){
 const bottom=6.3,s=new T.Shape(ring.map(p=>new T.Vector2(p[0],-p[1])));
 const deck=new T.ExtrudeGeometry(s,{depth:1.4,bevelEnabled:false});deck.rotateX(-Math.PI/2);deck.translate(0,base+bottom,0);batch.add(deck,stationDeck);
 const screen=new T.ExtrudeGeometry(s,{depth:Math.max(1,h-bottom-1.6),bevelEnabled:false});screen.rotateX(-Math.PI/2);screen.translate(0,base+bottom+1.4,0);batch.add(screen,stationGlass);
 const roof=new T.ExtrudeGeometry(s,{depth:.25,bevelEnabled:false});roof.rotateX(-Math.PI/2);roof.translate(0,base+h-.25,0);batch.add(roof,stationDeck);
 // Piers at the footprint corners (on the pavements either side of the carriageway).
 for(const p of ring)batch.box(p[0],base+bottom/2,p[1],1.1,bottom,1.1,stationPier,0);}
let giwaMaterial:T.Material|undefined;
/** Tile workers ship materials as plain colours; this key colour marks hanok tile roofs so the main thread can swap in the textured material. */
export const GIWA_KEY=0x2c3337;
const giwaKey=material('#2c3337');giwaKey.userData.keepUv=true;
/** Clay roof tiles: rows of convex cover tiles (수키와) over concave pan tiles (암키와), 4 rows per metre, overlap lines every 25 cm. UV in metres. */
export function giwa(){if(giwaMaterial)return giwaMaterial;if(typeof document==='undefined')return giwaMaterial=giwaKey;
 const c=document.createElement('canvas');c.width=c.height=256;const x=c.getContext('2d')!;x.fillStyle='#2b3134';x.fillRect(0,0,256,256);
 for(let i=0;i<4;i++){const u=i*64;const g=x.createLinearGradient(u,0,u+64,0);g.addColorStop(0,'#1f2427');g.addColorStop(.5,'#363d40');g.addColorStop(1,'#1f2427');x.fillStyle=g;x.fillRect(u,0,64,256);
  const cv=x.createLinearGradient(u+44,0,u+64,0);cv.addColorStop(0,'#2a3033');cv.addColorStop(.45,'#6a7377');cv.addColorStop(1,'#262c2f');x.fillStyle=cv;x.fillRect(u+44,0,20,256);
  x.fillStyle='#121517';x.fillRect(u+41,0,3,256);for(let y=0;y<256;y+=64){x.fillStyle='rgba(10,12,14,.35)';x.fillRect(u,y,44,2);x.fillStyle='rgba(10,12,14,.6)';x.fillRect(u+44,y+30,20,3);}}
 for(let n=0;n<900;n++){x.fillStyle=`rgba(${n%3?255:0},${n%3?255:0},${n%3?255:0},.04)`;x.fillRect(Math.random()*256,Math.random()*256,2,2);}
 const t=new T.CanvasTexture(c);t.wrapS=t.wrapT=T.RepeatWrapping;t.colorSpace=T.SRGBColorSpace;t.anisotropy=8;
 giwaMaterial=new T.MeshStandardMaterial({map:t,roughness:.78,side:T.DoubleSide});giwaMaterial.userData.sharedPalace=true;giwaMaterial.userData.keepUv=true;return giwaMaterial;}
export function facadeTexture(i:number){const c=document.createElement('canvas');c.width=c.height=256;const ctx=c.getContext('2d')!;const colors=['#a8735e','#deded6','#c8c0aa','#a8acaa','#72929a','#b6bec0'];ctx.fillStyle=colors[i%6];ctx.fillRect(0,0,256,256);
 if(i===1){// Korean apartment slab: each unit shows one wide expanded-balcony window (sliding frames), a white floor slab and a glass railing.
  ctx.fillStyle='#e4e3dc';ctx.fillRect(0,0,256,256);ctx.fillStyle='#cfcec6';ctx.fillRect(0,0,256,30);ctx.fillRect(0,196,256,4);
  const g=ctx.createLinearGradient(0,41,0,179);g.addColorStop(0,'#5d6f76');g.addColorStop(.55,'#2f3f45');g.addColorStop(1,'#46565a');ctx.fillStyle=g;ctx.fillRect(13,41,230,138);
  ctx.fillStyle='#d9dad3';for(const x of [13,70,128,185,240])ctx.fillRect(x,41,4,138);ctx.fillRect(13,41,231,5);ctx.fillRect(13,104,231,3);
  ctx.fillStyle='#b9c4c6aa';ctx.fillRect(13,140,231,39);ctx.fillStyle='#f0f0ea';ctx.fillRect(13,138,231,4);ctx.fillRect(13,176,231,4);
  ctx.fillStyle='#bdbdb6';ctx.fillRect(210,200,30,22);ctx.fillStyle='#8f908a';for(let y=203;y<221;y+=4)ctx.fillRect(212,y,26,2);}
 else if(i===4){ctx.fillStyle='#536572';ctx.fillRect(0,0,256,256);for(let x=0;x<256;x+=64){ctx.fillStyle=x%128===0?'#61737e':'#596d79';ctx.fillRect(x+2,2,60,212);ctx.fillStyle='#35444f';ctx.fillRect(x+2,215,60,38);ctx.fillStyle='#829098';ctx.fillRect(x,0,2,256);}ctx.fillStyle='#879299';ctx.fillRect(0,253,256,3);}

 else {if(i===0||i===3){ctx.strokeStyle='#7a777035';ctx.lineWidth=2;for(let y=0;y<256;y+=16){ctx.beginPath();ctx.moveTo(0,y);ctx.lineTo(256,y);ctx.stroke();for(let x=(y%32?16:0);x<256;x+=32){ctx.beginPath();ctx.moveTo(x,y);ctx.lineTo(x,y+16);ctx.stroke();}}}for(const x of [28,145]){ctx.fillStyle='#444d4b';ctx.fillRect(x-4,34,88,157);const g=ctx.createLinearGradient(x,35,x+80,190);g.addColorStop(0,'#617e85');g.addColorStop(.6,'#304951');g.addColorStop(1,'#526865');ctx.fillStyle=g;ctx.fillRect(x,38,80,148);ctx.fillStyle='#c0c7bf';ctx.fillRect(x+39,38,3,148);ctx.fillRect(x,114,80,3);ctx.fillStyle='#00000022';ctx.fillRect(x+2,40,75,5);if(i===1){ctx.fillStyle='#c9cdc4';ctx.fillRect(x-12,158,105,32);ctx.strokeStyle='#75857c';for(let n=x-8;n<x+90;n+=10){ctx.beginPath();ctx.moveTo(n,160);ctx.lineTo(n,190);ctx.stroke();}}}ctx.fillStyle='#e3e1d5';ctx.fillRect(22,194,215,7);ctx.fillStyle='#00000018';ctx.fillRect(0,245,256,11);}
 const t=new T.CanvasTexture(c);t.wrapS=t.wrapT=T.RepeatWrapping;t.colorSpace=T.SRGBColorSpace;t.anisotropy=4;return styleMaterial(new T.MeshStandardMaterial({map:t,roughness:i===4?.36:.9,metalness:i===4?.35:0,side:T.DoubleSide}),{facade:true,facadeStyle:i});}
/** floors: registered storey count when known, so window rows match the real building. */
/** blankEnds: apartment slabs keep their short end walls (측벽) windowless, as in Seoul complexes. */
export function facadeGeometry(ring:Ring,h:number,storeys=0,blankEnds=false,plan:WindowPlan=[1,.3,1/3.4]){const pos:number[]=[],uv:number[]=[];const longest=Math.max(...ring.map((a,i)=>Math.hypot(a[0]-ring[(i+1)%ring.length][0],a[1]-ring[(i+1)%ring.length][1])));for(let i=0;i<ring.length;i++){const a=ring[i],b=ring[(i+1)%ring.length],w=Math.hypot(a[0]-b[0],a[1]-b[1]);pos.push(a[0],.3,a[1],b[0],.3,b[1],b[0],h,b[1],a[0],.3,a[1],b[0],h,b[1],a[0],h,a[1]);const bays=blankEnds&&w<longest*.5&&w<24?0:Math.max(1,Math.round(w/5.4)),floors=storeys>0&&h/storeys>=2.4&&h/storeys<=6?storeys:Math.max(1,Math.round(h/3.4));uv.push(0,0,bays,0,bays,floors,0,0,bays,floors,0,floors);}const g=new T.BufferGeometry();g.setAttribute('position',new T.Float32BufferAttribute(pos,3));g.setAttribute('uv',new T.Float32BufferAttribute(uv,2));g.setAttribute('windowPlan',new T.Float32BufferAttribute(pos.map((_,j)=>plan[j%3]),3));g.computeVertexNormals();return g;}
function roofGeometry(w:number,d:number,h:number){const positions:number[]=[];const xs=24,zs=16;function p(i:number,j:number){const u=i/xs*2-1,v=j/zs*2-1;return [u*w/2,h*Math.pow(1-Math.max(Math.abs(v),Math.max(0,(Math.abs(u)-.62)/.38)),1.65)+.55*Math.pow(Math.abs(u)*Math.abs(v),6),v*d/2];}for(let i=0;i<xs;i++)for(let j=0;j<zs;j++){const a=p(i,j),b=p(i+1,j),c=p(i+1,j+1),d=p(i,j+1);positions.push(...a,...c,...b,...a,...d,...c);}const g=new T.BufferGeometry();g.setAttribute('position',new T.Float32BufferAttribute(positions,3));g.computeVertexNormals();return g;}
export function hanok(batch:Batch,x:number,z:number,w:number,d:number,h:number,double=false,base=0){batch.box(x,base+h*.45,z,w*.8,h*.9,d*.72,wood);batch.box(x,base+.6,z,w,1.2,d,stone);for(let j=0;j<2;j++){const yy=base+h+(j?h*.52:0),ww=j?w*.78:w*1.12,dd=j?d*.75:d*1.12;if(j&&!double)break;const g=roofGeometry(ww,dd,3.4);g.translate(x,yy,z);batch.add(g,roof);batch.box(x,yy-.4,z,ww,.8,dd,teal);batch.box(x,yy-.88,z,ww*.98,.18,dd*.98,wood);
 for(const side of [-1,1]){for(let tx=-ww*.45;tx<ww*.46;tx+=1.2){batch.box(x+tx,yy-.58,z+side*dd*.48,.45,.42,.65,wood);batch.box(x+tx,yy-.32,z+side*dd*.49,.65,.16,.7,stone);}for(let tx=-ww*.46;tx<ww*.47;tx+=Math.max(.65,ww/90)){const u=tx/(ww/2),points=Array.from({length:9},(_,i)=>{const v=side*i/8,t=Math.max(Math.abs(v),Math.max(0,(Math.abs(u)-.62)/.38));return new T.Vector3(x+tx,yy+3.4*Math.pow(1-t,1.65)+.55*Math.pow(Math.abs(u)*Math.abs(v),6)+.045,z+v*dd/2);});batch.add(new T.TubeGeometry(new T.CatmullRomCurve3(points),8,.045,4,false),roof);}}
batch.box(x,yy+3.5,z,ww*.58,.5,.7,dark);if(j===0&&double)batch.box(x,yy+2,z,w*.66,4,d*.5,wood);for(let col=-3;col<=3;col++){batch.cylinder(x+col*w*.11,yy-2,z+dd*.34,.32,4,wood);batch.box(x+col*w*.11,yy-1,z+dd*.35,w*.08,2.2,.3,teal);}}
}
// Five bays along the street and two across. Width and depth follow the mapped
// lower roof. Vertical dimensions and painted details are reconstructed from photographs.
function sungnyemunPavilion(batch:Batch,base:number){
 const x=.82,z=-1.28;
 for(const upper of [false,true]){
  const w=upper?24.4:30.04,d=upper?12.8:16.61;
  const eave=base+(upper?8.0:3.9),rise=upper?3.15:2.8;
  const deck=base+(upper?3.95:0);
  const span=w*.81,aisle=d*.68;
  batch.box(x,deck+.10,z,span+.75,.2,aisle+.85,upper?wood:granite);
  for(let bay=0;bay<=5;bay++){
   const cx=x+span*(bay/5-.5);
   for(const side of [-1,0,1]){
    const cz=z+side*aisle/2;
    batch.cylinder(cx,(deck+eave)/2,cz,upper?.22:.27,eave-deck,wood);
    batch.box(cx,eave-.75,cz,.78,.24,.76,teal);
    batch.box(cx,eave-.48,cz,1.12,.24,1.25,wood);
    batch.box(cx,eave-.25,cz,1.58,.23,1.5,teal);
   }
  }
  for(const side of [-1,1]){
   batch.box(x,eave-.72,z+side*aisle/2,span+.6,.27,.32,teal);
   if(upper){
    // The upper storey's shutters sit behind the colonnade.
    for(let bay=0;bay<5;bay++){
     const cx=x+span*((bay+.5)/5-.5),cz=z+side*aisle*.39;
     batch.box(cx,deck+1.38,cz,span/5-.25,2.48,.14,timber);
     for(let slat=-2;slat<=2;slat++)batch.box(cx+slat*span/32,deck+1.38,cz+side*.09,.07,2.4,.06,teal);
    }
   }
  }
  const tileY=(u:number,v:number)=>eave+rise*Math.pow(1-Math.max(Math.abs(v),Math.max(0,(Math.abs(u)-.62)/.38)),1.65)+.55*Math.pow(Math.abs(u*v),6);
  const shell=roofGeometry(w,d,rise);shell.translate(x,eave,z);batch.add(shell,roof);
  // At driver height the underside fills most of each eave. Give it a dark
  // painted soffit with a reversed winding, slightly below the terracotta tiles.
  const soffit=shell.clone(),points=soffit.getAttribute('position');
  for(let i=0;i<points.count;i+=3){
   const px=points.getX(i),py=points.getY(i),pz=points.getZ(i);
   points.setXYZ(i,points.getX(i+1),points.getY(i+1),points.getZ(i+1));
   points.setXYZ(i+1,px,py,pz);
  }
  soffit.translate(0,-.13,0);soffit.computeVertexNormals();batch.add(soffit,dark);
  for(const side of [-1,1]){
   const points=Array.from({length:17},(_,i)=>{const u=i/8-1;return new T.Vector3(x+u*w/2,tileY(u,side),z+side*d/2);});
   batch.add(new T.TubeGeometry(new T.CatmullRomCurve3(points),16,.14,5,false),dark);
   // Rolled tile ends make the curved eave legible from street level.
   for(let i=1;i<Math.floor(w/.48);i++){
    const u=2*i/Math.floor(w/.48)-1;
    const row=Array.from({length:7},(_,j)=>{const v=side*j/6;return new T.Vector3(x+u*w/2,tileY(u,v)+.04,z+v*d/2);});
    batch.add(new T.TubeGeometry(new T.CatmullRomCurve3(row),6,.058,4,false),dark);
   }
  }
  batch.box(x,eave+rise+.13,z,w*.62,.28,.46,dark);
 }
}

/** Seoul's fortress gates (Sungnyemun, Heunginjimun, Changuimun, Hyehwamun): a granite embankment pierced by an arched passage,
 * a timber pavilion on top (two-tier roof on the great gates), oriented along the mapped footprint's principal axis. */
export function cityGate(batch:Batch,ring:Ring,base:number,retainLocal=false){
 const n=ring.length,cx=ring.reduce((s,p)=>s+p[0],0)/n,cz=ring.reduce((s,p)=>s+p[1],0)/n;let sxx=0,szz=0,sxz=0;for(const p of ring){const dx=p[0]-cx,dz=p[1]-cz;sxx+=dx*dx;szz+=dz*dz;sxz+=dx*dz;}
 const angle=.5*Math.atan2(2*sxz,sxx-szz),ux=Math.cos(angle),uz=Math.sin(angle);let L=0,D=0;for(const p of ring){const dx=p[0]-cx,dz=p[1]-cz;L=Math.max(L,Math.abs(dx*ux+dz*uz));D=Math.max(D,Math.abs(-dx*uz+dz*ux));}
 L*=2;D*=2;const great=L>24,wallL=retainLocal?gateFrame.width:L*.92,wallD=retainLocal?gateFrame.depth:Math.min(D*.8,great?15:10),wallH=great?7.5:5.5,archW=great?5:3.6;
 const local=new Batch();const s=new T.Shape();s.moveTo(-wallL/2,0);s.lineTo(-archW/2,0);s.lineTo(-archW/2,wallH*.5);s.absarc(0,wallH*.5,archW/2,Math.PI,0,true);s.lineTo(archW/2,0);s.lineTo(wallL/2,0);s.lineTo(wallL/2*.97,wallH);s.lineTo(-wallL/2*.97,wallH);s.closePath();
 const wall=new T.ExtrudeGeometry(s,{depth:wallD,bevelEnabled:false});wall.translate(0,0,-wallD/2);local.add(wall,granite);local.box(0,wallH+.35,0,wallL*.99,.7,wallD*.99,granite);
 if(retainLocal){
  sungnyemunPavilion(local,wallH+.7);
  for(const side of [-1,1])for(let i=-7;i<=7;i++)local.box(i*2.12,wallH+.98,side*(wallD/2-.43),1.76,.57,.52,granite);
 }else hanok(local,0,0,wallL*(great?.62:.7),wallD*.62,great?5.2:4,great,wallH+.7);
 const yaw=retainLocal?gateFrame.yaw:Math.atan2(-uz,ux);for(const [m,gs] of local.buckets)for(const g of gs){if(retainLocal)g.setAttribute('gateLocal',g.getAttribute('position').clone());g.rotateY(yaw);g.translate(retainLocal?gateFrame.x:cx,base,retainLocal?gateFrame.z:cz);batch.add(g,m);}
}
/** Parc.1 (Yeouido): the two towers' signature red steel mega-frame — full-height corner columns tied by red outrigger bands. */
export const PARC1_TOWERS=new Set(['w874639189-0','w874639190-0']);
export function parcOneFrame(batch:Batch,ring:Ring,base:number,h:number){
 const n=ring.length,cx=ring.reduce((s,p)=>s+p[0],0)/n,cz=ring.reduce((s,p)=>s+p[1],0)/n;let sxx=0,szz=0,sxz=0;for(const p of ring){const dx=p[0]-cx,dz=p[1]-cz;sxx+=dx*dx;szz+=dz*dz;sxz+=dx*dz;}
 const angle=.5*Math.atan2(2*sxz,sxx-szz),ux=Math.cos(angle),uz=Math.sin(angle);let L=0,D=0;for(const p of ring){const dx=p[0]-cx,dz=p[1]-cz;L=Math.max(L,Math.abs(dx*ux+dz*uz));D=Math.max(D,Math.abs(-dx*uz+dz*ux));}
 const yaw=Math.atan2(-uz,ux),at=(a:number,b:number)=>[cx+ux*a-uz*b,cz+uz*a+ux*b],c=2.4;
 for(const [a,b] of [[L,D],[-L,D],[L,-D],[-L,-D]]){const [x,z]=at(a+Math.sign(a)*.6,b+Math.sign(b)*.6);batch.box(x,base+h/2,z,c,h,c,parcRed,yaw);}
 for(const t of [.25,.5,.75,.995])for(const side of [-1,1]){const [x,z]=at(0,side*(D+.6));batch.box(x,base+h*t,z,2*L+2.4,3.2,1.2,parcRed,yaw);const [x2,z2]=at(side*(L+.6),0);batch.box(x2,base+h*t,z2,1.2,3.2,2*D+2.4,parcRed,yaw);}
}
function labelMesh(text:string,w:number,h:number,bg:string,fg:string){const c=document.createElement('canvas');c.width=512;c.height=128;const ctx=c.getContext('2d')!;ctx.fillStyle=bg;ctx.fillRect(0,0,512,128);ctx.fillStyle=fg;ctx.font='bold 62px sans-serif';ctx.textAlign='center';ctx.textBaseline='middle';ctx.fillText(text,256,68,474);const tex=new T.CanvasTexture(c);tex.colorSpace=T.SRGBColorSpace;return new T.Mesh(new T.PlaneGeometry(w,h),new T.MeshBasicMaterial({map:tex,side:T.DoubleSide}));}
export const landmarkPoints=[{name:'GWANGHWAMUN · 광화문',...project(37.575944,126.976815),height:27},{name:'KING SEJONG · 세종대왕',...project(37.5729184,126.9769125),height:10},{name:'SEJONG CENTER · 세종문화회관',...project(37.57249,126.975427),height:24},{name:'YI SUN-SIN · 이순신',...project(37.5709682,126.9769505),height:20}];
export const sejongPlaza=[[-56,-124.6],[-46,-121.6],[-35.75,-118.6],[-26.25,-116.35],[-17.75,-114.55],[-13,-112.15],[-8.9,-107.25],[-6.4,-101.4],[-5.9,-96],[-5.45,-57.5],[1,370],[-8,401],[-29,398],[-29,207],[-56,201]];
export function makeCity(data:MapData){const stone=masonry('concrete_wall_006','#d1cbb8',2.4);const group=new T.Group(),batch=new Batch(),colliders:Obstacle[]=[],facades=Array.from({length:6},(_,i)=>facadeTexture(i)),walls:T.BufferGeometry[][]=facades.map(()=>[]);const ground=new T.Mesh(new T.PlaneGeometry(1400,1800),material('#b8c4ae'));ground.rotation.x=-Math.PI/2;ground.position.y=-.2;ground.receiveShadow=true;group.add(ground);
 // Rasterize mapped road ribbons into one surface: shared junctions have no coplanar seams.
 const mapCanvas=document.createElement('canvas');const mapResolution=matchMedia('(pointer:coarse)').matches?2048:4096;mapCanvas.width=mapCanvas.height=mapResolution;const c=mapCanvas.getContext('2d')!;
 c.fillStyle='#b4b5ad';c.fillRect(0,0,mapResolution,mapResolution);c.setTransform(mapResolution/1400,0,0,mapResolution/1800,mapResolution/2,mapResolution/2);
 function polygon(r:Ring,color:string){c.fillStyle=color;c.beginPath();r.forEach((p,i)=>i?c.lineTo(p[0],p[1]):c.moveTo(p[0],p[1]));c.closePath();c.fill();}
 polygon(kyoboApron,'#c9c4ae');
 for(const a of data.areas){if(kyoboRoadsideLawns.has(a.id))continue;if(['grass','garden','park','forest','recreation_ground'].includes(a.kind))polygon(a.ring,'#899d67');else if(a.kind==='water')polygon(a.ring,'#63968d');else if(a.kind==='pedestrian')polygon(a.ring,'#c9c4ae');}
 const paths=data.roads.filter(r=>['footway','path','pedestrian','cycleway'].includes(r.kind)),roads=data.roads.filter(r=>!paths.includes(r));
 function stroke(r:Road,width:number,color:string,dash:number[]=[]){c.strokeStyle=color;c.lineWidth=width;c.lineJoin='round';c.lineCap='round';c.setLineDash(dash);c.beginPath();r.points.forEach((p,i)=>i?c.lineTo(p[0],p[1]):c.moveTo(p[0],p[1]));c.stroke();c.setLineDash([]);}
 for(const r of data.waterways||[]){stroke({...r,id:0,kind:'water',oneway:false},r.width+5,'#8f9b8d');stroke({...r,id:0,kind:'water',oneway:false},r.width,'#518d87');}
 paths.forEach(r=>stroke(r,r.width,'#d0cbb7'));roads.forEach(r=>stroke(r,r.width+3,'#a8aaa8'));roads.forEach(r=>stroke(r,r.width,'#5c6764'));
 for(const r of roads){if(r.width<8)continue;for(let i=1;i<r.points.length;i++){const a=r.points[i-1],b=r.points[i],dx=b[0]-a[0],dz=b[1]-a[1],l=Math.hypot(dx,dz);if(l<.1)continue;for(let off=-r.width/2+3.2;off<r.width/2-1;off+=3.2){const points=[[a[0]+dz/l*off,a[1]-dx/l*off],[b[0]+dz/l*off,b[1]-dx/l*off]];stroke({...r,points},.15,'#dddcc4',[4,6]);}}}
 const mapTex=new T.CanvasTexture(mapCanvas);mapTex.colorSpace=T.SRGBColorSpace;mapTex.anisotropy=8;const roadMap=new T.Mesh(new T.PlaneGeometry(1400,1800),urbanGround(mapTex));roadMap.rotation.x=-Math.PI/2;roadMap.position.y=.1;roadMap.receiveShadow=true;group.add(roadMap); // Terrain-following streamed tiles own all asphalt and lane paint.
 // Contemporary plaza: broad pedestrian space west of Sejong-daero.
 const plaza=sejongPlaza;// Light granite, as in photographs; the concrete-slab texture rendered dark as asphalt with parking-like joints.
 surface(batch,plaza,.26,material('#d6d0bb'));for(let i=0;i<plaza.length;i++)strip(batch,plaza[i],plaza[(i+1)%plaza.length],.35,.38,stone);
 // Large granite slabs with fine, low-contrast joints (bold 8 m lines read as parking bays in the photo comparison).
 const paving=material('#c8c2ad');for(let z=-100;z<390;z+=4)strip(batch,[z<200?-54:-27,z],[z< -55?-6:-3,z],.05,.28,paving);for(let x=-52;x<-3;x+=4)strip(batch,[x,x> -10?-96:-110],[x,x< -29?200:390],.05,.28,paving);
 // Waterway, planted islands and paths run down the west edge of the square.
 for(let z=-60;z<375;z+=58){const x=z<190?-48:-25;batch.box(x,.4,z,9,.4,32,grass);batch.box(x-5,.4,z,1,.3,32,teal);batch.box(x,.7,z+17,7,.7,1.2,stone);}
 // Crossings align to the main boulevard at real junctions.
 // Crosswalks are emitted from mapped crossing nodes by StreetDetails.
 // Landmark terrace and palace courtyards.
 const courtSand=heritageGround('coast_sand_05','#cbb391');
 const courtTurf=heritageGround('grass_ground',groundSeason.grass.value.clone().lerp(new T.Color('#a4a270'),.38));
 // Keep the two curbside Kyobo lawns sharp at walking distance. The
 // underlying street raster filters adjacent paving into a green halo.
 const lawnRings=data.areas.filter(a=>kyoboRoadsideLawns.has(a.id)).map(a=>a.ring);
 const planting=lawnRings.length?kyoboPlanting(lawnRings):undefined;
 if(planting)for(const ring of lawnRings)surface(batch,ring,roadMap.position.y+.023,planting.material);
 surface(batch,[[-62.5,-215],[67,-215],...sajikPalaceCurb.slice().reverse()],.27,courtSand);
 surface(batch,[[8,-203],[51,-203],[51,-188],[39,-179],[27,-169],[15,-160],[8,-157]],.28,courtTurf);
 surface(batch,[[-61,-202],[-42,-202],[-42,-157],[-51,-160],[-61,-165]],.28,courtTurf);
 buildWoldae(batch,courtSand);buildUijeongbu(batch,courtSand,courtTurf);
 surface(batch,[[-185,-690],[190,-690],[190,-230],[-185,-230]],.07,material('#c8bfa5'));
 colliders.push(...gojongColliders(data.buildings));
 for(const b of data.buildings){const ring=b.ring,cx=ring.reduce((s,p)=>s+p[0],0)/ring.length,cz=ring.reduce((s,p)=>s+p[1],0)/ring.length;if(ring.length<3)continue;
  if(isGojongPart(b.id))continue;
  if(b.type!=='shelter')colliders.push(obstacle((b.id===KYOBO_ID?kyoboEntrance(b)?.footprint:undefined)??ring.map(p=>({x:p[0],z:p[1]}))));
  if(b.id===170199440)continue;
  const minx=Math.min(...ring.map(p=>p[0])),maxx=Math.max(...ring.map(p=>p[0])),minz=Math.min(...ring.map(p=>p[1])),maxz=Math.max(...ring.map(p=>p[1]));
  if(b.type==='shelter'){batch.box(cx,3.2,cz,maxx-minx,.25,maxz-minz,roof);for(const x of [minx+.4,maxx-.4])for(const z of [minz+.4,maxz-.4])batch.cylinder(x,1.6,z,.12,3.2,dark);continue;}
  if(b.palace){const area=Math.abs(ring.reduce((s,p,i)=>s+p[0]*ring[(i+1)%ring.length][1]-ring[(i+1)%ring.length][0]*p[1],0))/2;
   if((b.holes?.length||0)>0||area/((maxx-minx)*(maxz-minz))<.65){const g=new T.ExtrudeGeometry(shape(ring,b.holes),{depth:4.2,bevelEnabled:false});g.rotateX(-Math.PI/2);batch.add(g,wood);surface(batch,ring,4.3,roof,b.holes);for(let i=0;i<ring.length;i++)strip(batch,ring[i],ring[(i+1)%ring.length],.6,4.5,roof);}
   else hanok(batch,(minx+maxx)/2,(minz+maxz)/2,maxx-minx,maxz-minz,Math.min(8,b.height),b.id===170199428||b.id===1583598361);continue;}
  const index=buildingStyle(b),plan=buildingWindowPlan(b,0,b.height),rows=Math.round((b.height-.3)*plan[2]);
  if(b.id!==KYOBO_ID)walls[index].push(facadeGeometry(ring,b.height,rows,false,plan));for(const hole of b.holes||[])walls[index].push(facadeGeometry(hole,b.height,rows,false,plan));surface(batch,ring,b.height,materialRoof[index],b.holes);
  // Roof parapets and utility boxes add depth without unique textures per building.
  for(let i=0;i<ring.length;i++)strip(batch,ring[i],ring[(i+1)%ring.length],.5,b.height+.25,stone);
  if(!ROOF_ANCHORS[String(b.id)]&&maxx-minx>12&&maxz-minz>12){batch.box(cx,b.height+1.5,cz,Math.min(9,(maxx-minx)*.3),3,Math.min(7,(maxz-minz)*.3),materialRoof[(index+1)%6]);batch.box(cx+3,b.height+3.2,cz,2,.5,2,dark);}
 }
 for(let i=0;i<walls.length;i++){if(walls[i].length){const mesh=new T.Mesh(mergeGeometries(walls[i]),facades[i]);mesh.castShadow=true;mesh.receiveShadow=true;group.add(mesh);walls[i].forEach(g=>g.dispose());}}
 // Gwanghwamun: three vaulted stone portals under a two-tier Korean roof.
 const gate=project(37.575944,126.976815);const gateShape=new T.Shape();gateShape.moveTo(-24,0);gateShape.lineTo(24,0);gateShape.lineTo(24,8);gateShape.lineTo(-24,8);gateShape.closePath();
 for(const xx of [-14,0,14]){const hole=new T.Path();hole.moveTo(xx-3.4,0);hole.lineTo(xx-3.4,3.3);hole.absarc(xx,3.3,3.4,Math.PI,0,true);hole.lineTo(xx+3.4,0);hole.closePath();gateShape.holes.push(hole);}
 const arch=new T.ExtrudeGeometry(gateShape,{depth:12,bevelEnabled:false});arch.translate(gate.x,0,gate.z-6);batch.add(arch,material('#d6d0bf'));
 // Granite courses follow the façade while leaving the three vaulted openings clear.
 const mortar=material('#a7a69c');for(const side of [-1,1])for(let row=0;row<10;row++){const y=.4+row*.77;for(let xx=-24;xx<24;xx+=2.4){const cx=xx+1.2+(row%2?1.2:0);if(cx>23.8)continue;const archDistance=Math.min(...[-14,0,14].map(v=>Math.abs(cx-v)));if(y<6.8&&archDistance<4.5)continue;batch.box(gate.x+cx,y,gate.z+side*6.015,2.3,.025,.04,mortar);batch.box(gate.x+cx-1.15,y+.36,gate.z+side*6.02,.025,.72,.04,mortar);}}
 for(const side of [-1,1])for(const portal of [-14,0,14])for(let j=0;j<13;j++){const a=Math.PI*j/12,g=new T.BoxGeometry(.055,.65,.05);g.rotateZ(a-Math.PI/2);g.translate(gate.x+portal+Math.cos(a)*3.72,3.3+Math.sin(a)*3.72,gate.z+side*6.03);batch.add(g,mortar);}
 // Two timber galleries recede under separate tiled eaves. The south plaque faces the avenue.
 const lacquer=material('#753f33'),shadow=material('#382e29'),bracket=material('#4b6859');
 const roofTile=material('#394046'),ridge=material('#575853'),panel=material('#c4aa7f');
 roofTile.side=T.DoubleSide;
 for(const [width,depth,eave,rise,base] of [[46,18,13.15,3.25,8.1],[36,13.5,18.7,3.15,15.1]]){
  const wall=depth*.30;
  batch.box(gate.x,(base+eave)/2,gate.z,width*.76,eave-base,2*wall,shadow);
  const geometry=roofGeometry(width,depth,rise);geometry.translate(gate.x,eave,gate.z);batch.add(geometry,roofTile);
  batch.box(gate.x,eave+rise+.11,gate.z,width*.61,.32,.47,ridge);
  for(const side of [-1,1]){
   const z=gate.z+side*(wall+.10);
   for(let i=0;i<=8;i++){
    const xx=gate.x+(i-4)*width*.095;
    batch.cylinder(xx,(base+eave)/2,z,.20,eave-base,lacquer);
    if(i<8){
     const bay=width*.095,mid=xx+bay/2;
     batch.box(mid,(base+eave)/2,z,bay*.76,(eave-base)*.59,.15,bracket);
     for(let slat=-2;slat<=2;slat++)batch.box(mid+slat*bay*.12,(base+eave)/2,z+side*.10,.055,(eave-base)*.58,.075,panel);
    }
   }
   batch.box(gate.x,eave-.64,z,width*.82,.42,.64,lacquer);
   for(let i=-20;i<=20;i++){
    const u=i/20,xx=gate.x+u*(width/2-.18);
    const edge=eave+.55*Math.pow(Math.abs(u),6);
    batch.box(xx,edge-.12,gate.z+side*(depth/2-.12),width/40+.04,.24,.46,roofTile);
    batch.box(xx,edge-.29,gate.z+side*depth*.45,.43,.34,1.05,bracket);
    const points=Array.from({length:9},(_,j)=>{const v=j/8,t=Math.max(v,Math.max(0,(Math.abs(u)-.62)/.38));return new T.Vector3(xx,eave+rise*Math.pow(1-t,1.65)+.55*Math.pow(Math.abs(u)*v,6)+.045,gate.z+side*v*depth/2);});
    batch.add(new T.TubeGeometry(new T.CatmullRomCurve3(points),8,.075,5,false),ridge);
   }
  }
 }
 for(const side of [-1,1]){
  batch.box(gate.x,8.48,gate.z+side*5.9,47,.88,.46,roofTile);
  for(let i=-14;i<=14;i++)batch.box(gate.x+i*1.6,8.5,gate.z+side*6.16,.96,.35,.06,plaster);
 }
 const plaque=labelMesh('門 化 光',6.4,1.75,'#181714','#d9b55b');plaque.position.set(gate.x,16.95,gate.z+4.46);group.add(plaque);
 // Palace perimeter walls and tiled caps, open at the main gate.
 for(const [x,w] of [[-119.2,157.6],[112.8,210.4]]){batch.box(x,2,gate.z,w,4,2.5,stone);batch.box(x,4.2,gate.z,w,.6,3.4,roof);}
 // Sculptural interpretations at the real monument positions.
 function statue(lat:number,lon:number,seated:boolean){
 const p=project(lat,lon),bronze=seated?gold:material('#4f5145'),granite=material('#a9a79e');
 for(let i=0;i<3;i++)batch.box(p.x,.22+i*.3,p.z,10-i*.65,.3,9-i*.65,stone);
 batch.box(p.x,seated?1.8:5.4,p.z,seated?6.6:4.8,seated?2:9.2,seated?5.4:4.6,granite);
 const ellipsoid=(x:number,y:number,z:number,rx:number,ry:number,rz:number)=>{const g=new T.SphereGeometry(1,16,12);g.scale(rx,ry,rz);g.translate(p.x+x,y,p.z+z);batch.add(g,bronze);};
 const limb=(a:number[],b:number[],r:number)=>{const start=new T.Vector3(...a as [number,number,number]),end=new T.Vector3(...b as [number,number,number]),delta=end.clone().sub(start);const g=new T.CylinderGeometry(r*.85,r,delta.length(),10);g.applyQuaternion(new T.Quaternion().setFromUnitVectors(new T.Vector3(0,1,0),delta.normalize()));g.translate(p.x+(a[0]+b[0])/2,(a[1]+b[1])/2,p.z+(a[2]+b[2])/2);batch.add(g,bronze);};
 if(seated){
  batch.box(p.x,4.7,p.z-1.2,3.3,4.2,.55,bronze);batch.box(p.x,3.6,p.z,3.8,.5,3.6,bronze);
  ellipsoid(0,6.1,-.25,1.5,2.1,.9);ellipsoid(0,8.65,-.2,.7,.92,.65);
  batch.box(p.x,9.45,p.z-.25,1.7,.4,1.15,bronze);batch.box(p.x-1.05,9.45,p.z-.25,.55,.2,.5,bronze);batch.box(p.x+1.05,9.45,p.z-.25,.55,.2,.5,bronze);
  for(const side of [-1,1]){ellipsoid(side*.8,3.8,1,1,1.5,1.1);limb([side*.85,3.6,1.1],[side*.85,2.4,1.5],.5);ellipsoid(side*.85,2.4,1.8,.55,.3,.8);limb([side*1.25,7.1,0],[side*1.7,5.8,.8],.46);limb([side*1.7,5.8,.8],[side*1.05,5.6,1.3],.35);ellipsoid(side*1.05,5.6,1.3,.35,.22,.45);}
  for(let i=-4;i<=4;i++)limb([i*.24,5.2,1.05],[i*.3,2.8,1.6],.055);
  batch.box(p.x,5.7,p.z+1.35,1.7,.12,.9,bronze);
 }else{
  ellipsoid(0,13.4,0,.95,1.6,.6);const robe=new T.CylinderGeometry(.8,1.15,2.7,16);robe.translate(p.x,11.8,p.z);batch.add(robe,bronze);
  ellipsoid(0,15.35,0,.52,.65,.48);const helmet=new T.ConeGeometry(.65,.65,16);helmet.translate(p.x,16,p.z);batch.add(helmet,bronze);
  for(const side of [-1,1]){limb([side*.45,11.5,0],[side*.45,10.3,.1],.28);ellipsoid(side*.45,10.2,.35,.3,.22,.55);ellipsoid(side*.9,14.1,0,.45,.4,.6);limb([side*.95,14,0],[side*1.1,12.7,.3],.25);}
  limb([1.1,12.7,.3],[1.25,13.3,.6],.19);batch.box(p.x+1.3,12.3,p.z+.65,.16,4.5,.15,bronze);batch.box(p.x+1.3,13.7,p.z+.65,.7,.13,.2,bronze);
  for(let y=12.5;y<14.5;y+=.25)batch.box(p.x,y,p.z+.62,1.6,.055,.06,bronze);
 }
 const plaque=labelMesh(seated?'세종대왕':'충무공 이순신',seated?4:3,1,'#4e5049','#d3d0be');plaque.position.set(p.x,seated?1.8:5.4,p.z+(seated?2.72:2.32));group.add(plaque);return p;
}
 statue(37.5729184,126.9769125,true);statue(37.5709682,126.9769505,false);
 // Dense planted rows at the square, road edges and palace gardens.
 // Sejong-daero is lined with ginkgo; the square and side streets mix zelkova; palace grounds are Korean red pine
 // with zelkova and other broadleaf trees. Rendered as species-specific 3D trees (src/trees.ts).
 const treeItems:TreeInstance[]=[];let seed=839;const rand=()=>{seed=(seed*16807)%2147483647;return seed/2147483647;};
 function tree(x:number,z:number,scale=1,species=0,fallback=false){const h=(5+rand()*2)*scale;treeItems.push({x,y:0,z,height:h+1.5+4.2*scale,radius:2.6*scale,species,pit:0,fallback});}
 for(let z=-92;z<395;z+=13){const x=z<200?-49:-26;tree(x,z);if(z<190&&z%58<30)tree(-40,z,.85,2);}for(let z=-130;z<400;z+=21)tree(35,z,1.1,0,true);
 for(let x=-250;x<300;x+=16){tree(x,-241,.9,2);if(x<-50||x>40)tree(x,-158,.9,2);}
 for(let i=0;i<600;i++){const x=rand()*530-265,z=-255-rand()*540;if(!colliders.some(o=>x>o.minX-5&&x<o.maxX+5&&z>o.minZ-5&&z<o.maxZ+5)&&Math.abs(x)>55){const r=rand();tree(x,z,.9+rand()*.5,r<.55?5:r<.8?2:6);}}
 batch.flush(group);group.add(makeGojongPavilion(data.buildings));return {group,colliders,treeItems,planting,forecourtHeight:kyoboForecourtHeight(data.areas,roadMap.position.y)};
}
export function makeBoulevardFixtures(roads:Road[],colliders:Obstacle[]){
 const group=new T.Group(),batch=new Batch();group.name='Sejong-daero roadside fixtures';
 const verge=boulevardVerge(roads,colliders),lamps:{x:number;z:number}[]=[];
 const lens=material('#e1e0cb');lens.emissive.set('#fff1cc');lens.emissiveIntensity=0;
 for(let z=-115;z<420;z+=35)for(const side of [-1,1]){
  const x=verge(z,side);if(x===undefined)continue;
  batch.cylinder(x,4.7,z,.12,9,dark);batch.box(x-side*1.4,9.1,z,3,.12,.16,dark);batch.box(x-side*2.8,9,z,.86,.20,.5,dark);
  const head=x-side*2.8;batch.box(head,8.89,z,.72,.045,.40,lens);lamps.push({x:head,z});
 }
 const post=verge(SEJONG_SIGN_Z,1);
 if(post!==undefined){
  const sign=labelMesh('세종대로  Sejong-daero',10,1.9,'#276959','#f1f1df');
  sign.position.set(post-10,7.8,SEJONG_SIGN_Z+.18);group.add(sign);
  batch.cylinder(post,3.9,SEJONG_SIGN_Z,.14,7.8,dark);batch.box(post-7.5,7.8,SEJONG_SIGN_Z,15,.12,.15,dark);
 }
 batch.flush(group);return {group,lamps,setNight:(on:boolean)=>{lens.emissiveIntensity=on?2.6:0;}};
}
const materialRoof=['#807e73','#81958b','#a39a88','#81858a','#6c7d83','#969b8d'].map(material);
export function makeCar(color='#f2b24f',bus=false,animated=false){
 return bus?seoulBus(color,animated):detailedCar(color,animated);
}
export function treeCanopy(){return foliageGeometry();}
export function makePerson(){
 const p=new T.Group(),skin=material('#b98f70'),coat=material('#52606b'),trousers=material('#30343a'),shoe=material('#222426'),hair=material('#28231f');
 const part=(g:T.BufferGeometry,m:T.Material,x:number,y:number,z:number)=>{const o=new T.Mesh(g,m);o.position.set(x,y,z);o.castShadow=o.receiveShadow=true;p.add(o);return o;};
 part(new RoundedBoxGeometry(.42,.57,.24,3,.08),coat,0,1.17,0);part(new RoundedBoxGeometry(.34,.23,.22,2,.05),trousers,0,.82,0);
 for(const side of [-1,1]){part(new T.CapsuleGeometry(.078,.58,4,8),trousers,side*.115,.43,0);part(new RoundedBoxGeometry(.18,.12,.31,2,.04),shoe,side*.115,.07,-.055);const arm=part(new T.CapsuleGeometry(.065,.45,4,8),coat,side*.28,1.12,0);arm.rotation.z=side*.1;part(new T.SphereGeometry(.068,10,8),skin,side*.31,.8,-.01);}
 part(new T.CylinderGeometry(.065,.075,.14,10),skin,0,1.51,0);const head=part(new T.SphereGeometry(.16,16,12),skin,0,1.71,0);head.scale.set(.9,1.25,.95);const cap=part(new T.SphereGeometry(.162,16,12,0,Math.PI*2,0,Math.PI*.5),hair,0,1.75,.015);cap.scale.set(.93,1,.97);part(new T.SphereGeometry(.035,8,6),skin,0,1.69,-.15);return p;
}
