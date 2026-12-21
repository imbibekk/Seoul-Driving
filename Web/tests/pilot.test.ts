import test from 'node:test';
import assert from 'node:assert/strict';
import {readFileSync} from 'node:fs';
import {Pilot} from '../src/pilot.ts';
import {advance,BOUNDS} from '../src/simulation.ts';
const route=JSON.parse(readFileSync('public/trips/0-11.json','utf8'));
const input={throttle:0,steer:0,brake:false};
const car=()=>({x:route.points[0][0],z:route.points[0][1],yaw:-.035,speed:0});
test('controller yields to obstacles and manual override',()=>{
 const p=new Pilot(),s=car();p.begin(route,true);
 assert.ok(p.input(s,input,.05,[{x:s.x,z:s.z-4,radius:1}],1).brake);
 const manual={...input,steer:1};assert.equal(p.input(s,manual,.05,[],1),manual);assert.equal(p.auto,false);
});
test('Gwanghwamun to Yonsei, free road using actual vehicle dynamics',()=>{
 const p=new Pilot(),s=car();p.begin(route,true);Object.assign(BOUNDS,{minX:-30000,minZ:-30000,maxX:30000,maxZ:30000});
 for(let i=0;i<20000&&!p.arrived;i++)advance(s,p.input(s,input,.05,[],i*.05),.05,[]);
 assert.ok(p.arrived,JSON.stringify(p.result()));
});
