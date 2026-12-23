// Bakes the native game's walking people into public/models/people. Needs meshoptimizer and sharp.
// Usage: node bake_citizens.mjs <Seoul/Content> <folder of PNGs exported from Unreal> ../public/models/people [more.bin]
// more.bin holds models 2, 6 and 7 from walk_more_citizens.py; with it, only those are baked.
// Models 8 and up come from pose_townspeople.py's townspeople.bin.
// Each .bin: uint32 header length, JSON header, then aligned blocks: uv u16, near and far indices u16, and per frame x,y,z (1/12000 m) + octahedral normal, i16.
// Frames are stored as differences from the frame before, one component after another, and the file is gzipped.
import {readFileSync,writeFileSync,mkdirSync} from 'node:fs';import {MeshoptSimplifier as Simp} from 'meshoptimizer';import sharp from 'sharp';import {gzipSync} from 'node:zlib';
await Simp.ready;const [,,content,png,out,extra]=process.argv;mkdirSync(out,{recursive:true});
function reader(file){const b=readFileSync(file.startsWith('/')?file:content+'/'+file);let o=0;const take=(T,n)=>{const len=n*T.BYTES_PER_ELEMENT,v=new T(b.buffer.slice(b.byteOffset+o,b.byteOffset+o+len));o+=len;return v;};
 return {take,clip(){const [model,count,faces,frames]=take(Uint32Array,4),[stride]=take(Float32Array,1);return {model,count,faces,frames,stride,uv:take(Float32Array,count*2),tri:take(Uint16Array,faces*3),xyz:take(Int16Array,count*3*frames),nor:take(Int8Array,count*3*frames)};},left:()=>b.length-o};}
const walk=reader(extra??'StreetData/walk.bin'),[,clips]=walk.take(Uint32Array,3),bodies=[];for(let i=0;i<clips;i++)bodies.push(walk.clip());
const gearFile=reader('StreetData/gear.bin'),[,gears]=gearFile.take(Uint32Array,2),bags=[];for(let i=0;i<gears;i++)bags.push(gearFile.clip());
const rainFile=reader('Metro/rainwalk.bin'),[,rains]=rainFile.take(Uint32Array,2),rain=new Map();for(let i=0;i<rains;i++){const clip=rainFile.clip();rain.set(clip.model,{clip,hand:rainFile.take(Float32Array,99)});}
if(rainFile.left())throw Error('Unexpected rain data');
const KEEP=[...Array(16).keys()].map(i=>i*2).concat(32);// 16 walking frames, then standing
/** Faces do not survive thinning: lips fold over and loose eyeballs are pruned. Everything above the chin of models 8 and up is kept as made. */
function face(c){const n=c.count,H=c.xyz.subarray(3*32*n);let top=0;for(let i=0;i<n;i++)top=Math.max(top,H[i*3+2]);return Uint8Array.from({length:n},(_,i)=>H[i*3+2]>.865*top?1:0);}
function lod(c,target,cross){const locked=c.model>7&&!cross?face(c):null,all=new Uint32Array(c.tri),kept=[],loose=[];
 for(let t=0;t<all.length;t+=3)(locked&&locked[all[t]]&&locked[all[t+1]]&&locked[all[t+2]]?kept:loose).push(all[t],all[t+1],all[t+2]);const F=[32,0,8,16,24],n=c.count,p=new Float32Array(n*3),a=new Float32Array(n*14);
 for(let i=0;i<n;i++){for(let k=0;k<3;k++)p[i*3+k]=c.xyz[3*(32*n+i)+k]/12000;a[i*14]=c.uv[i*2];a[i*14+1]=c.uv[i*2+1];
  for(let f=1;f<5;f++)for(let k=0;k<3;k++)a[i*14+2+(f-1)*3+k]=(c.xyz[3*(F[f]*n+i)+k]-c.xyz[3*(32*n+i)+k])/12000;}
 // Texture islands are tiny. Up close their seams are kept exactly; far away triangles may cross them.
 const [ix,err]=Simp.simplifyWithAttributes(new Uint32Array(loose),p,3,a,14,[...(cross?[4,4]:[.35,.35]),...Array(12).fill(.25)],locked,Math.min(target*3,loose.length),.05,cross?['Permissive','Prune']:['Prune']);return [Uint32Array.from([...ix,...kept]),err];}
function pack(name,c,near,far,wet){
 const N=lod(c,near,false),R=lod(c,far,true),used=[...new Set([...N[0],...R[0]])].sort((a,b)=>a-b),map=new Map(used.map((v,i)=>[v,i])),n=used.length;
 const frames=wet?34:17,data=new Int16Array(frames*n*4);
 // Unreal: x forward, y right, z up. Web figures face -z with x to their right.
 const sets=[c,...(wet?[wet.clip]:[])];sets.forEach((s,k)=>KEEP.forEach((f,j)=>used.forEach((v,i)=>{const q=3*(f*c.count+v),o=((k*17+j)*n+i)*4;
  let x=s.nor[q+1],y=s.nor[q+2],z=-s.nor[q];const l=Math.abs(x)+Math.abs(y)+Math.abs(z)||1;x/=l;y/=l;z/=l;if(z<0){const t=x;x=(1-Math.abs(y))*(x<0?-1:1);y=(1-Math.abs(t))*(y<0?-1:1);}
  data[o]=s.xyz[q+1];data[o+1]=s.xyz[q+2];data[o+2]=-s.xyz[q];data[o+3]=(Math.round((x*.5+.5)*255)<<8|Math.round((y*.5+.5)*255))-32768;})));
 // Wind triangles to agree with the stored normals.
 const wind=ix=>{let good=0;for(let t=0;t<ix.length;t+=3){const P=k=>{const q=3*(32*c.count+ix[t+k]);return [c.xyz[q+1],c.xyz[q+2],-c.xyz[q]];},[A,B,C]=[P(0),P(1),P(2)],u=B.map((v,i)=>v-A[i]),w=C.map((v,i)=>v-A[i]),q=3*(32*c.count+ix[t]);
   good+=Math.sign((u[1]*w[2]-u[2]*w[1])*c.nor[q+1]+(u[2]*w[0]-u[0]*w[2])*c.nor[q+2]-(u[0]*w[1]-u[1]*w[0])*c.nor[q]);}
  const o=new Uint16Array(ix.length);for(let t=0;t<ix.length;t+=3){o[t]=map.get(ix[t]);o[t+1]=map.get(ix[t+(good<0?2:1)]);o[t+2]=map.get(ix[t+(good<0?1:2)]);}return o;};
 const uv=new Uint16Array(n*2);used.forEach((v,i)=>{uv[i*2]=c.uv[v*2]*65535;uv[i*2+1]=c.uv[v*2+1]*65535;});
 let top=0;for(let i=0;i<n;i++)top=Math.max(top,data[(16*n+i)*4+1]);
 const hand=wet&&KEEP.map(f=>[wet.hand[f*3+1],wet.hand[f*3+2],-wet.hand[f*3]].map(v=>+v.toFixed(4)));
 const near2=wind(N[0]),far2=wind(R[0]),head=Buffer.from(JSON.stringify({verts:n,frames,near:near2.length,far:far2.length,stride:+c.stride.toFixed(4),stature:top/12000,hand})),padded=Buffer.concat([head,Buffer.alloc((4-head.length%4)%4,32)]);
 const delta=new Int16Array(data.length);for(let k=0,o=0;k<4;k++)for(let f=0;f<frames;f++)for(let i=0;i<n;i++,o++){const q=(f*n+i)*4+k;delta[o]=data[q]-(f?data[q-n*4]:i?data[q-4]:0);}
 const blocks=[uv,near2,far2,delta].flatMap(v=>{const b=Buffer.from(v.buffer,v.byteOffset,v.byteLength);return [b,Buffer.alloc((4-b.length%4)%4)];}),size=Buffer.alloc(4);size.writeUInt32LE(padded.length);
 const all=gzipSync(Buffer.concat([size,padded,...blocks]),{level:9});writeFileSync(`${out}/${name}.bin`,all);console.log(name,'verts',n,'near',near2.length/3,N[1].toFixed(4),'far',far2.length/3,R[1].toFixed(4),'KB',all.length>>10,'stature',(top/12000).toFixed(2),wet?'rain':'');}
// The native masks of models 2, 6 and 7 stop at the shoulders, so their coats are found by colour.
async function cloth(i){
 const COAT={2:(r,g,b)=>(b-r-8)/20,6:(r,g,b)=>Math.min((r-b-18)/14,(40-(r-g))/8,(r-70)/30,((g-b)-8)/8),7:(r,g,b)=>Math.min((.5-g/(r+1))/.1,(r-45)/25,(r-g-22)/14)}[i];
 if(!COAT)return sharp(`${png}/Local${i}_Fabric_Masks.png`).resize(1024,1024).extractChannel(0).raw().toBuffer();
 const c=await sharp(`${png}/Local${i}.png`).removeAlpha().resize(1024,1024).raw().toBuffer(),m=Buffer.alloc(1024*1024);for(let k=0;k<m.length;k++)m[k]=255*Math.min(1,Math.max(0,COAT(c[k*3],c[k*3+1],c[k*3+2])));
 return sharp(m,{raw:{width:1024,height:1024,channels:1}}).median(5).extractChannel(0).raw().toBuffer();
}
/** Trousers: what is painted on the lower body and is neither skin, shoes nor coat. Returns the mask and its mean brightness. */
async function trousers(c,coat){
 const N=1024,m=Buffer.alloc(N*N),n=c.count,H=c.xyz.subarray(3*32*n);let top=0;for(let i=0;i<n;i++)top=Math.max(top,H[i*3+2]);
 const t=await sharp(`${png}/Local${c.model}.png`).removeAlpha().resize(N,N).raw().toBuffer();let sum=0,area=0;if(c.model===3)return {m,mean:1};
 for(let f=0;f<c.tri.length;f+=3){const v=[c.tri[f],c.tri[f+1],c.tri[f+2]],y=v.map(i=>H[i*3+2]/top);if(Math.max(...y)>.56||Math.min(...y)<.045)continue;
  const P=v.map(i=>[c.uv[i*2]*N,c.uv[i*2+1]*N]),[x0,x1]=[0,1].map(k=>k?Math.ceil(Math.max(...P.map(p=>p[0])))+1:Math.floor(Math.min(...P.map(p=>p[0])))-1),[y0,y1]=[0,1].map(k=>k?Math.ceil(Math.max(...P.map(p=>p[1])))+1:Math.floor(Math.min(...P.map(p=>p[1])))-1);
  const d=(P[1][0]-P[0][0])*(P[2][1]-P[0][1])-(P[1][1]-P[0][1])*(P[2][0]-P[0][0]);if(!d)continue;
  for(let q=Math.max(0,y0);q<=Math.min(N-1,y1);q++)for(let x=Math.max(0,x0);x<=Math.min(N-1,x1);x++){const X=x+.5-P[0][0],Y=q+.5-P[0][1],a=(X*(P[2][1]-P[0][1])-Y*(P[2][0]-P[0][0]))/d,b=(Y*(P[1][0]-P[0][0])-X*(P[1][1]-P[0][1]))/d;if(a<-.12||b<-.12||a+b>1.12)continue;
   const k=q*N+x,[r,g,z]=t.subarray(k*3,k*3+3),lin=e=>(e/255)**2.2;if(r-g>22||Math.min(r,g,z)>175||coat[k]>90||m[k])continue;m[k]=255;sum+=.3*lin(r)+.59*lin(g)+.11*lin(z);area++;}}
 return {m,mean:sum/Math.max(area,1)};
}
for(const c of bodies){const i=c.model;pack('person'+i,c,i>7?4200:8000,i>7?1500:2200,rain.get(i));
 if(i>7)continue; // dressed by dress_townspeople.py
 await sharp(`${png}/Local${i}.png`).removeAlpha().webp({quality:84}).toFile(`${out}/person${i}.webp`);
 await sharp(`${png}/Local${i}_nor_gl.png`).removeAlpha().resize(1024).webp({quality:82}).toFile(`${out}/person${i}-normal.webp`);
 // Red: cloth that takes the outfit tint. Green: roughness. Blue: trousers.
 const mask=await cloth(i),lower=await trousers(c,mask),surface=await sharp(`${png}/Local${i}_Surface_Masks.png`).resize(1024,1024).removeAlpha().raw().toBuffer({resolveWithObject:true});
 const ch=surface.info.channels,rgb=Buffer.alloc(1024*1024*3);for(let k=0;k<1024*1024;k++){rgb[k*3]=mask[k];rgb[k*3+2]=lower.m[k];rgb[k*3+1]=surface.data[k*ch+(ch>1?1:0)];}
 await sharp(rgb,{raw:{width:1024,height:1024,channels:3}}).webp({quality:85}).toFile(`${out}/person${i}-cloth.webp`);console.log('trousers',i,'mean',lower.mean.toFixed(4),'share',(lower.m.reduce((a,v)=>a+(v>0),0)/1024/1024).toFixed(3));}
if(!extra)bags.forEach((c,k)=>pack(`bag${k}-${c.model}`,c,Math.min(c.faces,1300),Math.min(c.faces,350)));
if(!extra)await sharp(`${png}/Carry.png`).removeAlpha().webp({quality:86}).toFile(`${out}/bags.webp`);
