// Which routes have a parked car standing in the autopilot's path? (npx tsx benchmark/tools/blocked-routes.mts)
import {readFileSync,readdirSync,existsSync} from 'node:fs';import {gunzipSync} from 'node:zlib';
import {parkingSpots} from '../../src/parked-cars';import {unpackTrip} from '../../src/trip-pack';import {unpackTile} from '../../src/city-pack';
const bins=new Map<string,[number,number,number][]>();let spots=0;
for(const f of readdirSync('public/data/city')){const t=unpackTile(gunzipSync(readFileSync('public/data/city/'+f)));for(const s of parkingSpots(t.roads,t.bounds[0]+500,t.bounds[1]+500,1e4,1e9)){spots++;for(const d of [-1.5,0,1.5]){const x=s.x+Math.sin(s.yaw)*d,z=s.z-Math.cos(s.yaw)*d,k=Math.floor(x/10)+'_'+Math.floor(z/10);bins.set(k,[...(bins.get(k)??[]),[x,z,.9]]);}}}
let blocked=0;const out:string[]=[];
for(const f of readdirSync('public/data/trips')){const r=unpackTrip(gunzipSync(readFileSync('public/data/trips/'+f)));const hits:number[]=[];
 for(const p of r.points){const i=Math.floor(p[0]/10),j=Math.floor(p[1]/10);let hit=false;for(let a=-1;a<2&&!hit;a++)for(let b=-1;b<2&&!hit;b++)for(const c of bins.get((i+a)+'_'+(j+b))??[])if(Math.hypot(c[0]-p[0],c[1]-p[1])<c[2]+1.05){hit=true;break;}if(hit&&(!hits.length||p[2]-hits.at(-1)!>8))hits.push(p[2]);}
 if(hits.length){blocked++;out.push(f.slice(0,-4)+' '+hits.slice(0,3).map(Math.round).join(',')+(hits.length>3?` (+${hits.length-3})`:''));}}
console.log(spots,'parked cars;',blocked,'of 286 routes have one in the path');console.log(out.filter(s=>/^(8-10|3-5|0-11) /.test(s)).join('\n'),'\n',out.slice(0,12).join(' | '));
