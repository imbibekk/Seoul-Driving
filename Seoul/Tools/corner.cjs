// Geometry adapter for the local seoul-drive project. Read only its supplied models and map.
const fs=require('node:fs'),path=require('node:path'),crypto=require('node:crypto');
const ref=path.resolve(process.argv[2]),out=path.join(__dirname,'..');
const local=require('node:module').createRequire(path.join(ref,'package.json'));
const esbuild=local('esbuild'),T=local('three');
const source={};
function read(name){const b=fs.readFileSync(path.join(ref,name));source[name]=crypto.createHash('sha256').update(b).digest('hex');return b.toString()}
const data=JSON.parse(read('public/data/gwanghwamun.json'));
const mods=new Map();
function model(id){
 if(id==='three')return T;
 if(id==='./materials'||id==='./vegetation'||id==='./world-style')return {};
 if(mods.has(id))return mods.get(id).exports;
 if(!['./city','./kyobo-facade','./kyobo-lobby','./kyobo-entrance','./pilot-frontage','./facade-profile','./simulation','./gojong-layout','./gojong-pavilion','./road-index','./woldae'].includes(id))throw Error(id);
 const src=read('src/'+id.slice(2)+'.ts');
 let code=src;
 // The runtime supplies moving glass leaves, push rails and outer stiles.
 if(id==='./kyobo-lobby'){
  const lo=src.indexOf('for(const angle of [0,Math.PI/2])'),hi=src.indexOf('box(u,doorH+.48',lo);
  if(lo<0||hi<0)throw Error('Door layout changed');
  code=(src.slice(0,lo)+src.slice(hi)).split('\n').filter(l=>!l.includes('box(u+side*.68,1.34')&&!l.includes('box(u+side*1.30')&&!l.includes('box(u,1.34,doorR')).join('\n');
 }
 if(id==='./city')code="import * as T from 'three';import {mergeGeometries} from 'three/addons/utils/BufferGeometryUtils.js';"+src.slice(src.indexOf('export class Batch'),src.indexOf('function shape('));
 if(id==='./pilot-frontage')code="import {projectToRoad} from './road-index';"+src.slice(src.indexOf('export const PILOT_PIER'),src.indexOf('export function pilotFrontage'))+'\n'+src.match(/export function frontageFacesRoad[\s\S]*?\n}/)[0];
 const mod={exports:{}};mods.set(id,mod);
 const js=esbuild.transformSync(code,{loader:'ts',format:'cjs',target:'es2022'}).code;
 new Function('module','require',js)(mod,s=>s.startsWith('three/')?local(s):model(s));
 return mod.exports
}
const b=data.buildings,ky=b.find(x=>x.id===141957172),entry=model('./kyobo-entrance').kyoboEntrance(ky);
const groups=[model('./kyobo-facade').makeKyoboFacade(b,data.roads,false),model('./gojong-pavilion').makeGojongPavilion(b,false),new T.Group()];
const batch=new (model('./city').Batch)();
model('./woldae').buildWoldae(batch,new T.MeshStandardMaterial({color:0xcaad8b}));
batch.flush(groups[2]);
const board=entry.at(entry.start+entry.width*.50,1.96),corner=entry.at(0,0),ax=entry.at(1,0);
const panel=[board.x,board.z,ax.x-corner.x,ax.z-corner.z,entry.top*.8,entry.width*.45-.1,entry.top*.41-.08];
console.log('Kyobo',corner,entry.start,entry.width,panel,'Gojong',groups[1].position)
let words=[],stats=[];
const tri9=(p,i)=>[p.getX(i),p.getZ(i),p.getY(i)]
for(const [site,g] of groups.entries()){
 const totals=Object.create(null);g.updateMatrixWorld(true);
 let start=words.length;words.push(0);
 g.traverse(m=>{
  if(!m.isMesh)return;
  const geo=m.geometry.clone().applyMatrix4(m.matrixWorld),pos=geo.attributes.position,col=geo.attributes.color,idx=geo.index,mat=m.material;
  const type=mat.transparent?1:mat.isMeshBasicMaterial?2:mat.isMeshPhysicalMaterial?3:site==0&&mat.emissiveIntensity<.6&&mat.emissive.getHex()>0?4:0;
  const n=idx?idx.count:pos.count;
  totals[type]=(totals[type]||0)+n/3;
  for(let i=0;i<n;i+=3){
   const a=idx?idx.getX(i):i,c=idx?idx.getX(i+2):i+2,d=idx?idx.getX(i+1):i+1;
   const color=col?new T.Color().fromBufferAttribute(col,a):mat.color;
   words.push((type<<24)|color.getHex(),...tri9(pos,a),...tri9(pos,c),...tri9(pos,d));
  }
 });
 words[start]=(words.length-start-1)/10;
 stats.push(totals);console.log('site',site,words[start],totals)
}
const header=Buffer.alloc(32);header.writeInt32LE(0x434f5231);panel.forEach((v,i)=>header.writeFloatLE(v,4+i*4))
const body=Buffer.alloc(4*words.length);
let j=0;
for(const g of groups){
 const n=words[j];body.writeInt32LE(n,j++*4)
 for(let k=0;k<n*10;k++,j++){
  if(!Number.isFinite(words[j]))throw Error(j);
  if(k%10)body.writeFloatLE(words[j],4*j);else body.writeUInt32LE(words[j],4*j)
 }
}
fs.writeFileSync(path.join(out,'Content/Metro/Corner.bin'),Buffer.concat([header,body]));
fs.writeFileSync(path.join(out,'Reference/Metro/Corner.json'),JSON.stringify({source,stats,panel,posts:entry.colliders.map(c=>c.ring),pavilion:[groups[1].position.x,groups[1].position.z],map_ids:[141957172,1126008672,1126008677,1203377868]},null,2)+'\n')
