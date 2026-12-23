// Seated passengers and a driver, cut above the lap from the native figures as in the native bus.
// Usage: node bake_seated.mjs <folder with raw<i>.bin and Local<i>.png> ../public/models/bus-riders.glb ../public/materials/bus-riders.webp
import {readFileSync} from 'node:fs';import {Document,NodeIO} from '@gltf-transform/core';import {MeshoptSimplifier as Simp} from 'meshoptimizer';import sharp from 'sharp';
await Simp.ready;const [,,src,glb,atlas]=process.argv,CELL=768;
// model, height of the cut (m); the last one drives.
const CAST=[[0,.83],[1,.80],[4,.84],[5,.80],[7,.80],[0,.83]];
const doc=new Document(),buffer=doc.createBuffer(),scene=doc.createScene(),smooth=(x,a,b)=>{const t=Math.min(1,Math.max(0,(x-a)/(b-a)));return t*t*(3-2*t);};
CAST.forEach(([model,cut],k)=>{
 const raw=new Float32Array(readFileSync(`${src}/raw${model}.bin`).buffer.slice(0)),pts=[],uv=[],seen=new Map(),ix=[];
 for(let t=0;t<raw.length;t+=15){if(Math.min(raw[t+2],raw[t+7],raw[t+12])<cut)continue;
  for(let j=0;j<3;j++){const v=raw.subarray(t+j*5,t+j*5+5),key=v.join();let i=seen.get(key);if(i===undefined){seen.set(key,i=pts.length/3);pts.push(v[1],v[2],-v[0]);uv.push(v[3],v[4]);}ix.push(i);}}
 const n=pts.length/3;let top=0;for(let i=0;i<n;i++)top=Math.max(top,pts[i*3+1]);
 // Head centre over the origin, cut at zero.
 let hz=0,c=0;for(let i=0;i<n;i++)if(pts[i*3+1]>top-.22){hz+=pts[i*3+2];c++;}hz/=c;
 if(k===CAST.length-1){// Hands to the wheel: upper arms forward, elbows bent.
  const S=[top-.36,.03],E=[S[0]-.29,.03],rot=(y,z,at,a)=>{const u=y-at[0],f=-(z-at[1]);return [at[0]+u*Math.cos(a)+f*Math.sin(a),at[1]-(f*Math.cos(a)-u*Math.sin(a))];};
  for(let i=0;i<n;i++){const x=Math.abs(pts[i*3]);let y=pts[i*3+1],z=pts[i*3+2];const arm=smooth(x,.165,.215)*(1-smooth(y,top-.44,top-.30));if(arm<=0)continue;
   const fore=1-smooth(y,E[0]-.05,E[0]+.05);[y,z]=rot(y,z,E,1.05*fore*arm);[y,z]=rot(y,z,S,.70*arm);pts[i*3+1]=y;pts[i*3+2]=z;pts[i*3]*=1-.12*arm*fore;}}
 const pos=new Float32Array(pts);for(let i=0;i<n;i++){pos[i*3+1]-=cut;pos[i*3+2]-=hz;}
 // Smooth normals across texture seams.
 const weld=new Map(),id=new Uint32Array(n);for(let i=0;i<n;i++){const key=pts.slice(i*3,i*3+3).join();if(!weld.has(key))weld.set(key,weld.size);id[i]=weld.get(key);}
 const wn=new Float32Array(weld.size*3);for(let t=0;t<ix.length;t+=3){const P=ix.slice(t,t+3).map(i=>pos.subarray(i*3,i*3+3)),u=P[1].map((v,q)=>v-P[0][q]),w=P[2].map((v,q)=>v-P[0][q]),m=[u[1]*w[2]-u[2]*w[1],u[2]*w[0]-u[0]*w[2],u[0]*w[1]-u[1]*w[0]];for(let j=0;j<3;j++)for(let q=0;q<3;q++)wn[id[ix[t+j]]*3+q]+=m[q];}
 // Outward test: the figure is convex enough that normals point away from its axis on average.
 let sign=0;for(let i=0;i<n;i++)sign+=wn[id[i]*3]*pos[i*3]+wn[id[i]*3+2]*pos[i*3+2];sign=sign<0?-1:1;
 const nor=new Float32Array(n*3),attr=new Float32Array(n*5);for(let i=0;i<n;i++){const v=[0,1,2].map(q=>wn[id[i]*3+q]*sign),l=Math.hypot(...v)||1;for(let q=0;q<3;q++){nor[i*3+q]=v[q]/l;attr[i*5+q]=nor[i*3+q]*.3;}attr[i*5+3]=uv[i*2];attr[i*5+4]=uv[i*2+1];}
 let index=new Uint32Array(ix);if(sign<0)for(let t=0;t<index.length;t+=3)[index[t+1],index[t+2]]=[index[t+2],index[t+1]];
 const [out,err]=Simp.simplifyWithAttributes(index,pos,3,attr,5,[1,1,1,5,5],null,2800*3,.05,['Prune']),used=[...new Set(out)],map=new Map(used.map((v,i)=>[v,i])),pick=(a,w)=>new Float32Array(used.flatMap(v=>[...a.subarray(v*w,v*w+w)]));
 const col=k%3,row=k/3|0,tex=pick(new Float32Array(uv),2);for(let i=0;i<tex.length;i+=2){tex[i]=(col+tex[i])/3;tex[i+1]=(row+tex[i+1])/2;}
 const make=(type,a)=>doc.createAccessor().setType(type).setArray(a).setBuffer(buffer),prim=doc.createPrimitive().setAttribute('POSITION',make('VEC3',pick(pos,3))).setAttribute('NORMAL',make('VEC3',pick(nor,3))).setAttribute('TEXCOORD_0',make('VEC2',tex)).setIndices(make('SCALAR',new Uint16Array(out.map(v=>map.get(v)))));
 scene.addChild(doc.createNode('Seated'+k).setMesh(doc.createMesh('Seated'+k).addPrimitive(prim)));console.log(k,model,'tris',out.length/3,'verts',used.length,'err',err.toFixed(4),'sit',(top-cut).toFixed(2));
});
await new NodeIO().write(glb,doc);
const cells=await Promise.all(CAST.map(async([m],k)=>({input:await sharp(`${src}/Local${m}.png`).removeAlpha().resize(CELL,CELL).png().toBuffer(),left:k%3*CELL,top:(k/3|0)*CELL})));
await sharp({create:{width:CELL*3,height:CELL*2,channels:3,background:'#888'}}).composite(cells).webp({quality:84}).toFile(atlas);
