// Bakes the native game's hand-built landmarks into public/models/landmarks/*.glb.
// Usage: node pack.mjs <Web folder> <work folder>      (needs clang++, @gltf-transform/{core,extensions,functions}, meshoptimizer)
import {execFileSync} from 'node:child_process';import fs from 'node:fs';import path from 'node:path';import {fileURLToPath} from 'node:url';import {createRequire} from 'node:module';
const [,,web,work]=process.argv,here=path.dirname(fileURLToPath(import.meta.url)),need=createRequire(path.join(work,'package.json')),load=async n=>import(need.resolve(n));
const {Document,NodeIO}=await load('@gltf-transform/core'),{ALL_EXTENSIONS}=await load('@gltf-transform/extensions'),{weld,meshopt}=await load('@gltf-transform/functions'),{MeshoptEncoder}=await load('meshoptimizer');
await MeshoptEncoder.ready;
const read=f=>JSON.parse(fs.readFileSync(path.join(web,'public/data',f))),tris=path.join(work,'landmark-tris');fs.mkdirSync(tris,{recursive:true});
// Outlines from the web map. The museum and KT West have no storey count there; the native register has 8 and 15.
const ids=new Map([['g46342-3',0],['g46347-4',0],['g46352-3',0],['w356392577-0',0],['r19696463-0',0],['g46650-4',0],['g47477-4',0],['w356219103-0',0],['w324258395-0',0],['141957171',8],['141957176',15]]),found=new Map();
for(const f of ['seoul/-4_0.json','seoul/-4_1.json','seoul/-4_2.json','gwanghwamun.json'])for(const b of read(f).buildings)if(ids.has(String(b.id)))found.set(String(b.id),b);
if(found.size!==ids.size)throw Error('A landmark outline is missing from the map');
const t=read('seoul/terrain.json'),lines=[[t.x0,t.z0,t.step,t.baseline,t.cols,t.rows].join(' '),t.values.join(' ')];
for(const [id,b] of found){let r=b.ring.map(p=>p.slice(0,2));const l=r.at(-1);if(r[0][0]===l[0]&&r[0][1]===l[1])r=r.slice(0,-1);if(r.reduce((s,p,i)=>{const q=r[(i+1)%r.length];return s+p[0]*q[1]-q[0]*p[1];},0)<0)r.reverse();lines.push([id,b.height,b.floors||ids.get(id),r.length,...r.flat()].join(' '));}
fs.writeFileSync(path.join(work,'landmark-input.txt'),lines.join('\n'));
// Both stadium signs are mirrored in the native source, so this bake compiles a corrected copy of that one file.
const native=path.resolve(web,'../Seoul/Source/Seoul/Private'),fixed=path.join(work,'landmark-fixed');let arena=fs.readFileSync(path.join(native,'MetroArena.inl'),'utf8');
for(const [from,to] of [['board-normal*.62,-axis,low+3.41','board-normal*.62,axis,low+3.41'],['sign+normal*.72,axis,z+19.97','sign+normal*.72,-axis,z+19.97']]){if(!arena.includes(from))console.warn('Stadium sign changed in the native source; check that it reads correctly');arena=arena.replace(from,to);}
fs.mkdirSync(fixed,{recursive:true});fs.writeFileSync(path.join(fixed,'MetroArena.inl'),arena);
execFileSync('clang++',['-std=c++20','-O2','-w','-I',fixed,'-I',native,'-I',here,path.join(here,'bake.cpp'),'-o',path.join(work,'landmark-bake')],{stdio:'inherit'});
execFileSync(path.join(work,'landmark-bake'),[path.join(work,'landmark-input.txt'),tris],{stdio:'inherit'});
// Native materials gathered into the few the browser draws.
const LIGHT=0,ACRYLIC=1,HERITAGE=2,METAL=3,DISPLAYS=4,PANE=5,RIBBON=6,PALACE=7,CIVIC=8,SCREEN=9,TEXT=10;
const linear=v=>Math.round(255*(v/255)**2.2),ferryGlass=new Set([0x688596,0x507181,0x587484].map(c=>[c>>16,c>>8&255,c&255].map(linear).join()));
const halls=new Set(['stimson','underwood','appenzeller']),out=path.join(web,'public/models/landmarks');fs.mkdirSync(out,{recursive:true});
const io=new NodeIO().registerExtensions(ALL_EXTENSIONS).registerDependencies({'meshopt.encoder':MeshoptEncoder});let total=0;
for(const file of fs.readdirSync(tris).filter(f=>f.endsWith('.tris')).sort()){
 const name=file.slice(0,-5),raw=fs.readFileSync(path.join(tris,file)),origin=[0,8,16].map(o=>raw.readDoubleLE(o)),count=raw.readInt32LE(24),groups=new Map();let at=28;
 const put=(kind,v)=>{let g=groups.get(kind);if(!g)groups.set(kind,g=[]);g.push(v);};
 for(let m=0;m<count;m++){const n=raw.readInt32LE(at);at+=4;
  for(let i=0;i<n;i++,at+=36){const f=j=>raw.readFloatLE(at+j*4),v={p:[f(0)-origin[0],f(1)-origin[1],f(2)-origin[2]],n:[f(3),f(4),f(5)],uv:[f(6),f(7)],c:[raw[at+32],raw[at+33],raw[at+34],255]};
   // The native build lays a clear pane over a tinted ribbon. One traced pane does both jobs here.
   let kind;
   if(m===PANE)kind=halls.has(name)||(name==='hyundai')?'glass':null;
   else if(m===RIBBON)kind=name==='church'||name==='hyundai'?'stained':'glass';
   else if(m===METAL)kind=(name.startsWith('ferry')||name==='guil-station')&&ferryGlass.has(v.c.slice(0,3).join())?'glass':'metal';
   else kind=m===LIGHT||m===ACRYLIC?'lamp':m===DISPLAYS?'shop':m===SCREEN?'screen':m===TEXT?'text':'stone';
   if(!kind)continue;
   // Shop windows carry their room in the colour: keep it as one of the four drawn interiors.
   if(kind==='shop'){const room=Math.round(v.c[2]/25.5)%4;v.uv=[(room+(1-v.uv[0]))/4,1-v.uv[1]];}
   if(kind==='text')v.uv[1]=v.uv[1]*8-4;
   put(kind,v);}}
 const doc=new Document(),buffer=doc.createBuffer(),scene=doc.createScene();
 for(const [kind,vs] of groups){const prim=doc.createPrimitive(),acc=(type,arr,norm=false)=>doc.createAccessor().setType(type).setArray(arr).setNormalized(norm).setBuffer(buffer);
  prim.setAttribute('POSITION',acc('VEC3',new Float32Array(vs.flatMap(v=>v.p)))).setAttribute('NORMAL',acc('VEC3',new Float32Array(vs.flatMap(v=>v.n))));
  if(['shop','screen','text'].includes(kind))prim.setAttribute('TEXCOORD_0',acc('VEC2',new Float32Array(vs.flatMap(v=>v.uv))));
  else if(kind!=='glass'&&kind!=='lamp')prim.setAttribute('COLOR_0',acc('VEC4',new Uint8Array(vs.flatMap(v=>v.c)),true));
  prim.setMaterial(doc.createMaterial(kind));scene.addChild(doc.createNode(kind).setMesh(doc.createMesh(kind).addPrimitive(prim)));}
 scene.setExtras({origin});await doc.transform(weld(),meshopt({encoder:MeshoptEncoder,level:'medium',quantizePosition:16,quantizeNormal:8,quantizeTexcoord:14}));
 const bytes=await io.writeBinary(doc);fs.writeFileSync(path.join(out,name+'.glb'),bytes);total+=bytes.length;console.log(name.padEnd(18),(bytes.length/1024).toFixed(0)+' KB',origin.map(v=>+v.toFixed(2)).join(' '),[...groups].map(([k,v])=>k+' '+v.length/3).join(', '));
}
console.log('total',(total/1048576).toFixed(2),'MB');
