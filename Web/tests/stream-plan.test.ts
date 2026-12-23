import test from 'node:test';
import assert from 'node:assert/strict';
import {readFileSync,existsSync,readdirSync} from 'node:fs';
import {planTiles,chooseEvictions,tileDistance,DESKTOP_PLAN,PHONE_PLAN} from '../src/stream-plan.ts';
import {packTile,unpackTile,inflate} from '../src/city-pack.ts';
import {streamLimits} from '../src/streaming.ts';
const all=()=>true,still={vx:0,vz:0};
test('the tile under the player always comes first and unmapped tiles are never planned',()=>{
 const plan=planTiles({x:500,z:500},still,k=>k!=='1_0');
 assert.equal(plan[0].key,'0_0');assert.equal(plan[0].need,0);assert.ok(!plan.some(t=>t.key==='1_0'));
 assert.deepEqual(new Set(plan.map(t=>t.key)).size,plan.length);
});
test('driving fetches the tiles ahead sooner than those behind',()=>{
 const plan=planTiles({x:500,z:500},{vx:22,vz:0},all).map(t=>t.key);
 assert.ok(plan.indexOf('1_0')<plan.indexOf('-1_0'));assert.ok(plan.includes('2_0')||plan.indexOf('1_0')===1);
 assert.ok(planTiles({x:900,z:500},{vx:30,vz:0},all).some(t=>t.key==='2_0'));
});
test('a navigation route is followed round corners instead of straight on',()=>{
 const route=[[500,500],[950,500],[950,-900],[950,-2600]];
 const plan=planTiles({x:500,z:500},{vx:16,vz:0,route},all,PHONE_PLAN).map(t=>t.key);
 assert.ok(plan.includes('0_-1'));assert.ok(!plan.includes('2_0'));
 const far=planTiles({x:500,z:500},{vx:44,vz:0,route},all).map(t=>t.key);assert.ok(far.includes('0_-2'));
});
test('eviction respects the limits, takes the furthest first and never the streets in use',()=>{
 const p={x:500,z:500},plan=planTiles(p,still,all);
 const loaded=[['0_0',50],['1_0',50],['4_0',50],['-3_0',50],['2_0',50]] as [string,number][];
 assert.deepEqual(chooseEvictions(loaded,plan,p,{tiles:14,bytes:1e3,keep:1350}),['4_0','-3_0','2_0'].slice(0,3).filter(k=>tileDistance(k,p)>1350));
 const tight=chooseEvictions(loaded,plan,p,{tiles:1,bytes:1e3,keep:1350});assert.ok(!tight.includes('0_0'));assert.equal(tight.length,4);
 assert.ok(!chooseEvictions([['0_0',9e9]],plan,p,{tiles:14,bytes:1,keep:0}).length);
});
test('phones hold fewer tiles and use fewer workers',()=>{
 const phone=streamLimits(true,8,8),desk=streamLimits(false,12,8);
 assert.ok(phone.tiles<desk.tiles&&phone.bytes<desk.bytes&&phone.workers===1&&desk.workers>1);assert.equal(desk.plan,DESKTOP_PLAN);
});
const root=new URL('../public/data/',import.meta.url),json=(f:string)=>JSON.parse(readFileSync(new URL(f,root),'utf8'));
test('packages hold every mapped record of a tile exactly',async()=>{
 const keys=Object.keys(json('seoul/manifest.json').tiles);
 assert.equal(readdirSync(new URL('city/',root)).filter(f=>f.endsWith('.bin')).length,keys.length);
 for(const key of ['0_0','-10_1','8_3',keys[0],keys.at(-1)!]){
  const source=json(`seoul/${key}.json`),edges=new URL(`seoul-edges/${key}.json`,root),lots=existsSync(edges)?json(`seoul-edges/${key}.json`):[];
  const {edges:kept,...tile}=unpackTile(await inflate(new Uint8Array(readFileSync(new URL(`city/${key}.bin`,root)))));
  assert.deepEqual(tile,source,key);assert.deepEqual(kept??[],lots,key);
 }
});
test('values hundredths cannot hold survive packing',()=>{
 const tile={key:'0_0',bounds:[0,0,1000,1000],roads:[],areas:[],buildings:[{id:'w12-0',ring:[[1/3,-2.005],[1e-7,4],[5,6]],height:Math.PI,heightKnown:false,palace:false,type:'yes',color:'#fff'}]} as never;
 assert.deepEqual((unpackTile(packTile(tile)) as {buildings:unknown}).buildings,(tile as {buildings:unknown}).buildings);
});
test('every packed route reads back as its source, and damaged files are refused',async()=>{
 const {packTrip,unpackTrip}=await import('../src/trip-pack.ts'),routes=new URL('../public/trips/',import.meta.url),names=readdirSync(routes).filter(f=>/^\d+-\d+\.json$/.test(f));assert.equal(names.length,286);
 for(const f of names)assert.ok(existsSync(new URL('trips/'+f.replace('.json','.bin'),root)),f);
 for(const f of ['0-11.json','8-10.json','25-1.json']){const source=JSON.parse(readFileSync(new URL(f,routes),'utf8'),(_,v)=>v===0?0:v),zipped=new Uint8Array(readFileSync(new URL('trips/'+f.replace('.json','.bin'),root)));
  assert.deepEqual(unpackTrip(await inflate(zipped)),source,f);const bytes=packTrip(source);assert.throws(()=>unpackTrip(bytes.slice(0,-3)));assert.throws(()=>unpackTrip(new Uint8Array(20)));}
});
