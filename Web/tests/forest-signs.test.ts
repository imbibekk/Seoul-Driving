import {test} from 'node:test';
import assert from 'node:assert/strict';
import {readFileSync,readdirSync} from 'node:fs';
import {forestPlacements} from '../src/tile-geometry';
import {Terrain} from '../src/terrain';
import {signStyle,type Poi} from '../src/storefronts';
import type {TileData} from '../src/streaming';

const flat=new Terrain({x0:-20000,z0:-20000,step:40000,cols:2,rows:2,values:[0,0,0,0],baseline:0});
const tile:TileData={key:'2_2',bounds:[2000,2000,3000,3000],buildings:[],roads:[{id:1,name:'',kind:'secondary',width:12,oneway:false,points:[[2000,2500],[3000,2500]]}],areas:[{kind:'wood',ring:[[2100,2100],[2900,2100],[2900,2900],[2100,2900]]},{kind:'water',ring:[[2700,2700],[2900,2700],[2900,2900],[2700,2900]]}]};
test('hillside forest fills mapped woodland but keeps roads, buildings and water clear',()=>{
 const collider={minX:2300,maxX:2360,minZ:2300,maxZ:2360,height:20};
 const f=forestPlacements(tile,flat,[collider]);assert.ok(f.length/5>1500,`dense woodland (${f.length/5})`);
 for(let i=0;i<f.length;i+=5){const [x,y,z,h,k]=f.slice(i,i+5);
  assert.ok(x>=2100&&x<=2900&&z>=2100&&z<=2900,'inside the wood');assert.ok(Math.abs(z-2500)>7,'off the carriageway');
  assert.ok(!(x>2298&&x<2362&&z>2298&&z<2362),'not inside a building');assert.ok(!(x>2700&&z>2700),'not in water');
  assert.equal(y,0);assert.ok(h>=7&&h<=14);assert.ok(k===0||k===1);}
 assert.ok(f.length<=2400*5,'bounded per tile');
 assert.equal(forestPlacements({...tile,areas:[]},flat,[]).length,0,'flat unmapped land stays open');
});
test('shop signs use brand colours for chains and category styles otherwise',()=>{
 assert.equal(signStyle('GS25 광화문점','convenience').fg,'#0a7cc1');assert.equal(signStyle('스타벅스 종로점','cafe').bg,'#00704a');
 assert.equal(signStyle('온누리약국','pharmacy').tag,'약국');assert.equal(signStyle('알 수 없음','nonsense').bg,'#334a61');
});
test('bundled storefront POIs are real named businesses (business register + OSM) inside their Seoul tiles, with floors',()=>{
 const dir=new URL('../public/data/seoul-pois/',import.meta.url),index:string[]=JSON.parse(readFileSync(new URL('index.json',dir),'utf8'));
 assert.deepEqual(new Set(index),new Set(readdirSync(dir).filter(f=>f!=='index.json').map(f=>f.replace('.json',''))));
 let total=0;for(const key of index){const [i,j]=key.split('_').map(Number),rows:Poi[]=JSON.parse(readFileSync(new URL(key+'.json',dir),'utf8'));total+=rows.length;
  for(const [x,z,name,cat] of rows){assert.ok(x>=i*1000&&x<(i+1)*1000&&z>=j*1000&&z<(j+1)*1000,`${key} ${name}`);assert.ok(name.length>0&&name.length<=18);assert.ok(cat.length>0);}}
 assert.ok(total>400000,String(total));
 const gangnam:Poi[]=JSON.parse(readFileSync(new URL('5_7.json',dir),'utf8'));assert.ok(gangnam.filter(p=>(p[4]??0)>=2).length>500,'upper-floor tenants in Gangnam');assert.ok(gangnam.some(p=>p[3]==='academy'),'학원');
});
import {blockNumber} from '../src/apartment-numbers';
test('apartment block numbers are read from mapped Korean block names',()=>{
 assert.equal(blockNumber('101동'),'101');assert.equal(blockNumber('제 102동'),'102');assert.equal(blockNumber('1203'),'1203');assert.equal(blockNumber('A동'),'A');assert.equal(blockNumber('가동'),'가');
 assert.equal(blockNumber('래미안 아파트'),null);assert.equal(blockNumber('12'),null);assert.equal(blockNumber(''),null);
});
