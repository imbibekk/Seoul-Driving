import test from 'node:test';
import assert from 'node:assert/strict';
import {readFileSync,existsSync} from 'node:fs';
import {gunzipSync} from 'node:zlib';
import {Traffic} from '../src/traffic.ts';
import {gwanghwamunTrafficData} from '../src/gwanghwamun-drive.ts';
import {pilotLanes} from '../src/pilot-lanes.ts';
import {carryOnAll} from '../src/avenue-ends.ts';
import {AmbientTraffic} from '../src/ambient-traffic.ts';
import {unpackTile} from '../src/city-pack.ts';
const read=(f:string)=>JSON.parse(readFileSync(new URL('../public/data/'+f,import.meta.url),'utf8')),corridor=read('seoul-corridor.json'),core=read('gwanghwamun.json');
test('cars that reach the end of an avenue lane in view join the street traffic there, without a jump',()=>{
 const lanes=carryOnAll(pilotLanes(corridor,core.roads));
 for(const {route} of lanes){const e=route.points[route.points.length-1],b=route.points[route.points.length-2],l=Math.hypot(e[0]-b[0],e[1]-b[1]),street=new AmbientTraffic(0,(x,z)=>Math.abs(x)<700&&Math.abs(z)<900),roads=[];
  for(const dx of [-600,0,600])for(const dz of [-600,0,600]){const f=new URL(`../public/data/city/${Math.floor((e[0]+dx)/1000)}_${Math.floor((e[1]+dz)/1000)}.bin`,import.meta.url);if(existsSync(f))roads.push(...unpackTile(gunzipSync(readFileSync(f))).roads);}
  street.setRoads(roads,{x:e[0],z:e[1]});const p={x:e[0]-(e[0]-b[0])/l*5,z:e[1]-(e[1]-b[1])/l*5,yaw:Math.atan2(e[0]-b[0],b[1]-e[1])};
  assert.ok(street.adopt(p,6,1,false),`${route.id} ends at ${e.map(Math.round)}`);street.tick(1/60,[]);assert.ok(Math.hypot(street.cars[0].x-p.x,street.cars[0].z-p.z)<.6,route.id);}
});
test('the avenue traffic never jams for good',()=>{
 for(const seed of [17,18]){const t=new Traffic(gwanghwamunTrafficData(corridor),seed,carryOnAll(pilotLanes(corridor,core.roads)));t.handover=()=>true;const last=new Map<object,[number,number]>();let worst=0;
  for(let i=0;i<60*900;i++){t.tick(1/60,[],()=>true,()=>true);if(i%30)continue;for(const a of t.agents){const l=last.get(a);if(!a.active||!l||Math.abs(a.distance-l[0])>.5)last.set(a,[a.distance,i/60]);else worst=Math.max(worst,i/60-l[1]);}}
  assert.ok(worst<240,`seed ${seed}: ${worst} s`);}
});
