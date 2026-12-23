// Writes the mapped arterials around the surveyed corridor, along which its traffic drives on: node --import tsx pipeline/avenue_ends.ts
import {readFileSync,writeFileSync,existsSync} from 'node:fs';import {gunzipSync} from 'node:zlib';import {unpackTile} from '../src/city-pack.ts';
const out=new Map<number,unknown>();
for(let i=-2;i<2;i++)for(let j=-2;j<2;j++){const f=`public/data/city/${i}_${j}.bin`;if(!existsSync(f))continue;
 for(const r of unpackTile(gunzipSync(readFileSync(f))).roads){if(r.bridge||(r.layer??0)!==0||!/^(primary|secondary|tertiary|trunk)$/.test(r.kind)||!r.points.some(p=>Math.abs(p[0])<1100&&Math.abs(p[1])<1300))continue;
  out.set(out.has(r.id)?r.id+out.size/1000:r.id,{id:r.id,kind:r.kind,oneway:r.oneway,width:r.width,points:r.points.map(p=>p.map(v=>Math.round(v*100)/100))});}}
writeFileSync('src/avenue-ends.json',JSON.stringify([...out.values()]));console.log(out.size,'roads');
