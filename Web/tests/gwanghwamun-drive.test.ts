import {palaceStopCentre,sajikStopZ} from '../src/sajik-junction.ts';
import {makeRouteRoadDetail} from '../src/route-road-detail.ts';
import {roadGeometry} from '../src/roads.ts';
import {PILOT_PIER,pilotEntranceColliders} from '../src/pilot-frontage.ts';
import {Terrain} from '../src/terrain.ts';
import * as T from 'three';
import {test} from 'node:test';
import assert from 'node:assert/strict';
import {readFileSync} from 'node:fs';
import {advance,type Vehicle} from '../src/simulation.ts';
import {gwanghwamunRoute,gwanghwamunTrafficData,driveProgress,updateDriveProgress,routeStart} from '../src/gwanghwamun-drive.ts';
import {worldColliders} from '../src/world.ts';
import {blocked,obstacle} from '../src/simulation.ts';
import {sample,makeRoute,vehicleCircles,circlesOverlap} from '../src/traffic.ts';
const idle={throttle:0,steer:0,brake:false};
test('opposite pedal brakes through zero before reversing',()=>{
 const s:Vehicle={x:100,z:100,yaw:0,speed:10};
 advance(s,{...idle,throttle:-1},2,[]);assert.equal(s.speed,0);
 advance(s,{...idle,throttle:-1},.2,[]);assert.ok(s.speed<0&&s.speed>-1);
});
test('service brake overrides throttle and cannot cross zero',()=>{
 for(const speed of [4,-4]){const s={x:100,z:100,yaw:0,speed};advance(s,{throttle:1,steer:0,brake:true},1,[]);assert.equal(Math.abs(s.speed),0);}
});
test('steering builds progressively and returns toward centre',()=>{
 const s:Vehicle={x:100,z:100,yaw:0,speed:10};advance(s,{...idle,steer:1},1/60,[]);
 assert.ok(s.steering!>0&&s.steering!<.06);const initial=s.steering!;
 advance(s,idle,.3,[]);assert.ok(s.steering!<initial*.2);
});
test('high-speed steering bounds lateral acceleration',()=>{
 const s:Vehicle={x:100,z:100,yaw:0,speed:24,steering:.52};const yaw=s.yaw;
 advance(s,{...idle,throttle:1,steer:1},1/60,[]);
 assert.ok(Math.abs(s.yaw-yaw)/(1/60)*s.speed<=5.51);
});
test('60 and 120 Hz produce matching acceleration and cornering',()=>{
 const run=(hz:number)=>{const s:Vehicle={x:100,z:100,yaw:0,speed:0};for(let i=0;i<hz*3;i++)advance(s,{...idle,throttle:1,steer:.2},1/hz,[]);return s;};
 const a=run(60),b=run(120);assert.ok(Math.hypot(a.x-b.x,a.z-b.z)<.001);assert.ok(Math.abs(a.yaw-b.yaw)<.001);
});
test('rotation sweep respects dynamic collision and rolls back pose',()=>{
 const s:Vehicle={x:100,z:100,yaw:0,speed:10,steering:.4};
 assert.ok(advance(s,{...idle,steer:1},.2,[],p=>p.yaw>.03));assert.ok(s.yaw<=.03);assert.equal(s.speed,0);
});
test('mapped pilot route stops behind the Sajik-ro crossing and clears core buildings',()=>{
 const data=JSON.parse(readFileSync(new URL('../public/data/seoul-corridor.json',import.meta.url),'utf8'));
 const map=JSON.parse(readFileSync(new URL('../public/data/gwanghwamun.json',import.meta.url),'utf8'));
 const route=gwanghwamunRoute(data)!;assert.ok(route);assert.ok(route.length>612&&route.length<614);
 assert.equal(routeStart(route).z,520);assert.equal(route.points.at(-1)![1],palaceStopCentre);
 const obstacles=worldColliders(map);
 for(let d=0;d<route.length;d+=2){const p=sample(route,d);assert.ok(!blocked(p,1.7,obstacles),`obstruction at ${d} m`);assert.ok(Math.abs(driveProgress(route,p).along-d)<.001);}
 assert.ok(driveProgress(route,{x:200,z:100}).distance>100);
});
test('a controlled drive follows the entire pilot route and stops at its end',()=>{
 const corridor=JSON.parse(readFileSync(new URL('../public/data/seoul-corridor.json',import.meta.url),'utf8'));
 const map=JSON.parse(readFileSync(new URL('../public/data/gwanghwamun.json',import.meta.url),'utf8'));
 const route=gwanghwamunRoute(corridor)!,s:Vehicle=routeStart(route),obstacles=worldColliders(map);
 let furthest=0;
 for(let i=0;i<90*60;i++){
  const progress=driveProgress(route,s),aim=sample(route,progress.along+10);
  const heading=Math.atan2(aim.x-s.x,s.z-aim.z),error=Math.atan2(Math.sin(heading-s.yaw),Math.cos(heading-s.yaw));
  const maxAngle=Math.min(.52,Math.atan(5.5*2.85/Math.max(1,s.speed*s.speed)));
  const steering=Math.max(-1,Math.min(1,Math.atan(2*2.85*Math.sin(error)/10)/maxAngle));
  const target=Math.min(11,Math.sqrt(Math.max(0,progress.remaining-1)*5));
  assert.equal(advance(s,{throttle:s.speed<target-.3?1:0,steer:steering,brake:s.speed>target+.3},1/60,obstacles),false);
  assert.ok(progress.distance<4,'must remain in the route lane');furthest=Math.max(furthest,progress.along);
  if(progress.remaining<3&&s.speed<.5)break;
 }
 assert.ok(furthest>route.length-3);assert.ok(s.speed<.5);
});

test('route progress recovers after a long detour and only a stopped driver can finish',()=>{
 const data=JSON.parse(readFileSync(new URL('../public/data/seoul-corridor.json',import.meta.url),'utf8')),route=gwanghwamunRoute(data)!;
 const off=updateDriveProgress(route,{x:200,z:300},20,10,true);assert.equal(off.checkpoint,20);
 const rejoin=updateDriveProgress(route,sample(route,200),off.checkpoint,10,true);assert.ok(rejoin.checkpoint>199);
 const end=sample(route,route.length-2);assert.equal(updateDriveProgress(route,end,200,10,true).arrived,false);
 assert.equal(updateDriveProgress(route,end,200,0,false).arrived,false);
 assert.equal(updateDriveProgress(route,end,200,0,true).arrived,true);
 const target=sample(route,route.length);
 assert.ok(target.z-2.35>sajikStopZ(target.x));
 for(const z of [-104,-98,-94])assert.equal(updateDriveProgress(route,{x:target.x,z},route.length,0,true).arrived,false);
 assert.equal(updateDriveProgress(route,{x:target.x+3.4,z:target.z},route.length,0,true).arrived,false);
});
test('AI and player have nonoverlapping northbound lanes through the pilot',()=>{
 const data=JSON.parse(readFileSync(new URL('../public/data/seoul-corridor.json',import.meta.url),'utf8')),player=gwanghwamunRoute(data)!,ai=gwanghwamunRoute(gwanghwamunTrafficData(data))!;
 // gwanghwamunRoute itself adds +1.6 m; undo that to inspect the AI's actual centreline.
 const aiLine=makeRoute({...ai,points:ai.points.map(([x,z])=>[x-1.6,z])});
 for(let d=0;d<player.length;d+=3)assert.equal(circlesOverlap(vehicleCircles(sample(player,d)),vehicleCircles(sample(aiLine,d)),.4),false);
});

test('road maintenance geometry sits above asphalt and below lane paint',()=>{
 const map=JSON.parse(readFileSync(new URL('../public/data/gwanghwamun.json',import.meta.url),'utf8'));
 const roads=roadGeometry(map.roads,()=>0),levels=(a:number[])=>a.filter((_,i)=>i%3===1),asphalt=levels(roads.asphalt).reduce((a,b)=>Math.max(a,b),-Infinity),paint=levels(roads.white).reduce((a,b)=>Math.min(a,b),Infinity);
 const detail=makeRouteRoadDetail(map.roads,()=>0);assert.ok(detail.userData.covers>5);assert.ok(detail.children.length<=5);
 for(const child of detail.children){const m=child as T.Mesh,p=m.geometry.getAttribute('position');for(let i=0;i<p.count;i++){assert.ok(p.getY(i)>asphalt);assert.ok(p.getY(i)<paint);}m.geometry.dispose();}
});
test('entrance piers match wall-local visual dimensions and block the projecting face',()=>{
 const building={id:196079106,type:'office',height:20,ring:[[80,0],[100,0],[100,30],[80,30]]};
 const road={id:1,name:'세종대로',kind:'primary',width:12.8,points:[[50,-10],[50,40]]};
 const piers=pilotEntranceColliders([building],[road]),pier=piers[0];
 assert.ok(Math.abs((pier.minX+pier.maxX)/2-87.3)<1e-8);
 assert.ok(Math.abs((pier.minZ+pier.maxZ)/2+PILOT_PIER.out)<1e-8);
 assert.ok(Math.abs(pier.maxX-pier.minX-PILOT_PIER.width)<1e-8);
 assert.ok(Math.abs(pier.maxZ-pier.minZ-PILOT_PIER.depth)<1e-8);
 const foot={x:87.3,z:-1.8},original=obstacle(building.ring.map(([x,z])=>({x,z})));
 assert.equal(blocked(foot,.45,[original]),false);assert.equal(blocked(foot,.45,[...piers,original]),true);
});
test('pilot road detail stays entirely within the actual terrain flattened area',()=>{
 const terrain=new Terrain(JSON.parse(readFileSync(new URL('../public/data/seoul/terrain.json',import.meta.url),'utf8')));
 for(let x=-56;x<=56;x+=7)for(let z=-107;z<=552;z+=7)assert.equal(Math.abs(terrain.height(x,z)),0);
});
