import {test} from 'node:test';
import assert from 'node:assert/strict';
import {readFileSync} from 'node:fs';
import {Batch,hanokWalls,isHanok} from '../src/city';
test('Bukchon hanok lanes get tile-capped courtyard walls; a district with no hanok gets none',()=>{
 const tile=(k:string)=>JSON.parse(readFileSync(new URL(`../public/data/seoul/${k}.json`,import.meta.url),'utf8'));
 const walls=(d:any)=>hanokWalls(new Batch(),d.buildings.filter((b:any)=>b.ring.length>=3&&isHanok(b)),d.roads,()=>0);
 assert.ok(walls(tile('0_-1'))>500);assert.equal(walls(tile('4_8')),0);
});
