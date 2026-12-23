// Sculpts the two Gwanghwamun monuments as blended distance fields and writes public/models/statues/*.glb.
// Original interpretations, not scans. Needs @gltf-transform/core and meshoptimizer. Usage: node sculpt_statues.mjs ../public/models/statues
import {NodeIO,Document} from '@gltf-transform/core';import {MeshoptSimplifier} from 'meshoptimizer';import {mkdirSync} from 'node:fs';
await MeshoptSimplifier.ready;const out=process.argv[2];mkdirSync(out,{recursive:true});
const {hypot,max,min,abs,sin,cos,sqrt,atan2,floor}=Math,clamp=(v,a,b)=>max(a,min(b,v)),step=(a,b,v)=>{const t=clamp((v-a)/(b-a),0,1);return t*t*(3-2*t);};
const ell=(x,y,z,a,b,c)=>(p,q,r)=>{const u=(p-x)/a,v=(q-y)/b,w=(r-z)/c,k=hypot(u,v,w),g=hypot(u/a,v/b,w/c);return g<1e-9?-min(a,b,c):k*(k-1)/g;};
const cone=(A,ra,B,rb)=>{const d=B.map((v,i)=>v-A[i]),l=d[0]**2+d[1]**2+d[2]**2;return (x,y,z)=>{const t=clamp(((x-A[0])*d[0]+(y-A[1])*d[1]+(z-A[2])*d[2])/l,0,1);return hypot(x-A[0]-d[0]*t,y-A[1]-d[1]*t,z-A[2]-d[2]*t)-ra-(rb-ra)*t;};};
const box=(x,y,z,a,b,c,r=.04)=>(p,q,s)=>{const u=abs(p-x)-a+r,v=abs(q-y)-b+r,w=abs(s-z)-c+r;return hypot(max(u,0),max(v,0),max(w,0))+min(max(u,v,w),0)-r;};
const ring=(x,y,z,a,c,r)=>(p,q,s)=>{const u=(p-x)/a,w=(s-z)/c,k=hypot(u,w);return hypot((k-1)*min(a,c),q-y)-r;};
const turn=(f,X,Y,Z,rx,ry=0,rz=0)=>(x,y,z)=>{x-=X;y-=Y;z-=Z;let t;t=x*cos(rz)+y*sin(rz);y=-x*sin(rz)+y*cos(rz);x=t;t=x*cos(ry)-z*sin(ry);z=x*sin(ry)+z*cos(ry);x=t;t=y*cos(rx)+z*sin(rx);z=-y*sin(rx)+z*cos(rx);y=t;return f(x,y,z);};
const blend=(k,...fs)=>(x,y,z)=>{let d=1e9;for(const f of fs){const e=f(x,y,z),h=max(k-abs(d-e),0)/k;d=min(d,e)-h*h*k*.25;}return d;};
const cut=(f,g,k=.03)=>(x,y,z)=>{const a=f(x,y,z),b=-g(x,y,z),h=max(k-abs(a-b),0)/k;return max(a,b)+h*h*k*.25;};
const both=f=>[1,-1].map(f);
/** Head with brow, eyes, nose, cheeks, ears, moustache and beard. s scales a head of half-width .44. */
function head(X,Y,Z,s,beard){const P=(x,y,z)=>[X+x*s,Y+y*s,Z+z*s],E=(x,y,z,a,b,c)=>ell(...P(x,y,z),a*s,b*s,c*s),C=(A,a,B,b)=>cone(P(...A),a*s,P(...B),b*s);
 let f=blend(.1*s,E(0,.06,-.02,.43,.52,.48),E(0,-.24,.1,.32,.32,.34),...both(k=>E(k*.2,-.1,.3,.14,.12,.12)));
 f=cut(f,blend(.02,...both(k=>E(k*.17,.05,.47,.115,.07,.1))),.05*s);
 f=blend(.035*s,f,...both(k=>E(k*.17,.045,.4,.085,.04,.05)),...both(k=>C([k*.07,.15,.45],.028,[k*.28,.14,.36],.025)),C([0,.12,.44],.035,[0,-.1,.53],.06),...both(k=>E(k*.055,-.12,.48,.045,.035,.05)),...both(k=>E(k*.44,-.02,-.02,.06,.16,.1)),E(0,-.27,.44,.11,.028,.05),E(0,-.325,.43,.09,.028,.05));
 f=blend(.05*s,f,...both(k=>C([k*.03,-.2,.48],.04,[k*.23,-.36,.38],.02)),C([0,-.42,.36],.13,[0,-.42-beard,.42],.03),...both(k=>C([k*.13,-.4,.3],.09,[k*.05,-.35-beard*.7,.38],.03)));
 return (x,y,z)=>f(x,y,z)+(y<Y-.4*s&&z>Z+.1*s?.012*s*sin((x-X)/s*70):0);}
function hand(P,dir,k){const f=[ell(...P,.15,.19,.09)];for(let i=0;i<4;i++){const o=(i-1.5)*.075;f.push(cone([P[0]+o,P[1]+dir*.13,P[2]],.042,[P[0]+o*1.25,P[1]+dir*(.38-abs(i-1.4)*.035),P[2]+.03],.032));}f.push(cone([P[0]+k*.12,P[1],P[2]],.05,[P[0]+k*.24,P[1]+dir*.18,P[2]+.05],.036));return blend(.035,...f);}
function sejong(){
 const torso=blend(.35,cone([0,4.7,-.4],.98,[0,6.35,-.42],.82),ell(0,6.62,-.42,1.22,.48,.6));
 const legs=blend(.3,...both(k=>cone([k*.5,4.35,-.2],.66,[k*.82,4.32,1.05],.56)),...both(k=>cone([k*.82,4.25,1.1],.55,[k*.92,3.12,1.3],.5)),box(0,3.75,.95,1,.8,.5,.3));
 let robe=blend(.28,torso,legs);const base=robe;
 robe=(x,y,z)=>{let d=base(x,y,z);if(abs(d)>.3)return d;const lap=step(.4,1,z)*step(4.9,4.3,y),chest=step(4.6,5.2,y)*step(6.9,6.3,y);
  d+=lap*.045*sin(x*11+sin(y*2.3)*1.1)+chest*.022*sin(y*9+abs(x)*7);d+=lap*.03*sin((y+x*x*.55)*8)*step(1.1,.2,abs(x));return d;};
 const arm=(A,B,C,ra)=>{const f=blend(.2,cone(A,.43,B,.44),cone(B,.42,C,ra),cone([B[0],B[1]-.1,B[2]+.15],.36,[C[0]*.98,C[1]-.42,C[2]-.12],.2));return (x,y,z)=>{const d=f(x,y,z);return abs(d)>.2?d:d+.028*sin(y*8+z*6+abs(x)*4);};};
 const cloth=blend(.12,robe,arm([-1.08,6.55,-.4],[-1.72,5.55,.1],[-1.5,6.05,1.15],.3),arm([1.08,6.55,-.4],[1.7,5.5,.15],[.95,5.4,1.2],.3));
 const detail=blend(.03,cloth,ring(0,5.35,-.4,1.0,1.0,.07),turn(ring(0,0,0,.34,.34,.035),0,6.0,.44,Math.PI/2-.08),ell(0,6,.42,.2,.2,.07),cone([-.32,6.95,.05],.05,[.2,6.35,.38],.045),cone([.32,6.95,.05],.05,[-.02,6.62,.3],.045));
 const book=blend(.02,...both(k=>turn(box(0,0,0,.34,.035,.44,.02),.72+k*.32,5.72,1.5,.45,0,k*.16)));
 const cap=blend(.05,ell(0,8.42,-.24,.485,.36,.53),ring(0,8.27,-.23,.47,.52,.055),ell(0,8.72,-.42,.36,.31,.34),...both(k=>turn(ell(0,0,0,.13,.36,.035),k*.17,8.98,-.74,-.18,0,-k*.2)));
 const figure=blend(.05,detail,cone([0,6.8,-.35],.34,[0,7.5,-.28],.27),head(0,7.93,-.24,1,.55),cap,hand([-1.46,6.42,1.42],1,1),hand([.62,5.52,1.42],1,-1),...both(k=>ell(k*.88,2.98,1.75,.26,.19,.46)));
 const back=cut(box(0,5.3,-1.62,1.5,2.5,.17,.08),box(0,5.5,-1.42,1.18,1.9,.08,.04),.02);
 const throne=blend(.04,box(0,3.32,-.35,1.95,.52,1.5,.06),box(0,3.75,-.35,2.02,.09,1.56,.05),back,ell(0,7.78,-1.62,.75,.32,.17),...both(k=>box(k*1.82,4.85,-.55,.12,.09,1.12,.05)),...both(k=>box(k*1.82,4.3,.45,.11,.55,.11,.04)),...both(k=>ell(k*1.82,4.9,.58,.17,.17,.17)),...both(k=>ell(k*1.5,7.85,-1.62,.17,.22,.17)),box(0,2.86,1.65,1.6,.08,.7,.04));
 return blend(.025,figure,book,throne);}
function yi(){
 const plates=f=>(x,y,z)=>{const d=f(x,y,z);if(abs(d)>.12)return d;const a=atan2(x,z)*6.2,row=floor(y/.17),u=a+(row&1)*.5;const e=min(abs(u-floor(u)-.5),.5),v=y/.17-row;return d+.018*step(.36,.5,e)+.016*step(.2,0,v);};
 const flat=(f,k)=>(x,y,z)=>f(x,y,z*k)/k;
 const torso=plates(flat(blend(.25,cone([0,12.75,0],.8,[0,14.0,0],.86),ell(0,14.25,0,1.0,.42,.72)),1.28));
 const skirt0=flat(cone([0,12.6,0],.8,[0,11.35,0],1.1),1.2),bottom=(x,y,z)=>11.0-y;
 const skirt=(x,y,z)=>{const d=max(skirt0(x,y,z),bottom(x,y,z)*.9);return abs(d)>.2?d:d+.04*sin(atan2(x,z)*13+sin(y*2)*.5);};
 const leg=both(k=>blend(.1,cone([k*.45,11.6,0],.42,[k*.47,10.45,.02],.29),ring(k*.47,10.95,.02,.33,.33,.05),ell(k*.5,10.17,.24,.25,.19,.5)));
 const arm=k=>k<0?blend(.1,cone([-.98,14.2,0],.34,[-1.36,13.15,.08],.3),cone([-1.36,13.15,.08],.29,[-1.28,12.62,.62],.2)):blend(.1,cone([.98,14.2,0],.34,[1.46,13.2,-.08],.3),cone([1.46,13.2,-.08],.29,[.98,12.72,.55],.2));
 const guard=both(k=>plates(turn(ell(0,0,0,.36,.52,.46),k*1.12,14.08,0,0,0,k*.45)));
 const cape0=flat(cone([0,14.1,-.62],.82,[0,11.2,-1.0],1.05),2.6),cape=(x,y,z)=>{const c=blend(.2,turn(box(0,0,0,.9,1.55,.07,.06),0,12.75,-.86,.12));const d=c(x,y,z);return abs(d)>.25?d:d+.06*sin(x*9+y*.8);};
 const helmet=blend(.05,ell(0,15.56,0,.45,.44,.48),ring(0,15.42,.03,.47,.52,.05),cone([0,15.9,0],.13,[0,16.25,0],.05),cone([0,16.25,0],.035,[0,16.75,0],.018),ell(0,16.3,0,.09,.09,.09),turn(box(0,0,0,.36,.3,.06,.05),0,15.12,-.42,-.12),...both(k=>turn(box(0,0,0,.06,.27,.22,.05),k*.43,15.12,-.12,0,0,k*.14)),box(0,15.55,.47,.07,.16,.04,.03));
 const sword=blend(.03,box(-1.3,11.6,.82,.075,1.5,.045,.03),ell(-1.3,13.05,.82,.21,.05,.15),cone([-1.3,13.05,.82],.065,[-1.3,13.75,.82],.06),ell(-1.3,13.8,.82,.09,.07,.09));
 const grip=ell(-1.3,12.78,.76,.17,.19,.16);
 return blend(.04,torso,skirt,...leg,arm(-1),arm(1),...guard,cape,cone([0,14.4,0],.32,[0,15,0],.25),head(0,15.13,.03,.8,.35),helmet,sword,grip,hand([.84,12.7,.68],-1,-1),ring(0,12.72,0,.84,.67,.08),ell(0,12.72,.68,.17,.15,.08),turn(ring(0,0,0,.2,.2,.03),0,13.55,.7,Math.PI/2),box(0,10.03,0,1.25,.07,1.05,.04));}
/** Surface nets: one vertex per crossed cell, quads across crossed edges. */
function mesh(f,lo,hi,h){const n=lo.map((v,i)=>Math.ceil((hi[i]-v)/h)+1),[X,Y,Z]=n,id=(i,j,k)=>i+X*(j+Y*k),v=new Float32Array(X*Y*Z);
 for(let k=0;k<Z;k++)for(let j=0;j<Y;j++)for(let i=0;i<X;i++)v[id(i,j,k)]=f(lo[0]+i*h,lo[1]+j*h,lo[2]+k*h);
 const map=new Int32Array(X*Y*Z).fill(-1),P=[],I=[];
 for(let k=0;k<Z-1;k++)for(let j=0;j<Y-1;j++)for(let i=0;i<X-1;i++){let s=0,x=0,y=0,z=0,c=0;const g=q=>v[id(i+(q&1),j+(q>>1&1),k+(q>>2))];for(let q=0;q<8;q++)if(g(q)<0)s|=1<<q;if(!s||s===255)continue;
  for(let q=0;q<8;q++)for(const b of [1,2,4])if(!(q&b)){const a=g(q),d=g(q|b);if((a<0)!==(d<0)){const t=a/(a-d);x+=(q&1)+(b===1?t:0);y+=(q>>1&1)+(b===2?t:0);z+=(q>>2)+(b===4?t:0);c++;}}
  map[id(i,j,k)]=P.length/3;P.push(lo[0]+(i+x/c)*h,lo[1]+(j+y/c)*h,lo[2]+(k+z/c)*h);}
 for(let k=1;k<Z-1;k++)for(let j=1;j<Y-1;j++)for(let i=1;i<X-1;i++){const a=v[id(i,j,k)]<0;const quad=(p,q,r,s,flip)=>flip?I.push(p,q,r,p,r,s):I.push(p,r,q,p,s,r);
  if(a!==(v[id(i+1,j,k)]<0))quad(map[id(i,j-1,k-1)],map[id(i,j,k-1)],map[id(i,j,k)],map[id(i,j-1,k)],a);
  if(a!==(v[id(i,j+1,k)]<0))quad(map[id(i-1,j,k-1)],map[id(i-1,j,k)],map[id(i,j,k)],map[id(i,j,k-1)],a);
  if(a!==(v[id(i,j,k+1)]<0))quad(map[id(i-1,j-1,k)],map[id(i,j-1,k)],map[id(i,j,k)],map[id(i-1,j,k)],a);}
 return [new Float32Array(P),new Uint32Array(I)];}
for(const [name,f,lo,hi] of [['sejong',sejong(),[-2.3,2.7,-2.1],[2.3,9.6,2.6]],['yi-sun-sin',yi(),[-2.1,9.9,-1.7],[2.1,16.9,1.5]]]){
 const [P,I]=mesh(f,lo,hi,.032),[S,err]=MeshoptSimplifier.simplify(I,P,3,66000,.004),[remap,count]=MeshoptSimplifier.compactMesh(S),p=new Float32Array(count*3),n=new Int8Array(count*3),c=new Uint8Array(count*4);
 for(let i=0;i<remap.length;i++){const t=remap[i];if(t===0xffffffff)continue;const [x,y,z]=[P[i*3],P[i*3+1],P[i*3+2]],e=.012;p.set([x,y,z],t*3);
  let a=f(x+e,y,z)-f(x-e,y,z),b=f(x,y+e,z)-f(x,y-e,z),d=f(x,y,z+e)-f(x,y,z-e);const l=hypot(a,b,d)||1;a/=l;b/=l;d/=l;n.set([a*127,b*127,d*127],t*3);
  // Occlusion from the field itself, plus darker grime in the folds.
  let o=1;for(const [r,w] of [[.05,2.4],[.14,1.3],[.35,.6],[.8,.25]])o-=max(0,r-f(x+a*r,y+b*r,z+d*r))*w;const g=Math.round(255*clamp(o,.12,1));c.set([g,g,g,255],t*4);}
 const doc=new Document(),buf=doc.createBuffer(),acc=(t,arr,norm=false)=>doc.createAccessor().setType(t).setArray(arr).setNormalized(norm).setBuffer(buf);
 const prim=doc.createPrimitive().setAttribute('POSITION',acc('VEC3',p)).setAttribute('NORMAL',acc('VEC3',n,true)).setAttribute('COLOR_0',acc('VEC4',c,true)).setIndices(acc('SCALAR',count<65536?new Uint16Array(S):S));
 doc.createScene().addChild(doc.createNode(name).setMesh(doc.createMesh().addPrimitive(prim)));await new NodeIO().write(`${out}/${name}.glb`,doc);console.log(name,'raw',I.length/3,'tris',S.length/3,'verts',count,'err',err);}
