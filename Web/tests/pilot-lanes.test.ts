import test from 'node:test';
import assert from 'node:assert/strict';
import fs from 'node:fs';
import {pilotLanes} from '../src/pilot-lanes';
import {Traffic,vehicleCircles,circlesOverlap,sample,signalPhase,type CorridorData} from '../src/traffic';
import type {Road} from '../src/city';
const read=(s:string)=>JSON.parse(fs.readFileSync(new URL('../public/data/'+s,import.meta.url),'utf8'));
const data:CorridorData=read('seoul-corridor.json'),roads:Road[]=read('gwanghwamun.json').roads;
const lanes=pilotLanes(data,roads);

test('both lanes of each Jongno approach intersect their painted stop bar, with assigned curbside buses',()=>{
 const crossing=lanes.filter(l=>l.route.junction);
 assert.equal(crossing.length,8);
 for(const l of crossing){
  const j=l.route.junction!,p=sample(l.route,j.entry);
  assert.ok(j.exit-j.entry>35&&j.exit-j.entry<65);
  if(signalPhase(l.route)===0)assert.ok(p.z>445.5&&p.z<446.6||p.z>391.3&&p.z<392.1);
  else assert.ok(Math.abs(p.x+16)<.01||Math.abs(p.x-37)<.01);
 }
 for(const l of lanes.filter(l=>l.busSlots.length)){
  assert.ok(l.route.id.endsWith('lane-1')&&l.route.busStop&&l.route.busStop.distance<l.route.length);
 }
 assert.equal(lanes.filter(l=>l.route.busStop).length,3);
});

test('queues release in both directions and vehicles stay separated on the multi-lane pilot',()=>{
 const sim=new Traffic(data,17,lanes);let peakStopped=0,dwell=false,passedBus=false;
 const crossings=new Set<number>(),prev=new Map<number,number>();
 for(let i=0;i<1800;i++){
  sim.tick(.1,[],()=>false,()=>true);
  const near=sim.agents.filter(a=>a.active&&Math.hypot(a.pose.x-20,a.pose.z-420)<110);
  peakStopped=Math.max(peakStopped,near.filter(a=>a.speed<.25).length);
  for(const a of near){
   const j=a.route.junction,prior=prev.get(a.id);
   if(j&&prior!==undefined&&prior<j.exit&&a.distance>=j.exit)crossings.add(signalPhase(a.route));prev.set(a.id,a.distance);
  }
  for(const bus of sim.agents.filter(a=>a.active&&a.bus&&!a.served&&a.dwell>0)){
   dwell=true;
   if(sim.agents.some(a=>a.active&&!a.bus&&a.speed>2&&Math.abs(a.pose.yaw-bus.pose.yaw)<.2&&Math.hypot(a.pose.x-bus.pose.x,a.pose.z-bus.pose.z)<8))passedBus=true;
  }
  if(i%10===0){
   const active=sim.agents.filter(a=>a.active);
   for(const a of active)for(const b of active){
    if(a.id>=b.id||Math.abs(a.pose.z-b.pose.z)>12||Math.abs(a.pose.x-b.pose.x)>12)continue;
    assert.ok(!circlesOverlap(vehicleCircles(a.pose,a.bus),vehicleCircles(b.pose,b.bus)),`overlap ${a.id}/${b.id} at ${sim.time}`);
   }
  }
 }
 assert.ok(peakStopped>=6);assert.deepEqual([...crossings].sort(),[0,1]);assert.ok(dwell&&passedBus);
});

test('unknown or already off-centre ways keep one directed stream',()=>{
 const raw=data.routes.find(r=>r.name==='종로')!;
 const altered={...raw,points:raw.points.map(([x,z])=>[x+2,z])};
 const single=pilotLanes({...data,routes:[altered]},roads);
 assert.equal(single.length,1);assert.deepEqual(single[0].route.points,altered.points);
});

test('the northbound bus docks beyond the zebra while through traffic keeps its lane',()=>{
 const lane=lanes.find(l=>l.busRoute?.busStop?.arsId==='01118')!;
 const route=lane.busRoute!,stop=route.busStop!,parked=sample(route,stop.distance);
 const through=sample(lane.route,lane.route.busStop!.distance);
 const cross=read('seoul-street-features.json').find((f:(string|number)[])=>f[0]===-36361);
 const along=(parked.x-cross[2])*Math.sin(parked.yaw)-(parked.z-cross[3])*Math.cos(parked.yaw);
 assert.ok(along>9.5,'full bus body must clear the 6 m zebra');
 assert.ok(parked.x>through.x+1,'only the bus should ease towards the east curb');
 const sim=new Traffic(data,17,lanes);
 assert.ok(sim.agents.some(a=>a.bus&&a.route===route));
 assert.ok(sim.agents.some(a=>!a.bus&&a.route===lane.route));
 assert.ok(sim.agents.every(a=>a.bus||a.route!==route));
});

test('buses stay on the through lane inside the controlled intersection',()=>{
 for(const {route,busRoute} of lanes){
  if(!route.junction||!busRoute?.junction)continue;
  const a=route.junction,b=busRoute.junction;
  for(const t of [0,.25,.5,.75,1]){
   const car=sample(route,a.entry+(a.exit-a.entry)*t),bus=sample(busRoute,b.entry+(b.exit-b.entry)*t);
   assert.ok(Math.hypot(car.x-bus.x,car.z-bus.z)<.02);
  }
 }
});

test('a bus with clear road ahead can pull away when a neighbouring sedan touches its rear safety buffer',()=>{
 const sim=new Traffic(data,17,lanes);
 const bus=sim.agents.find(a=>a.bus&&a.route.name==='새문안로')!;
 const car=sim.agents.find(a=>!a.bus&&a.route.name===bus.route.name&&a.route.id.endsWith('lane-0'))!;
 // Recreate the original through-lane contact independently of the current bus service.
 bus.route=lanes.find(l=>l.route.name===bus.route.name&&l.laneIndex===1)!.route;
 for(const a of sim.agents)a.active=a===bus||a===car;
 for(const [a,x] of [[bus,18.862],[car,14.017]] as const){
  const j=a.route.junction!;
  let lo=j.entry,hi=j.exit;
  for(let i=0;i<22;i++){const d=(lo+hi)/2;if(sample(a.route,d).x<x)lo=d;else hi=d;}
  a.distance=lo;a.pose=sample(a.route,lo);a.speed=0;a.served=true;
  // Recreate the original skewed standstill poses at the mapped edge corner.
  // Normal traffic now steers continuously through this joint.
  const i=a.route.distances.findIndex(d=>d>=lo),p=a.route.points[i-1],q=a.route.points[i];
  a.pose.yaw=Math.atan2(q[0]-p[0],p[1]-q[1]);
 }
 const hull=(margin:number)=>circlesOverlap(vehicleCircles(bus.pose,true),vehicleCircles(car.pose),margin);
 assert.ok(hull(.22)&&!hull(.05));
 const start=bus.distance;
 for(let i=0;i<360;i++){sim.tick(1/60,[],()=>true,()=>true);assert.ok(!hull(0));}
 assert.ok(bus.distance>start+10&&car.pose.x>24);
});

test('Sajik traffic uses the three painted approaches and clears them on every simulated cycle',()=>{
 const sim=new Traffic(data,17,lanes),cases=sim.agents.filter(a=>a.route.sajik);
 const phases=new Set(cases.map(a=>a.route.sajik!.phase));
 assert.deepEqual([...phases].sort(),[0,1,2]);
 for(const a of cases){
  const j=a.route.sajik!;
  assert.ok(a.distance<j.entry-5||a.distance>j.exit+5);
  assert.ok(j.exit-j.entry>45&&j.exit-j.entry<100);
 }
 const exited=[0,0,0],prev=sim.agents.map(a=>a.distance);
 let cycles=0,longestStop=0,allRedHolds=0;
 for(let tick=0;tick<4800&&cycles<4;tick++){
  const oldClock=sim.sajikTime;
  sim.tick(.1,[],p=>tick>=240&&Math.hypot(p.x-18,p.z+94)<180,()=>true);
  if(Math.abs(sim.sajikTime-oldClock)<.000001){
   allRedHolds++;for(const phase of phases)assert.equal(sim.light(phase,'sajik'),'red');
  }
  const occupied=new Set<number>();
  for(const a of cases){
   const box=a.route.sajik!;
   if(a.active){
    if(prev[a.id]<box.exit&&a.distance>=box.exit)exited[box.phase]++;
    if(a.distance>box.entry+.15&&a.distance<box.exit){
     occupied.add(box.phase);longestStop=Math.max(longestStop,a.wait);
    }
   }
   prev[a.id]=a.distance;
  }
  assert.ok(occupied.size<=1,'conflicting approaches in the intersection');
  for(const phase of occupied)for(const other of phases)if(other!==phase)assert.equal(sim.light(other,'sajik'),'red');
  if(Math.floor(sim.sajikTime/78)>cycles){
   assert.ok(exited.every(n=>n>=6),exited.join(','));exited.fill(0);cycles++;
  }
 }
 assert.ok(allRedHolds>0);assert.equal(cycles,4);assert.ok(longestStop<5,String(longestStop));
});

import {BusBoarding,boardingFeet} from '../src/bus-boarding';
import {RoadIndex,projectToRoad} from '../src/road-index';

test('a rider waits on the pavement, crosses the open front door and stays on the departing bus',()=>{
 const sim=new Traffic(data,17,lanes);
 const bus=sim.agents.find(a=>a.bus&&a.route.busStop?.arsId==='01118')!;
 sim.agents=[bus];
 const stop=bus.route.busStop!,parked=sample(bus.route,stop.distance);
 const index=new RoadIndex(roads,parked.x,parked.z);
 const clear=(p:{x:number;z:number})=>index.near(p.x,p.z).every(s=>projectToRoad(p.x,p.z,s).distance>s.road.width/2+.38);
 const controller=new BusBoarding(sim.agents,clear);
 const rider=()=>controller.riders(parked,()=>0,()=>.33)[0];
 const local=()=>{
  const p=rider(),c=Math.cos(bus.pose.yaw),s=Math.sin(bus.pose.yaw),dx=p.x-bus.pose.x,dz=p.z-bus.pose.z;
  return {x:c*dx+s*dz,z:-s*dx+c*dz};
 };
 bus.distance=stop.distance-10;bus.pose=sample(bus.route,bus.distance);bus.speed=0;
 const waiting=rider();assert.equal(waiting.phase,'waiting');assert.ok(clear(waiting));
 assert.equal(waiting.base,.33);assert.equal(waiting.umbrella,1);
 let foldedAtCurb=false;
 const phases=new Set<string>();let docked:number|undefined,crossed=false,tapped=false,moved=false;
 for(let i=0;i<1350;i++){
  sim.tick(1/60,[],()=>true,()=>true);
  const p=rider(),q=local();phases.add(p.phase);assert.equal(p.seed,waiting.seed);
  assert.ok(p.umbrella>=0&&p.umbrella<=1);
  if(p.umbrella>0&&p.umbrella<1){assert.equal(p.phase,'waiting');assert.ok(clear(p));foldedAtCurb=true;}
  if(p.phase!=='waiting')assert.equal(p.umbrella,0);
  if(bus.dwell>0&&!bus.served){
   docked??=bus.distance;assert.equal(bus.distance,docked);
   if(q.x>1.0&&q.x<1.5){
    assert.ok(bus.dwell>.85&&bus.dwell<stop.dwell-.95&&Math.abs(q.z+4.13)<.27);
    crossed=true;
   }
   if(p.tap>.95){assert.ok(Math.abs(q.x-.46)<.02&&Math.abs(q.z+4.13)<.02);tapped=true;}
  }
  if(bus.served&&bus.distance>stop.distance+3){assert.ok(Math.abs(q.x-.12)<.01&&Math.abs(q.z+1.06)<.01);moved=true;break;}
 }
 assert.deepEqual(phases,new Set(['waiting','walking','tapping','aboard']));
 assert.ok(foldedAtCurb&&crossed&&tapped&&moved);
 bus.active=false;assert.ok(controller.riders(parked,()=>0,()=>.33).every(p=>p.busId===-1&&p.seed!==waiting.seed));
 bus.active=true;bus.served=true;bus.dwell=0;assert.ok(controller.riders(parked,()=>0,()=>.33).every(p=>p.busId===-1),'a bus that started beyond the stop carries no new boarder');
});

test('the same curb queue survives vehicle recycling and serves buses in arrival order',()=>{
 const sim=new Traffic(data,17,lanes),a=sim.agents.find(a=>a.bus&&a.route.busStop?.arsId==='01118')!;
 const parked=sample(a.route,a.route.busStop!.distance);
 const b={...a,id:a.id+1000,route:{...a.route,id:'another route at the same stop'}};
 const queue=new BusBoarding([a,b],()=>true),riders=()=>queue.riders(parked,()=>0,()=>.32);
 a.active=b.active=false;
 const [first,second]=riders();
 assert.equal(riders().length,2);
 b.active=true;b.pose=parked;b.dwell=.5;
 const firstBus=riders();
 assert.equal(firstBus.find(r=>r.busId===b.id)?.seed,first.seed);
 b.dwell=3.6;assert.ok(queue.readerAccepted(b));assert.ok(!queue.readerAccepted(a));
 b.dwell=10;b.served=true;
 const waiting=riders().find(r=>r.busId===-1)!;
 assert.equal(waiting.seed,second.seed);assert.equal(waiting.x,first.x);assert.equal(waiting.z,first.z);
 b.active=false;a.active=true;a.pose=parked;a.dwell=.5;
 assert.equal(riders().find(r=>r.busId===a.id)?.seed,second.seed);
 a.served=true;a.dwell=10;a.active=false;
 assert.equal(riders().length,0,'a new queue does not appear in view');
 queue.riders({x:parked.x+200,z:parked.z},()=>0,()=>.32);
 assert.equal(riders().length,2);assert.notEqual(riders()[0].seed,first.seed);
});

test('boarding shoes clear the sill individually and finish planted on the higher deck',()=>{
 for(const start of [2.3,2.72,3.15]){
  const curb=.32,deck=.69;
  let split=false;
  for(let i=0;i<=600;i++){
   const t=i/600,x=start+(.46-start)*t,base=curb+(deck-curb)*t;
   const shoes=boardingFeet(start,t,curb,deck,base).map(p=>({x:x+p.z,y:base+p.lift}));
   for(const foot of shoes)if(foot.x<=1.25)assert.ok(foot.y>=deck-.0001);
   if(shoes.some(f=>f.x>1.25&&Math.abs(f.y-curb)<.001)&&shoes.some(f=>f.x<1.25&&Math.abs(f.y-deck)<.001))split=true;
   if(i===600)for(const foot of shoes)assert.ok(Math.abs(foot.x-.46)<.001&&Math.abs(foot.y-deck)<.001);
  }
  assert.ok(split);
 }
});

test('signed pilot buses serve the municipal stop in the recorded direction',()=>{
 const services=new Map(lanes.flatMap(l=>l.busRoute?.busStop?.service?[[l.busRoute.busStop.service.number,l.busRoute] as const]:[]));
 assert.deepEqual([...services.keys()].sort(),['600','601','708']);
 const north=services.get('708')!,west=services.get('601')!;
 assert.equal(north.busStop?.arsId,'01118');
 assert.equal(west.busStop?.arsId,'01124');
 assert.equal(west.busStop?.featureId,-100048);
 const kt=sample(north,north.busStop!.distance),church=sample(west,west.busStop!.distance);
 assert.ok(Math.abs(kt.yaw)<.1&&kt.z>175&&kt.z<220);
 assert.ok(Math.sin(church.yaw)<-.9&&church.x< -340&&church.x> -395);
 assert.ok(north.points.at(-1)![0]<-400);
 assert.equal(lanes.some(l=>l.busRoute?.busStop?.arsId==='01762'),false);
});

test('the 600 fits the exit 6 turning lane and boards on the south sidewalk',async()=>{
 const {inJongnoRoad}=await import('../src/jongno-junction');
 const r=lanes.find(l=>l.busRoute?.slip)!.busRoute!,s=r.busStop!,merge=r.slip!.merge;
 assert.equal(s.service?.number,'600');assert.equal(s.arsId,'01120');assert.equal(r.junction,undefined);
 const bus=sample(r,s.distance),c=Math.cos(bus.yaw),sin=Math.sin(bus.yaw);
 const door={x:bus.x+1.25*c+4.13*sin,z:bus.z+1.25*sin-4.13*c};
 assert.ok(Math.abs(door.x+52.1)<.5&&door.z>445&&door.z<446.5);
 for(let d=8;d<merge;d+=.2){
  const p=sample(r,d),c=Math.cos(p.yaw),s=Math.sin(p.yaw);
  for(const x of [-1.25,1.25])for(const z of [-5.12,-2.84,0,3,5.1])
   assert.ok(inJongnoRoad(p.x+c*x-s*z,p.z+s*x+c*z),'body or tyre leaves asphalt at '+d.toFixed(1)+' m');
 }
 assert.ok(sample(r,merge+10).z>490);
});

test('the 600 waits behind the zebra for a pedestrian, then yields to merging traffic',()=>{
 const t=new Traffic(data,17,lanes),bus=t.agents.find(a=>a.route.slip)!,j=bus.route.slip!;
 const car=t.agents.find(a=>a.route.id===j.through&&!a.bus)!;
 for(const a of t.agents)a.active=a===bus;
 const move=(a:typeof bus,d:number,v=0)=>{a.active=true;a.distance=d;a.pose=sample(a.route,d);a.speed=v;};
 bus.served=true;move(bus,j.bar-16,3);
 const walker={x:-14.8,z:448.3,radius:.42};
 for(let i=0;i<400;i++)t.tick(.05,[walker],()=>true,()=>true);
 assert.ok(Math.abs(bus.distance-(j.bar-5.7))<.3&&bus.speed<.1);
 const join=sample(bus.route,j.merge);
 let priority=0;while(priority<car.route.length&&sample(car.route,priority).z<join.z-13)priority+=.25;
 move(bus,j.merge-28,2);move(car,priority,6);
 for(let i=0;i<100;i++){move(car,priority,6);t.tick(.05,[],()=>true,()=>true);}
 assert.ok(Math.abs(bus.distance-(j.merge-22))<.35);
 car.active=false;
 for(let i=0;i<300;i++)t.tick(.05,[],()=>true,()=>true);
 assert.ok(bus.distance>j.merge+5);
});
