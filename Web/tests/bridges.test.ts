import {test} from 'node:test';
import assert from 'node:assert/strict';
import {BridgeDecks,isDeckRoad} from '../src/bridges';
import type {Road} from '../src/city';
// A river 4 m below 6 m embankments, crossed by a 900 m bridge that OSM (and tile clipping) splits into three ways.
const ground=(x:number,z:number)=>Math.abs(z)<420?-4:6;
const way=(id:number,a:number,b:number,extra:Partial<Road&{bridge:boolean}>={}):Road&{bridge?:boolean}=>({id,name:'',kind:'primary',width:16,oneway:false,points:[[2000,a],[2000,b]],bridge:true,...extra});
test('a split river bridge becomes one deck that meets the ground at both ends and clears the water',()=>{
 const decks=new BridgeDecks(ground);decks.build([way(1,-450,-150),way(2,-150,150),way(3,150,450),way(4,450,700,{bridge:false})]);
 assert.ok(Math.abs(decks.deck(2000,-450)!-6)<.01&&Math.abs(decks.deck(2000,450)!-6)<.01,'meets the approach roads');
 const mid=decks.deck(2000,0)!;assert.ok(mid-(-4)>=15,`clears the river by ${mid+4} m`);
 for(const z of [-150,150]){const a=decks.deck(2000,z-.5)!,b=decks.deck(2000,z+.5)!;assert.ok(Math.abs(a-b)<.2,'no step where OSM ways join');}
 let prev=decks.deck(2000,-450)!;for(let z=-440;z<=450;z+=10){const y=decks.deck(2000,z)!;assert.ok(Math.abs(y-prev)/10<.12,`grade under 12 % at ${z}`);prev=y;}
 assert.equal(decks.deck(2000,600),undefined,'ordinary road is not a deck');assert.equal(decks.deck(2030,0),undefined,'off the deck');
});
test('short stream crossings barely rise; footbridges and the Gwanghwamun core are not decks',()=>{
 const decks=new BridgeDecks(()=>0);decks.build([{...way(5,0,24),points:[[3000,0],[3000,24]]},{...way(6,0,300,{kind:'footway'}),points:[[4000,0],[4000,300]]},{...way(7,-100,100),points:[[0,-100],[0,100]]}]);
 assert.ok(decks.deck(3000,12)!<1.5,'culvert');assert.equal(decks.deck(4000,150),undefined);assert.equal(decks.deck(0,0),undefined);
 assert.equal(isDeckRoad({...way(8,0,1),kind:'cycleway'}),false);assert.equal(isDeckRoad(way(9,0,1)),true);assert.equal(isDeckRoad({...way(10,0,1),bridge:false}),false);
});

test('overlapping Mapo decks keep their own asphalt heights and atlas arrival lane',async()=>{
 const {readFileSync}=await import('node:fs');
 const {Terrain}=await import('../src/terrain');
 const {nearestRoad,safeRoadSpawn}=await import('../src/atlas');
 const load=(file:string)=>JSON.parse(readFileSync(new URL('../public/data/seoul/'+file+'.json',import.meta.url),'utf8'));
 const atlas=load('manifest'),district=atlas.districts.find((d:any)=>d.name==='Mapo-gu');
 const start=nearestRoad(atlas,{x:district.center[0],z:district.center[1]});
 const roads:Road[]=[];
 for(let i=-8;i<=-6;i++)for(let j=0;j<=2;j++)roads.push(...load(i+'_'+j).roads);
 const arrival=safeRoadSpawn(roads,start,[],()=>true);
 assert.equal(arrival.roadId,start.roadId);assert.equal(arrival.deckLayer,1);
 const terrain=new Terrain(load('terrain')),decks=new BridgeDecks((x,z)=>terrain.height(x,z));decks.build(roads);
 const low=decks.deck(-6886,1330,0,1)!,high=decks.deck(-6886,1330,0,2)!;
 assert.ok(high-low>4);assert.equal(decks.deck(-6886,1330,0,undefined,low),low);
 assert.equal(decks.deck(-6886,1330,0,undefined,high),high);
});

test('Songpa-daero stays above Olympic-daero between sparse bridge points',async()=>{
 const {readFileSync}=await import('node:fs'),{gunzipSync}=await import('node:zlib');
 const {Terrain}=await import('../src/terrain.ts'),{unpackTile}=await import('../src/city-pack.ts');
 const t=new Terrain(JSON.parse(readFileSync('public/data/seoul/terrain.json','utf8')));
 const roads=['9_5','9_6','10_5','10_6','11_5','11_6'].flatMap(k=>unpackTile(gunzipSync(readFileSync('public/data/city/'+k+'.bin'))).roads);
 const deck=new BridgeDecks((x,z)=>t.height(x,z));deck.build(roads);
 const bridge=roads.find(r=>r.id===631732586)!;
 const at={x:10444.5,z:6093.4},lower=-24.57;
 assert.ok(deck.laneDeck(at.x,at.z,bridge)!-lower>6);
 assert.ok(deck.apart(at,bridge,lower,undefined,undefined,true));
 const worker=new BridgeDecks((x,z)=>t.height(x,z));worker.build(deck.sources);
 assert.equal(worker.laneDeck(at.x,at.z,bridge),deck.laneDeck(at.x,at.z,bridge));
});

test('the northbound Dongjak-daero ramp stays separate from the Isu cutting and rejoins at grade',async()=>{
 const {readFileSync}=await import('node:fs'),{gunzipSync}=await import('node:zlib');
 const {Terrain}=await import('../src/terrain.ts'),{unpackTile}=await import('../src/city-pack.ts');
 const {Tunnels}=await import('../src/tunnels.ts');
 const terrain=new Terrain(JSON.parse(readFileSync('public/data/seoul/terrain.json','utf8')));
 const ground=(x:number,z:number)=>terrain.height(x,z);
 const roads=['0_7','0_8','1_7','1_8'].flatMap(k=>unpackTile(gunzipSync(readFileSync('public/data/city/'+k+'.bin'))).roads);
 const tunnels=new Tunnels(JSON.parse(readFileSync('public/data/seoul/tunnels.json','utf8')),ground);
 const bridge=roads.find(r=>r.id===248405545)!;
 const lower=tunnels.wayFloor(675.01,8224.35,248405548)!;
 const deck=new BridgeDecks(ground);deck.build(roads);
 const at={x:672.91,z:8223.36};
 assert.ok(Number.isFinite(lower));
 const strip=tunnels.strips.find(s=>s.way===248405548)!;
 const original=JSON.parse(readFileSync('public/data/seoul/tunnels.json','utf8')).find((s:{way:number})=>s.way===strip.way);
 for(let i=0;i<strip.points.length;i++){
  const [px,pz,py]=strip.points[i],raw=original.points[i];
  assert.deepEqual([px,pz],raw.slice(0,2));
  if(i===0||i===strip.points.length-1)assert.equal(py,raw[2]);
  const over=deck.deck(px,pz,0,2,undefined,bridge.id);
  if(over!==undefined)assert.ok(over-py>strip.room);
  if(i){
   const [ax,az,ay]=strip.points[i-1];
   assert.ok(Math.abs(py-ay)<.1*Math.hypot(px-ax,pz-az));
   tunnels.own=()=>raw[2];
   if(over!==undefined)assert.ok(Math.abs(tunnels.floor(px,pz,ay)!-py)<.01);
  }
 }
 assert.ok(deck.laneDeck(at.x,at.z,bridge)!-lower>strip.room);
 assert.ok(deck.apart(at,bridge,lower));
 const [x,z]=bridge.points.at(-1)!;
 assert.ok(Math.abs(deck.laneDeck(x,z,bridge)!-ground(x,z))<.01);
 const worker=new BridgeDecks(ground);worker.build(deck.sources);
 assert.equal(worker.laneDeck(at.x,at.z,bridge),deck.laneDeck(at.x,at.z,bridge));
 // Adjacent flyovers carry the same layer number. A sample taken from
 // the wrong way made near-vertical triangles across the ramp and paint.
 let edges=0;
 for(const {arrays} of worker.parts().roads)for(const a of [arrays.asphalt,arrays.white,arrays.yellow]){
  for(let i=0;i<a.length;i+=9){
   if(Math.hypot(a[i]-675,a[i+2]-8224)>70)continue;
   for(let j=0;j<9;j+=3){
    const u=i+j,v=i+(j+3)%9;
    const run=Math.hypot(a[v]-a[u],a[v+2]-a[u+2]);
    assert.ok(Math.abs(a[v+1]-a[u+1])<.35*run+.04);
    edges++;
   }
  }
 }
 assert.ok(edges>1000);
});

test('Apgujeong ramp clears both the Olympic-daero traffic lane and its forecast at the crossing',async()=>{
 const {readFileSync}=await import('node:fs'),{gunzipSync}=await import('node:zlib');
 const {Terrain}=await import('../src/terrain.ts'),{unpackTile}=await import('../src/city-pack.ts');
 const terrain=new Terrain(JSON.parse(readFileSync('public/data/seoul/terrain.json','utf8')));
 const ground=(x:number,z:number)=>terrain.height(x,z);
 const roads=['4_4','5_4','4_5','5_5'].flatMap(k=>unpackTile(gunzipSync(readFileSync('public/data/city/'+k+'.bin'))).roads);
 const deck=new BridgeDecks(ground);deck.build(roads);
 const ramp=roads.find(r=>r.id===59079487)!,under=roads.find(r=>r.id===46676451)!;
 assert.equal(under.layer,0);assert.equal(ramp.layer,2);
 const car={x:4851.9031,z:4511.3035},crossing={x:4851.4752,z:4508.4274};
 const roadY=ground(car.x,car.z);
 assert.ok(deck.apart(crossing,ramp,roadY,undefined,car));
 assert.ok(deck.apart(crossing,ramp,roadY,undefined,car,true));
 const worker=new BridgeDecks(ground);worker.build(deck.sources);
 const point=(x:number,z:number)=>deck.laneDeck(x,z,ramp)!;
 for(let j=ramp.points.length-5;j<ramp.points.length;j++){
  const [x,z]=ramp.points[j],[u,v]=ramp.points[j-1];
  assert.ok(Math.abs(point(x,z)-point(u,v))<=Math.hypot(u-x,v-z)*.115+.01);
  assert.ok(Math.abs(worker.laneDeck(x,z,ramp)!-point(x,z))<.01);
 }
 const [x,z]=ramp.points.at(-1)!;
 assert.ok(Math.abs(point(x,z)-ground(x,z))<.01);
 assert.equal(deck.apart({x,z},ramp,ground(x,z)),false);
});
