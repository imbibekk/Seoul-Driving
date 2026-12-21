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
