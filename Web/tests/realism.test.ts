import {test} from 'node:test';
import assert from 'node:assert/strict';
import {readFileSync} from 'node:fs';
import * as T from 'three';
import {RoadIndex,projectToRoad} from '../src/road-index';
import {Terrain} from '../src/terrain';
import {makeLandmarks,replacementHeight} from '../src/landmarks';
import type {Road} from '../src/city';
test('road index finds projected curb origins without distant street segments',()=>{
 const road:Road={id:1,name:'test',kind:'primary',width:12,oneway:false,points:[[-100,0],[100,0]]};
 const index=new RoadIndex([road,{...road,id:2,points:[[3000,0],[4000,0]]}],0,0);
 const segments=index.near(10,7);assert.equal(segments.length,1);const projected=projectToRoad(10,7,segments[0]);assert.ok(Math.abs(projected.x-10)<1e-8);assert.equal(projected.z,0);assert.equal(projected.distance,7);assert.equal(index.near(3000,0).length,0);
});
test('landmark meshes have finite geometry, a closed 555 m crown and matching replacement heights',async()=>{
 const data=JSON.parse(readFileSync(new URL('../public/data/landmarks.json',import.meta.url),'utf8'));
 const terrain=new Terrain({x0:-20000,z0:-20000,step:40000,cols:2,rows:2,values:[0,0,0,0],baseline:0});
 const group=await makeLandmarks(terrain,data);let max=0,crown=false;
 group.traverse(o=>{if(o instanceof T.Mesh){assert.ok(o.geometry);const p=o.geometry.getAttribute('position');for(let i=0;i<p.count;i++){assert.ok(Number.isFinite(p.getX(i))&&Number.isFinite(p.getY(i))&&Number.isFinite(p.getZ(i)));max=Math.max(max,p.getY(i));if(Math.abs(p.getX(i)-11086.765)<.01&&p.getY(i)===555)crown=true;}}});
 assert.ok(Math.abs(max-555)<.05);assert.ok(crown);assert.equal(replacementHeight('w914963586-0'),555);assert.equal(replacementHeight('w64989671-0'),252);assert.equal(replacementHeight('r16474080-0'),undefined,'N Seoul Tower retains the mapped low podium');
 group.traverse(o=>{if(o instanceof T.Mesh||o instanceof T.LineSegments)o.geometry.dispose();});
});
