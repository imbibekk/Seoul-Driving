import {test} from 'node:test';
import assert from 'node:assert/strict';
import {readFileSync} from 'node:fs';
import {DriveKeys} from '../src/drive-keys';
import {BridgeDecks} from '../src/bridges';
import {Tunnels} from '../src/tunnels';
import {OpenRoads} from '../src/open-road';
import {Terrain} from '../src/terrain';
import {entersLane} from '../src/ambient-traffic';
import {Traffic,sample,bodyCircles,vehicleCircles,circlesOverlap} from '../src/traffic';
import {walkSegments} from '../src/streetscape';
import type {Road} from '../src/city';

test('a down and up before the next tick takes over immediately and brakes for one tick',()=>{
 const keys=new DriveKeys();let takeovers=0;
 for(const code of ['Space','KeyS','ArrowDown']){
  keys.press(code,()=>takeovers++);keys.delete(code);
  assert.equal(keys.brake(),true);assert.equal(keys.brake(),false);
 }
 assert.equal(takeovers,3);
 keys.press('Space',()=>{});keys.clear();assert.equal(keys.brake(),false);
 keys.press('KeyS',()=>{});assert.equal(keys.brake(),false);
 keys.press('KeyC',()=>takeovers++);assert.equal(takeovers,3);
});

test('a passing car cannot swing its rear across the braking path at a lane vertex',()=>{
 const path=[{x:0,z:0},{x:0,z:-3},{x:0,z:-6},{x:1,z:-9}];
 const q={x:3,z:-4,yaw:0};
 assert.equal(entersLane(q,false,path),false);
 assert.equal(entersLane({...q,yaw:.8},false,path),true);
 assert.equal(entersLane({...q,z:10},true,path),false);
});

test('a stopped leader can pull out of overlapping courtesy buffers without touching the player',()=>{
 const sim=new Traffic({version:1,nodes:{},edges:[],routes:[{id:'north',name:'세종대로',points:[[20,700],[20,100]],speed:11,level:0}]});
 const a=sim.agents[0];sim.agents=[a];a.active=true;a.distance=30;a.pose=sample(a.route,30);a.bus=false;a.speed=0;
 const guest={x:22.2,z:672,yaw:0},body=bodyCircles(guest);
 assert.ok(circlesOverlap(vehicleCircles(a.pose),vehicleCircles(guest)));
 for(let i=0;i<600;i++){
  sim.tick(1/60,vehicleCircles(guest),()=>true,()=>true,body);
  assert.ok(!circlesOverlap(bodyCircles(a.pose),body));
 }
 assert.ok(a.distance>35);
});

test('vehicles stay on their own bridge when two spans share a layer',()=>{
 const deck=new BridgeDecks(()=>0);
 const primary:Road={id:12,name:'',kind:'primary',width:10,oneway:true,bridge:true,layer:3,points:[[1000,2000],[1500,2000],[2000,2000]]};
 const short={...primary,id:13,points:[[1500,1980],[1500,2003],[1500,2020]]};
 deck.build([primary,short]);
 assert.ok(deck.laneDeck(1500,2003,primary)!>9);
 assert.ok(deck.laneDeck(1500,2003,short)!<1);
 assert.ok(deck.apart({x:1500,z:2003},primary,0));
 assert.equal(deck.apart({x:1500,z:2003},primary,7,undefined,undefined,true),false);
});

test('a surface street cannot unlock either side of the mapped Jongno tunnel',()=>{
 const read=(name:string)=>JSON.parse(readFileSync('public/data/seoul/'+name+'.json','utf8'));
 const terrain=new Terrain(read('terrain')),tunnels=new Tunnels(read('tunnels'),(x,z)=>terrain.height(x,z));
 const strip=tunnels.strips.find(s=>s.way===1497011731)!;
 const i=strip.points.findIndex(([x,z])=>Math.hypot(x+1115.25,z-161.31)<.2);
 assert.ok(i>=0);
 const [x,z,y]=strip.points[i],[u,v]=strip.points[i+1],len=Math.hypot(u-x,v-z);
 const open=new OpenRoads();
 open.update(()=>[{id:1,name:'',kind:'primary',width:16,oneway:true,points:[[x-20,z],[x+20,z]]}],{x,z},1);
 assert.equal(tunnels.wall({x,z},y,open),false);
 for(const sign of [-1,1]){
  const p={x:x+sign*(v-z)*3/len,z:z-sign*(u-x)*3/len};
  assert.ok(open.has(p));assert.ok(tunnels.wall(p,y,open));
  assert.equal(tunnels.wall(p,terrain.height(p.x,p.z),open),false);
 }
});

test('narrow residential edge trim never creates a pedestrian route',()=>{
 const r={id:1,name:'',width:6.4,kind:'residential',oneway:false,points:[[-22,0],[22,0]]};
 assert.equal(walkSegments([r],[],0,0).length,0);
 assert.ok(walkSegments([r],[],0,0,280,true).length>0);
});

test('a shop canopy cannot extend into an alley, including at the end of a wide bay',async()=>{
 const {awningFits}=await import('../src/architecture');
 const {RoadIndex}=await import('../src/road-index');
 const roads=new RoadIndex([{id:1,name:'',width:5.76,kind:'residential',oneway:false,points:[[-12,0],[12,0]]}],0,0);
 assert.ok(!awningFits(roads,0,1.8,1,0,3));
 assert.ok(!awningFits(roads,0,4,0,1,3));
 assert.ok(awningFits(roads,0,4,1,0,3));
});

test('straight three-lane road splits preserve the lane, even with traffic in the middle',async()=>{
 const {AmbientTraffic}=await import('../src/ambient-traffic');
 const road={id:1,name:'',width:9.6,lanes:3,kind:'primary',oneway:true,points:[[0,80],[0,0]]};
 const sim=new AmbientTraffic(12);
 sim.setRoads([road,{...road,id:2,points:[[0,0],[0,-80]]}],{x:0,z:0});
 const car=sim.cars.find(c=>c.lane.road.id===1&&c.lane.index===0)!;
 sim.cars=[car];
 const path=Array.from({length:20},(_,i)=>({x:0,z:10-i*2}));
 Object.assign(car,{s:79.99,x:3.2,z:.01,speed:10,bus:0,yaw:0});
 sim.tick(1/60,[{x:0,z:10,yaw:0,speed:12}],path);
 assert.equal(car.lane.road.id,2);
 assert.equal(car.lane.index,0);
 assert.ok(Math.abs(car.x-3.2)<.01);
});

test('a car changing lanes cannot slide across the street while stationary',async()=>{
 const {AmbientTraffic}=await import('../src/ambient-traffic');
 const sim=new AmbientTraffic(10);
 sim.setRoads([{id:1,name:'',width:9.6,lanes:3,kind:'primary',oneway:true,points:[[0,80],[0,-80]]}],{x:0,z:0});
 const car=sim.cars.find(c=>c.lane.index===0)!;
 sim.cars=[car];
 Object.assign(car,{s:80,x:-3.2,z:0,lat:3.2,speed:0,bus:0,yaw:0,changedAt:0});
 sim.tick(.05,[{x:-3.2,z:-5.9,yaw:0}]);
 assert.equal(car.x,-3.2);
 car.speed=12;sim.tick(.05,[]);
 assert.ok(car.x>-3.2&&car.x<=-3.2+1.65*.05+.00001);
});

test('a creeping crossing vehicle is anticipated to the side street mouth only',async()=>{
 const {AmbientTraffic}=await import('../src/ambient-traffic');
 const sim=new AmbientTraffic(2);
 sim.setRoads([{id:1,name:'',width:3.2,lanes:1,kind:'primary',oneway:true,points:[[-60,0],[0,0]]}],{x:0,z:0});
 const car=sim.cars[0];sim.cars=[car];
 Object.assign(car,{s:59,x:-1,z:0,yaw:Math.PI/2,speed:.4,bus:0});
 const p={x:2,z:11,speed:12,yaw:0};
 assert.ok(sim.hazards(p).some(c=>Math.abs(c.x-1.4)<.001));
 assert.ok(sim.hazards(p).every(c=>c.x<=1.4));
 assert.deepEqual(sim.hazards({...p,speed:0}),sim.circles(p));
 sim.apart=()=>true;
 assert.deepEqual(sim.hazards(p),[]);
});

test('a bus in the turning car clearance buffer can retreat but cannot creep closer',async()=>{
 const {closingGap}=await import('../src/ambient-traffic');
 const car=bodyCircles({x:0,z:0,yaw:0});
 const bus={x:6.54,z:0,yaw:-Math.PI/2};
 assert.equal(closingGap(bus,{...bus,x:6.5},true,car),true);
 assert.equal(closingGap(bus,{...bus,x:6.57},true,car),false);
 assert.equal(closingGap(bus,bus,true,car),false);
});

test('a crossing bus leaves room for the rear of a moving car to swing out',async()=>{
 const {AmbientTraffic}=await import('../src/ambient-traffic');
 const sim=new AmbientTraffic(3);
 sim.setRoads([{id:1,name:'',width:3.2,lanes:1,kind:'primary',oneway:true,points:[[60,1.6],[-60,1.6]]}],{x:0,z:0});
 const bus=sim.cars[0];sim.cars=[bus];
 Object.assign(bus,{s:53.24,x:6.76,z:1.6,lat:0,yaw:-Math.PI/2,speed:1,bus:1});
 const player={x:0,z:0,speed:4.5,yaw:0};
 sim.tick(.05,[player]);
 assert.equal(bus.x,6.76);
 assert.equal(bus.speed,0);
 sim.tick(.05,[{...player,z:-8}]);
 assert.ok(bus.x<6.76);
});

test('a slow side-street car cannot edge into the emergency braking path on the way to Hongdae',async()=>{
 const {crossesBrakingPath}=await import('../src/ambient-traffic');
 const player={x:0,z:0,speed:10,yaw:0};
 const before={x:-3.86,z:-5,yaw:Math.PI/2},next={...before,x:-3.84};
 assert.ok(crossesBrakingPath(before,next,false,player));
 assert.equal(crossesBrakingPath(next,before,false,player),false);
 assert.equal(crossesBrakingPath(before,next,false,{...player,z:-7}),false);
 assert.equal(crossesBrakingPath(before,next,false,{...player,z:20}),false);
 assert.equal(crossesBrakingPath({...before,x:-2},{...next,x:-1.98},false,player),false);
});
