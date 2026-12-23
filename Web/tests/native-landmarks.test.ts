import test from 'node:test';
import assert from 'node:assert/strict';
import fs from 'node:fs';
import {NATIVE_SITES,nativeColliders} from '../src/native-sites.ts';
const tiles=fs.readdirSync('public/data/seoul').filter(f=>/^-?\d+_-?\d+\.json$/.test(f));
test('every native landmark has its model and replaces one building that is still on the map',()=>{
 const seen=new Map<string,{x:number;z:number}[]>(),wanted=new Set(NATIVE_SITES.flatMap(s=>s.ids));
 const scan=(file:string)=>{for(const b of JSON.parse(fs.readFileSync(file,'utf8')).buildings){const id=String(b.id);if(!wanted.has(id))continue;const n=b.ring.length;seen.set(id,[...(seen.get(id)??[]),{x:b.ring.reduce((s:number,p:number[])=>s+p[0],0)/n,z:b.ring.reduce((s:number,p:number[])=>s+p[1],0)/n}]);}};
 for(const f of tiles)scan('public/data/seoul/'+f);scan('public/data/gwanghwamun.json');
 for(const site of NATIVE_SITES){assert.ok(fs.statSync(`public/models/landmarks/${site.name}.glb`).size>10000,site.name);
  for(const id of site.ids)assert.equal(seen.get(id)?.length,1,`${site.name} ${id}`);
  if(site.ids.length){const p=seen.get(site.ids[0])![0];assert.ok(Math.hypot(p.x-site.x,p.z-site.z)<45,site.name);}}
});
test('the Yonsei gate stays open between its solid piers',()=>{
 const walls=nativeColliders([-4000,1000,-3000,2000],()=>0),blocked=(x:number,z:number)=>walls.some(o=>x>o.minX&&x<o.maxX&&z>o.minZ&&z<o.maxZ);
 assert.ok(walls.length>=9);for(let z=1500;z<=1516;z+=.5)assert.ok(!blocked(-3546.2-(z-1508)*.23,z),`gate blocked at ${z}`);
 assert.ok(blocked(-3493.7,1201.6));assert.ok(blocked(-3550.4,1891.7));
});

test('every map section has its border-yard file, and yards reach across the border',()=>{
 const base=new URL('../public/data/',import.meta.url),tiles=Object.keys(JSON.parse(fs.readFileSync(new URL('seoul/manifest.json',base),'utf8')).tiles);let rows=0;
 for(const key of tiles){const edges=JSON.parse(fs.readFileSync(new URL(`seoul-edges/${key}.json`,base),'utf8')) as [number,number,number[]][];rows+=edges.length;for(const [kind,,points] of edges)assert.ok([0,1,2].includes(kind)&&points.length>=2&&points.length%2===0,key);}
 assert.ok(rows>15000);
});
