// Keep the low-detail boxes inexpensive, but give them the same floor plan and
// terrain datum as their full building when the player drives into a tile.
import {readFileSync,readdirSync,writeFileSync} from 'node:fs';
import {buildingWindowPlan} from '../src/window-lighting';
import {Terrain} from '../src/terrain';
import type {Building} from '../src/city';
const root=new URL('../public/data/',import.meta.url);
const read=(name:string)=>JSON.parse(readFileSync(new URL(name,root),'utf8'));
const terrain=new Terrain(read('seoul/terrain.json'));
const rows:number[][]=[];
const round=(x:number,scale:number)=>Math.round(x*scale)/scale;
for(const name of readdirSync(new URL('seoul/',root)).filter(n=>/^-?\d+_-?\d+\.json$/.test(n)).sort()){
 for(const b of read('seoul/'+name).buildings as Building[]){
  if(b.height<16||b.palace||['w914963586-0','w64989671-0'].includes(String(b.id)))continue;
  const xs=b.ring.map(p=>p[0]),zs=b.ring.map(p=>p[1]);
  const x0=Math.min(...xs),x1=Math.max(...xs),z0=Math.min(...zs),z1=Math.max(...zs);
  const ground=b.ring.map(([x,z])=>terrain.height(x,z)),base=Math.min(...ground);
  const height=b.height+Math.max(...ground)-base;
  const [key,datum,rate]=buildingWindowPlan(b,base,height);
  rows.push([round((x0+x1)/2,10),round((z0+z1)/2,10),round(x1-x0,10),round(z1-z0,10),b.height,key,round(datum,1000),round(rate,1e6)]);
 }
}
writeFileSync(new URL('seoul-skyline.json',root),JSON.stringify(rows));
console.log(rows.length,'distant building masses');
