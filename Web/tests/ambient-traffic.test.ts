import {test} from 'node:test';
import assert from 'node:assert/strict';
import {readFileSync} from 'node:fs';
import {AmbientTraffic,arterialLanes} from '../src/ambient-traffic';
import type {Road} from '../src/city';

const north:Road={id:1,name:'',kind:'primary',width:12,oneway:false,points:[[0,400],[0,-400]]};
const single:Road={...north,width:3.4,oneway:true};
test('two-way arterials carry both directions, each on the right-hand side',()=>{
 const lanes=arterialLanes([north,{...north,id:2,kind:'footway'},{...north,id:3,kind:'residential'}]);assert.equal(lanes.length,2);
 const sim=new AmbientTraffic(20);sim.setRoads([north],{x:0,z:0},1000);assert.ok(sim.cars.length>=10);
 for(const c of sim.cars){const headingNorth=Math.cos(c.yaw)>0;assert.ok(headingNorth?c.x>1:c.x<-1,`${c.x} ${c.yaw}`);}
});
test('cars queue without overlapping and stop for an obstacle in their lane',()=>{
 const sim=new AmbientTraffic(30);sim.setRoads([single],{x:0,z:0},1000);sim.cars=sim.cars.filter(c=>Math.abs(c.z+100)>12);
 for(let t=0;t<60*30;t++){sim.tick(1/60,[{x:0,z:-100}]);}
 const ordered=[...sim.cars].sort((a,b)=>a.s-b.s);for(let i=1;i<ordered.length;i++)if(ordered[i].lane===ordered[i-1].lane)assert.ok(ordered[i].s-ordered[i-1].s>4,'bumper gap');
 const blocked=sim.cars.filter(c=>c.z>-100&&c.z<-90);for(const c of blocked)assert.ok(c.speed<.5,'stopped behind the obstacle');
 assert.ok(!sim.cars.some(c=>Math.hypot(c.x,c.z+100)<5),'never drives into the obstacle');
});
test('ambient traffic stays out of the pilot core and is bounded on real Seoul tiles',()=>{
 const roads:Road[]=[];for(const k of ['7_8','7_9','8_8'])roads.push(...JSON.parse(readFileSync(new URL(`../public/data/seoul/${k}.json`,import.meta.url),'utf8')).roads);
 const sim=new AmbientTraffic(140,(x,z)=>Math.abs(x)<700&&Math.abs(z)<900);sim.setRoads(roads,{x:7600,z:8600});assert.ok(sim.cars.length>60&&sim.cars.length<=140,String(sim.cars.length));
 for(let t=0;t<600;t++)sim.tick(1/30,[]);for(const c of sim.cars){assert.ok(Number.isFinite(c.x)&&Number.isFinite(c.z));}
 const core=new AmbientTraffic(50,(x,z)=>Math.abs(x)<700&&Math.abs(z)<900);core.setRoads([north],{x:0,z:0});assert.equal(core.cars.length,0);
});
import {signalGreen} from '../src/ambient-traffic';
test('background cars stop before a red mapped signal and go on green',()=>{
 // Signal id 70 → zero offset. North–south (axis 0) is red between 31 s and 70 s.
 assert.equal(signalGreen(10,70,0),true);assert.equal(signalGreen(40,70,0),false);assert.equal(signalGreen(40,70,1),true);
 const sim=new AmbientTraffic(1);sim.setRoads([single],{x:0,z:0},1000);sim.setSignals([{id:70,x:0,z:-100}]);
 const car=sim.cars[0];car.s=300;car.lane=sim.cars[0].lane;sim.time=33;let minGap=Infinity;
 for(let t=0;t<60*20;t++){sim.tick(1/60,[]);if(sim.time>36&&sim.time<69)minGap=Math.min(minGap,car.z+100);}
 assert.ok(minGap>2,`stopped before the line (${minGap})`);
 for(let t=0;t<60*30;t++)sim.tick(1/60,[]);assert.ok(car.z<-110||car.lane!==sim.cars[0].lane||car.s<50,'proceeds after green');
});
import {laneCount} from '../src/ambient-traffic';
test('wide carriageways get several lanes and a held-up car overtakes in the free lane',()=>{
 assert.equal(laneCount(single),1);assert.equal(laneCount({...north,width:7,oneway:true}),2);assert.equal(laneCount(north),1);assert.equal(laneCount({...north,width:20}),3);
 const sim=new AmbientTraffic(2);sim.setRoads([{...north,width:7,oneway:true}],{x:0,z:0},1000);sim.cars=sim.cars.filter(c=>c.lane.index===0);assert.equal(sim.cars.length,1);
 const car=sim.cars[0];car.s=300;assert.ok(car.lane.offset<0,'kerb-side lane is right of the centreline');
 let overtook=false;for(let t=0;t<60*30&&!overtook;t++){sim.tick(1/60,[{x:1.75,z:-100}]);if(car.lane.index===1&&car.z<-105)overtook=true;assert.ok(Math.hypot(car.x-1.75,car.z+100)>2.5,'never hits the stopped vehicle');}
 assert.ok(overtook,'changes lane and passes the blocked lane');
});
test('city buses in route colours run among the cars with a longer following gap',()=>{
 const roads:Road[]=[];for(const k of ['7_8','7_9','8_8'])roads.push(...JSON.parse(readFileSync(new URL(`../public/data/seoul/${k}.json`,import.meta.url),'utf8')).roads);
 const sim=new AmbientTraffic(140);sim.setRoads(roads,{x:7600,z:8600});const buses=sim.cars.filter(c=>c.bus);assert.ok(buses.length>=3&&buses.length<sim.cars.length*.2,String(buses.length));
 for(const b of buses)assert.ok(b.bus>=1&&b.bus<=3);
 for(let t=0;t<900;t++)sim.tick(1/30,[]);const byLane=new Map<unknown,typeof sim.cars>();for(const c of sim.cars){const l=byLane.get(c.lane)||[];l.push(c);byLane.set(c.lane,l);}
 for(const list of byLane.values()){list.sort((a,b)=>a.s-b.s);for(let i=1;i<list.length;i++)if(list[i-1].bus||list[i].bus)assert.ok(list[i].s-list[i-1].s>6,'no car inside a bus');}
});

test('an ambient driver keeps a registration through tile refreshes and releases the brake on departure',()=>{
 const sim=new AmbientTraffic(1);sim.setRoads([single],{x:0,z:0},1000);
 const car=sim.cars[0],id=car.id;
 for(let i=0;i<160;i++)sim.tick(1/60,[]);
 assert.ok(car.speed>3&&!car.braking);
 sim.tick(1/60,[{x:car.x,z:car.z-6.5}]);
 assert.ok(car.braking);
 sim.setRoads([single],{x:0,z:30},1000);
 assert.equal(sim.cars[0].id,id);
 sim.tick(1/60,[]);
 assert.equal(car.braking,false);
});
test('a crawling pilot still sees traffic approaching on converging levels, a stopped pilot can release it',()=>{
 const sim=new AmbientTraffic(20);
 sim.setRoads([single],{x:0,z:0},1000);
 const c=sim.cars[0];sim.cars=[c];
 sim.apart=(_,preview)=>!preview;
 assert.ok(sim.hazards({x:c.x,z:c.z,speed:1.43}).length);
 assert.equal(sim.hazards({x:c.x,z:c.z,speed:0}).length,0);
 assert.equal(sim.circles().length,0,'preview does not change physical contact');
});
test('a bus starting a shallow merge reserves more than its stationary footprint',()=>{
 const sim=new AmbientTraffic(20);sim.setRoads([single],{x:0,z:0},1000);
 const c=sim.cars.find(q=>q.lane.length-q.s>5)!;sim.cars=[c];
 c.bus=true;c.speed=0;
 const p={x:c.x-2,z:c.z+5,yaw:.32,speed:7};
 assert.ok(sim.hazards(p).length>sim.circles().length);
 assert.equal(sim.hazards({...p,yaw:0}).length,sim.circles().length);
});
test('a crosswise 11m bus covers the gap from its centre to the approaching lane even under braking',()=>{
 const sim=new AmbientTraffic(20);sim.setRoads([single],{x:0,z:0},1000);
 const c=sim.cars.find(q=>q.lane.length-q.s>5)!;sim.cars=[c];
 c.bus=true;c.speed=0;
 // The player heads east and the bus faces north, its nose 2.2 m off the lane.
 const p={x:c.x-4,z:c.z-6.4,yaw:Math.PI/2,speed:1};
 assert.ok(sim.hazards(p).some(q=>Math.hypot(q.x-c.x,q.z-(c.z-4.2))<.01));
 assert.equal(sim.circles(p).length,5,'physical background fleet is unchanged');
});
