import supports from './viaduct-piers.json';
import * as T from 'three';
import type {Terrain} from './terrain';
import {trackBed} from './track-bed';
import {worldStyle} from './world-style';
// Lines 1–9 follow mapped tracks with simulated departures.
// Underground stretches stay hidden: you see trains where Seoul sees them, on viaducts, bridges and surface track.
type Pt=[number,number,number,number];// x, z, kind (0 surface, 1 tunnel, 2 bridge), deck height above terrain
interface Line{colour:string;stations:Record<string,[number,number]>;seqs:{dir:string;stops:string[]}[];links:Record<string,Pt[]>}
interface Network{lines:Record<string,Line>;tracks:{line:string;kind:number;layer:number;points:[number,number,number][]}[]}
interface ApiTrain{trainNo:string;statnNm:string;statnTnm:string;updnLine:string;trainSttus:string}
interface Train{line:string;no:string;link:Pt[];linkKey:string;len:number;d:number;dwell:number;next?:string;terminal:string;updn:string;seen:number;back?:Pt[]}

const CAR=19.5,CARS:Record<string,number>={1:10,2:10,3:10,4:10,5:8,6:8,7:8,8:6,9:6},SPEED=11,POLL=60000,NEAR=3200,SHOW=2600,MAX_CARS=700;
export const normStation=(s:string)=>s.replace(/\(.*?\)|역$|종착$/g,'').trim();
const lengthOf=(p:Pt[])=>{let n=0;for(let i=1;i<p.length;i++)n+=Math.hypot(p[i][0]-p[i-1][0],p[i][1]-p[i-1][1]);return n;};

/** Neighbouring stops of station s for a train bound for terminal t (updn: '0' 상행/내선, '1' 하행/외선). */
export function neighbours(line:Line,ref:string,s:string,t:string,updn:string):{prev?:string;next?:string}{
 const pick=(seq:string[])=>{const circ=seq.length>2&&seq[0]===seq[seq.length-1],i=seq.indexOf(s);if(i<0)return undefined;
  const prev=i>0?seq[i-1]:circ?seq[seq.length-2]:undefined,next=i<seq.length-1?seq[i+1]:circ?seq[1]:undefined;return {prev,next};};
 if(ref==='2'){const dir=updn==='1'?'외선':'내선',seq=line.seqs.find(q=>q.dir===dir&&q.stops.includes(s));if(seq)return pick(seq.stops)||{};}
 const ahead=line.seqs.find(q=>{const i=q.stops.indexOf(s),j=q.stops.lastIndexOf(t);return i>=0&&j>i;});
 if(ahead)return pick(ahead.stops)||{};
 const toward=line.seqs.find(q=>q.stops.includes(s)&&q.stops[q.stops.length-1]===t)||line.seqs.find(q=>q.stops.includes(s));
 return toward?pick(toward.stops)||{}:{};
}
/** Where a train stands from its status: on the link it is travelling and how far along (0..1). */
export function placement(status:string,prev?:string,s?:string,next?:string):{from:string;to:string;f:number}|undefined{
 if(!s)return undefined;
 if(status==='2')return next?{from:s,to:next,f:.12}:undefined;          // 출발: just left s
 if(!prev)return next?{from:s,to:next,f:0}:undefined;
 return {from:prev,to:s,f:status==='1'?1:status==='3'?.2:.8};           // 도착 at s, 전역출발 left prev, 진입 approaching s
}
function pointAt(p:Pt[],d:number){let i=1;for(;i<p.length;i++){const l=Math.hypot(p[i][0]-p[i-1][0],p[i][1]-p[i-1][1]);if(d<=l||i===p.length-1){const f=l>0?Math.max(0,Math.min(1,d/l)):0,a=p[i-1],b=p[i];return {x:a[0]+(b[0]-a[0])*f,z:a[1]+(b[1]-a[1])*f,kind:f<.5?a[2]:b[2],deck:a[3]+(b[3]-a[3])*f,yaw:Math.atan2(b[1]-a[1],b[0]-a[0])};}d-=l;}return {x:p[0][0],z:p[0][1],kind:p[0][2],deck:p[0][3],yaw:0};}

/** A Seoul Metro carriage: stainless body with a rounded roof, four pairs of doors a side, windows between them, bogies and roof units. */
function carGeometry(){
 const parts:T.BufferGeometry[]=[],paint=(source:T.BufferGeometry,c:string)=>{const g=source.index?source.toNonIndexed():source;const col=new T.Color(c),a=new Float32Array(g.getAttribute('position').count*3);for(let i=0;i<a.length;i+=3)col.toArray(a,i);g.setAttribute('color',new T.BufferAttribute(a,3));g.deleteAttribute('uv');parts.push(g);};
 const box=(w:number,h:number,d:number,x:number,y:number,z:number,c:string)=>paint(new T.BoxGeometry(w,h,d).translate(x,y,z),c);
 // Body section, z across and y up, swept along the car.
 const L=CAR-.6,section=new T.Shape(([[-1.5,.95],[1.5,.95],[1.56,1.3],[1.56,3.1],[1.42,3.55],[1.05,3.8],[.45,3.9],[-.45,3.9],[-1.05,3.8],[-1.42,3.55],[-1.56,3.1],[-1.56,1.3]] as const).map(p=>new T.Vector2(p[0],p[1])));
 paint(new T.ExtrudeGeometry(section,{depth:L,bevelEnabled:false}).translate(0,0,-L/2).rotateY(Math.PI/2),'#cdd1d4');
 for(const side of [-1,1]){const z=side*1.565;
  for(const x of [-7.05,-2.35,2.35,7.05]){for(const leaf of [-.34,.34]){box(.65,1.92,.03,x+leaf,2.03,z,'#b4babd');box(.42,.86,.045,x+leaf,2.43,z,'#1d252b');}box(.03,1.92,.05,x,2.03,z,'#3a4146');}
  for(const x of [-4.7,0,4.7])box(2.55,.88,.04,x,2.45,z,'#1d252b');}
 for(const end of [-1,1]){const x=end*(L/2+.012);box(.04,1.06,2.5,x,2.62,0,'#141a1f');box(.03,.5,2.62,x,1.35,0,'#8d9498');for(const z of [-1.05,1.05])box(.06,.16,.3,x,1.72,z,'#f4f1e2');}
 for(const x of [-6.7,6.7]){box(3.1,.38,2.1,x,.62,0,'#2e3133');for(const w of [-1.05,1.05])for(const z of [-.75,.75])paint(new T.CylinderGeometry(.43,.43,.12,10).rotateX(Math.PI/2).translate(x+w,.6,z),'#3b3835');}
 for(const x of [-2.6,1.2])box(2.6,.52,2.3,x,.7,0,'#45494b');
 for(const x of [-4.6,4.6])box(3.4,.26,1.7,x,3.98,0,'#a9aeb0');
 return mergeAll(parts);}
function stripeGeometry(){return new T.BoxGeometry(CAR-.62,.24,3.15).translate(0,3.03,0);}
function mergeAll(parts:T.BufferGeometry[]){const n=parts.reduce((s,g)=>s+g.getAttribute('position').count,0),pos=new Float32Array(n*3),col=new Float32Array(n*3);let o=0;for(const g of parts){pos.set(g.getAttribute('position').array as Float32Array,o*3);col.set(g.getAttribute('color').array as Float32Array,o*3);o+=g.getAttribute('position').count;g.dispose();}const g=new T.BufferGeometry();g.setAttribute('position',new T.BufferAttribute(pos,3));g.setAttribute('color',new T.BufferAttribute(col,3));g.computeVertexNormals();return g;}

export class LiveSubway{
 group=new T.Group();net?:Network;trains=new Map<string,Train>();private polled=new Map<string,number>();private cars:T.InstancedMesh;private stripes:T.InstancedMesh;private built=false;status='';
 constructor(private terrain:Terrain,scene:T.Scene){
  scene.add(this.group);
  // After dark the saloon lights show through the windows, which are the only near-black paint above the floor.
  const body=new T.MeshStandardMaterial({vertexColors:true,roughness:.45,metalness:.35});body.onBeforeCompile=shader=>{shader.uniforms.uCarNight=worldStyle.night;
   shader.vertexShader='varying float vCarY;\n'+shader.vertexShader.replace('#include <begin_vertex>','#include <begin_vertex>\n vCarY=position.y;');
   shader.fragmentShader='uniform float uCarNight;varying float vCarY;\n'+shader.fragmentShader.replace('#include <emissivemap_fragment>','#include <emissivemap_fragment>\n totalEmissiveRadiance+=vec3(.86,.93,1.)*(.55+.35*smoothstep(2.2,2.85,vCarY))*uCarNight*step(vColor.b,.027)*step(1.9,vCarY);');};
  this.cars=new T.InstancedMesh(carGeometry(),body,MAX_CARS);
  this.stripes=new T.InstancedMesh(stripeGeometry(),new T.MeshStandardMaterial({roughness:.5}),MAX_CARS);
  for(const m of [this.cars,this.stripes]){m.count=0;m.castShadow=true;m.frustumCulled=false;this.group.add(m);}
  void fetch('./data/seoul-subway.json').then(r=>r.ok?r.json():Promise.reject(Error('Subway network unavailable'))).then((n:Network)=>{this.net=n;}).catch(console.warn);
 }
 private buildTrack(){
  if(!this.net)return;this.built=true;const deck:number[]=[],bed:number[]=[],rail:number[]=[],wire:number[]=[],piers:T.Matrix4[]=[],masts:T.Matrix4[]=[],beams:T.Matrix4[]=[];
  // Ballasted tops, with metres across and along the line for the sleepers.
  const tops={deck:{p:[] as number[],m:[] as number[]},bed:{p:[] as number[],m:[] as number[]}};
  const quad=(o:number[],a:number[],b:number[],c:number[],d:number[])=>o.push(...a,...b,...c,...a,...c,...d);
  for(const t of this.net.tracks){const p=t.points;let sinceMast=20,run=0;
   for(let i=1;i<p.length;i++){const [ax,az,ah]=p[i-1],[bx,bz,bh]=p[i],len=Math.hypot(bx-ax,bz-az);if(len<.01)continue;const nx=-(bz-az)/len,nz=(bx-ax)/len,ya=this.terrain.height(ax,az),yb=this.terrain.height(bx,bz);
    const elevated=ah>.8||bh>.8,top=(y:number,h:number)=>y+(elevated?h:.28),half=elevated?4.6:2.3;
    const A=(s:number,dy=0):number[]=>[ax+nx*s,top(ya,ah)+dy,az+nz*s],B=(s:number,dy=0):number[]=>[bx+nx*s,top(yb,bh)+dy,bz+nz*s];
    const out=elevated?deck:bed,thick=elevated?1.5:.3;
    const surface=elevated?tops.deck:tops.bed;quad(surface.p,A(-half),A(half),B(half),B(-half));surface.m.push(-half,run,half,run,half,run+len,-half,run,half,run+len,-half,run+len);run+=len;
    quad(out,A(half),A(half,-thick),B(half,-thick),B(half));quad(out,A(-half,-thick),A(-half),B(-half),B(-half,-thick));
    for(const g of elevated?[-1.9,1.9]:[0])for(const s of [-.75,.75]){const l=g+s-.036,h=g+s+.036;quad(rail,A(l,.17),A(h,.17),B(h,.17),B(l,.17));quad(rail,A(l,0),A(l,.17),B(l,.17),B(l,0));quad(rail,A(h,.17),A(h,0),B(h,0),B(h,.17));}
    if(elevated){
     // Parapets, then the overhead line: a portal every 45 m with a contact wire over each track.
     for(const s of [-1,1]){const o=half*s,i=(half-.2)*s;quad(out,A(o,0),A(o,1.05),B(o,1.05),B(o,0));quad(out,A(i,0),A(i,1.05),B(i,1.05),B(i,0));quad(out,A(o,1.05),A(i,1.05),B(i,1.05),B(o,1.05));}
     for(const g of [-1.9,1.9])for(const h of [5.05,5.95])wire.push(...A(g,h),...B(g,h));
     sinceMast+=len;while(sinceMast>=45){sinceMast-=45;const f=1-sinceMast/len,x=ax+(bx-ax)*f,z=az+(bz-az)*f,y=top(this.terrain.height(x,z),ah+(bh-ah)*f),q=new T.Quaternion().setFromAxisAngle(new T.Vector3(0,1,0),-Math.atan2(bz-az,bx-ax));
      for(const s of [-1,1])masts.push(new T.Matrix4().compose(new T.Vector3(x+nx*4.1*s,y+3.25,z+nz*4.1*s),q,new T.Vector3(.22,6.5,.22)));beams.push(new T.Matrix4().compose(new T.Vector3(x,y+6.35,z),q,new T.Vector3(.2,.3,8.2)));
      for(const g of [-1.9,1.9])beams.push(new T.Matrix4().compose(new T.Vector3(x+nx*g,y+5.7,z+nz*g),q,new T.Vector3(.07,1.2,.07)));}
}
   }}
  // Supports stand clear of the lanes below; where the road fills the width, two columns carry a crosshead (pipeline/viaduct_piers.ts).
  const upright=new T.Vector3(0,1,0);for(const [x,z,yaw,h,...columns] of supports as number[][]){const q=new T.Quaternion().setFromAxisAngle(upright,yaw),nx=Math.sin(yaw),nz=Math.cos(yaw),top=this.terrain.height(x,z)+h-1.5,pair=columns.length>1,cap=pair||Math.abs(columns[0])>.5?1.3:0;
   for(const o of columns){const cx=x+nx*o,cz=z+nz*o,y=this.terrain.height(cx,cz)-.3;piers.push(new T.Matrix4().compose(new T.Vector3(cx,(y+top-cap)/2,cz),q,new T.Vector3(pair?1.6:1.8,top-cap-y,pair?1.6:2.4)));}
   if(cap){const from=Math.min(-3.2,...columns)-.8,to=Math.max(3.2,...columns)+.8,o=(from+to)/2;piers.push(new T.Matrix4().compose(new T.Vector3(x+nx*o,top-cap/2,z+nz*o),q,new T.Vector3(1.8,cap,to-from)));}}
  const mesh=(v:number[],mat:T.Material)=>{if(!v.length)return;const g=new T.BufferGeometry();g.setAttribute('position',new T.Float32BufferAttribute(v,3));g.computeVertexNormals();const m=new T.Mesh(g,mat);m.receiveShadow=true;m.castShadow=mat!==this.railMat;this.group.add(m);};
  mesh(deck,new T.MeshStandardMaterial({color:'#96928a',roughness:.9,side:T.DoubleSide}));mesh(bed,new T.MeshStandardMaterial({color:'#7c756b',roughness:1,side:T.DoubleSide}));mesh(rail,this.railMat);
  for(const [name,top] of Object.entries(tops))if(top.p.length){const g=new T.BufferGeometry();g.setAttribute('position',new T.Float32BufferAttribute(top.p,3));g.setAttribute('uv1',new T.Float32BufferAttribute(top.m,2));g.computeVertexNormals();const m=new T.Mesh(g,trackBed(name==='deck'));m.receiveShadow=true;this.group.add(m);}
  if(wire.length){const g=new T.BufferGeometry();g.setAttribute('position',new T.Float32BufferAttribute(wire,3));this.group.add(new T.LineSegments(g,new T.LineBasicMaterial({color:'#2c2f31',transparent:true,opacity:.55})));}
  const steel=new T.MeshStandardMaterial({color:'#7d8583',roughness:.55,metalness:.45});for(const list of [masts,beams])if(list.length){const m=new T.InstancedMesh(new T.BoxGeometry(1,1,1),steel,list.length);list.forEach((x,i)=>m.setMatrixAt(i,x));m.castShadow=true;this.group.add(m);}
  if(piers.length){const m=new T.InstancedMesh(new T.BoxGeometry(1,1,1),new T.MeshStandardMaterial({color:'#96928a',roughness:.9}),piers.length);piers.forEach((x,i)=>m.setMatrixAt(i,x));m.castShadow=m.receiveShadow=true;this.group.add(m);}
 }
 private railMat=new T.MeshStandardMaterial({color:'#857d74',roughness:.42,metalness:.35});
 private nearLines(x:number,z:number){return Object.entries(this.net!.lines).filter(([,L])=>Object.values(L.stations).some(([sx,sz])=>Math.hypot(sx-x,sz-z)<NEAR)).map(([ref])=>ref);}
 private poll(ref:string){
  const L=this.net!.lines[ref];this.polled.set(ref,Infinity);
  for(const [dir,seq] of L.seqs.entries()){
   for(let i=0;i<seq.stops.length-1;i+=6){
    const key=seq.stops[i]+'|'+seq.stops[i+1],link=L.links[key],id=ref+':'+dir+':'+i;
    if(!link||link.length<2)continue;
    const len=lengthOf(link);
    this.trains.set(id,{line:ref,no:id,link,linkKey:key,len,d:len*.35,dwell:0,terminal:seq.stops.at(-1)!,updn:seq.dir==='외선'?'1':'0',seen:performance.now()});
   }
  }
  this.status='simulated';
 }
 apply(ref:string,list:ApiTrain[]){
  const L=this.net!.lines[ref],now=performance.now();
  for(const a of list){const s=normStation(a.statnNm),t=normStation(a.statnTnm),{prev,next}=neighbours(L,ref,s,t,a.updnLine),at=placement(a.trainSttus,prev,s,next);if(!at)continue;
   const key=`${at.from}|${at.to}`,link=L.links[key];if(!link)continue;const len=lengthOf(link),id=`${ref}:${a.trainNo}`,old=this.trains.get(id),d=len*at.f;
   if(old&&old.linkKey===key&&d>=old.d-40&&d-old.d<400){old.seen=now;old.terminal=t;old.updn=a.updnLine;old.d=Math.max(old.d,d-15);continue;}
   this.trains.set(id,{line:ref,no:a.trainNo,link,linkKey:key,len,d,dwell:a.trainSttus==='1'?20:0,terminal:t,updn:a.updnLine,seen:now,back:old?.link});}
  for(const [id,t] of this.trains)if(t.line===ref&&now-t.seen>POLL*3)this.trains.delete(id);
 }
 private advance(t:Train,dt:number){
  if(t.dwell>0){t.dwell-=dt;return;}
  t.d+=SPEED*dt;if(t.d<t.len)return;
  const L=this.net!.lines[t.line],[from,at]=t.linkKey.split('|'),{next}=neighbours(L,t.line,at,t.terminal,t.updn),key=next&&`${at}|${next}`;
  if(!key||!L.links[key]||next===from){
    const reverse=L.seqs.find(q=>q.stops[0]===at&&q.stops[1]===from);
    const k=at+'|'+from;
    if(!reverse||!L.links[k]){this.trains.delete(t.no);return;}
    t.terminal=reverse.stops.at(-1)!;t.updn=t.updn==='1'?'0':'1';t.back=undefined;
    t.link=L.links[k];t.linkKey=k;t.len=lengthOf(t.link);t.d=0;t.dwell=40;return;
  }
  t.back=t.link;t.link=L.links[key];t.linkKey=key;t.len=lengthOf(t.link);t.d=0;t.dwell=25;
 }
 tick(dt:number,p:{x:number;z:number}){
  if(!this.net)return;if(!this.built)this.buildTrack();
  const now=performance.now();for(const ref of this.nearLines(p.x,p.z))if(now-(this.polled.get(ref)??-Infinity)>POLL)void this.poll(ref);
  const m=new T.Matrix4(),q=new T.Quaternion(),up=new T.Vector3(0,1,0),pos=new T.Vector3(),one=new T.Vector3(1,1,1),col=new T.Color();let n=0;
  for(const t of this.trains.values()){this.advance(t,dt);const head=pointAt(t.link,t.d);if(Math.hypot(head.x-p.x,head.z-p.z)>SHOW)continue;col.set(this.net.lines[t.line].colour);
   for(let c=0;c<(CARS[t.line]??8)&&n<MAX_CARS;c++){const back=t.d-CAR*(c+.5),pt=back>=0||!t.back?pointAt(t.link,Math.max(0,back)):pointAt(t.back,lengthOf(t.back)+back);if(pt.kind===1)continue;
    // Viaducts carry both directions: Seoul Metro lines keep right, Korail's Line 1 keeps left.
    const side=pt.deck>.8?(t.line==='1'?-1.9:1.9):0,ox=-Math.sin(pt.yaw)*side,oz=Math.cos(pt.yaw)*side;
    pos.set(pt.x+ox,this.terrain.height(pt.x,pt.z)+(pt.deck>.8?pt.deck:.3)+.17,pt.z+oz);q.setFromAxisAngle(up,-pt.yaw);m.compose(pos,q,one);this.cars.setMatrixAt(n,m);this.stripes.setMatrixAt(n,m);this.stripes.setColorAt(n,col);n++;}}
  this.cars.count=this.stripes.count=n;this.cars.instanceMatrix.needsUpdate=this.stripes.instanceMatrix.needsUpdate=true;if(this.stripes.instanceColor)this.stripes.instanceColor.needsUpdate=true;
 }
}
