import test from 'node:test';
import assert from 'node:assert/strict';
import {readFileSync,readdirSync} from 'node:fs';
import {gunzipSync} from 'node:zlib';
import {parkingSpots,routeLane} from '../src/parked-cars.ts';
import {unpackTrip} from '../src/trip-pack.ts';
import {unpackTile} from '../src/city-pack.ts';
test('no parked car stands in the autopilot lane of any of the 286 routes, and most of the kerb stays occupied',()=>{
 const root=new URL('../public/data/',import.meta.url),cars=new Map<string,{x:number;z:number;yaw:number}[]>();
 for(const f of readdirSync(new URL('city/',root))){const t=unpackTile(gunzipSync(readFileSync(new URL('city/'+f,root))));for(const s of parkingSpots(t.roads,t.bounds[0]+500,t.bounds[1]+500,1e4,1e9)){const k=Math.floor(s.x/10)+'_'+Math.floor(s.z/10);let l=cars.get(k);if(!l)cars.set(k,l=[]);l.push(s);}}
 let routes=0,removed=0,beside=0;
 for(const f of readdirSync(new URL('trips/',root))){const {points}=unpackTrip(gunzipSync(readFileSync(new URL('trips/'+f,root)))),inLane=routeLane(points),near=new Set<{x:number;z:number;yaw:number}>();
  for(const p of points)for(let a=-1;a<2;a++)for(let b=-1;b<2;b++)for(const s of cars.get((Math.floor(p[0]/10)+a)+'_'+(Math.floor(p[1]/10)+b))??[])near.add(s);
  const left=[...near].filter(s=>!inLane(s));beside+=near.size;removed+=near.size-left.length;const bins=new Map<string,number[][]>();for(const s of left)for(const d of [-1.5,0,1.5]){const x=s.x+Math.sin(s.yaw)*d,z=s.z-Math.cos(s.yaw)*d,k=Math.floor(x/4)+'_'+Math.floor(z/4);let l=bins.get(k);if(!l)bins.set(k,l=[]);l.push([x,z]);}
  for(const p of points)for(let a=-1;a<2;a++)for(let b=-1;b<2;b++)for(const [x,z] of bins.get((Math.floor(p[0]/4)+a)+'_'+(Math.floor(p[1]/4)+b))??[])assert.ok(Math.hypot(x-p[0],z-p[1])>=1.95,f);
  routes++;}
 assert.equal(routes,286);assert.ok(removed>0&&removed<beside*.6,`${removed} of ${beside}`);
});
test('street traffic never drives into a waiting player',async()=>{
 const {AmbientTraffic}=await import('../src/ambient-traffic.ts'),{vehicleCircles,circlesOverlap}=await import('../src/traffic.ts');
 const tile=unpackTile(gunzipSync(readFileSync(new URL('../public/data/city/-4_1.bin',import.meta.url)))),traffic=new AmbientTraffic() as InstanceType<typeof AmbientTraffic>;
 traffic.setRoads(tile.roads,{x:-3500,z:1500});assert.ok(traffic.cars.length>10);let contacts=0,tries=0;
 for(let k=0;k<12;k++){const c=traffic.cars[k*3%traffic.cars.length],player={x:c.x+Math.sin(c.yaw)*16+Math.cos(c.yaw)*1.6,z:c.z-Math.cos(c.yaw)*16+Math.sin(c.yaw)*1.6,yaw:c.yaw,speed:0};
  if(circlesOverlap(vehicleCircles(player),traffic.circles()))continue;tries++;for(let i=0;i<60*20;i++){traffic.tick(1/60,[player]);if(circlesOverlap(vehicleCircles(player),traffic.circles())){contacts++;break;}}}
 assert.ok(tries>5);assert.equal(contacts,0);
});
test('every route keeps its measured height through the tunnels, inside their walls',async()=>{
 const {Tunnels}=await import('../src/tunnels.ts'),{Terrain}=await import('../src/terrain.ts');const read=(f:string)=>JSON.parse(readFileSync(new URL('../public/data/seoul/'+f,import.meta.url),'utf8'));
 const t=new Terrain(read('terrain.json')),ground=(x:number,z:number)=>t.height(x,z),tunnels=new Tunnels(read('tunnels.json'),ground),root=new URL('../public/data/trips/',import.meta.url);let deep=0;const lost=new Map<string,string>();
 for(const f of readdirSync(root)){const {points}=unpackTrip(gunzipSync(readFileSync(new URL(f,root))));let y=ground(points[0][0],points[0][1]);
  for(const p of points){y=tunnels.floor(p[0],p[1],y)??ground(p[0],p[1]);if(tunnels.at(p[0],p[1]).some(q=>q.covered&&Math.abs(q.floor-p[4])<.4)){deep++;if(Math.abs(y-p[4])>1.5||tunnels.blocks({x:p[0],z:p[1]},y)){const k=Math.round(p[0]/100)+','+Math.round(p[1]/100);if(!lost.has(k))lost.set(k,`${f} ${p[0].toFixed(0)},${p[1].toFixed(0)} at ${y.toFixed(1)} not ${p[4].toFixed(1)}`);}}}}
 assert.ok(deep>10000);assert.deepEqual([...lost.values()].slice(0,12),[]);
});
