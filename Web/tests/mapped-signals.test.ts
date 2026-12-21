import test from 'node:test';
import assert from 'node:assert/strict';
import {Color,Matrix4,Vector3} from 'three';
import {AmbientTraffic} from '../src/ambient-traffic';
import {crossingControllers,mappedAspect,MappedLenses,type StreetFeature} from '../src/mapped-signals';
import type {Road} from '../src/city';

const street:Road={id:18,kind:'primary',name:'세종대로',oneway:true,width:7,lanes:2,points:[[0,0],[0,300]]};
const stop={road:18,x:0,z:150,dx:0,dz:1,id:70,axis:0,setback:5.95};

test('municipal crossings group deterministically without chaining all the way down a street',()=>{
 const rows:StreetFeature[]=[[101,'traffic_signals',0,0,''],[-1,'crossing',19,0,'traffic_signals'],[-2,'crossing',38,0,'traffic_signals'],[-3,'crossing',70,0,'traffic_signals'],[-4,'crossing',0,4,'marked']];
 const map=crossingControllers(rows);
 assert.equal(map.get(-1),101);assert.equal(map.get(-2),101);assert.equal(map.get(-3),-3);assert.equal(map.has(-4),false);
 assert.deepEqual(map,crossingControllers(rows.reverse()));
});

test('approaching drivers see one aspect, perpendicular approaches clear together, and the clock wraps',()=>{
 const mesh=new MappedLenses([{x:1,y:6,z:2,dx:0,dz:1,id:-70,axis:0},{x:2,y:6,z:3,dx:1,dz:0,id:-70,axis:1}]);
 const m=new Matrix4(),color=new Color();
 for(const [head,normal] of [[0,[0,0,-1]],[1,[-1,0,0]]] as const){
  mesh.getMatrixAt(head*3,m);assert.ok(new Vector3(0,0,1).transformDirection(m).distanceTo(new Vector3(...normal))<1e-5);
 }
 for(let t=-70;t<140;t+=.25){
  mesh.setTime(t);
  for(const axis of [0,1])for(const [i,aspect] of ['red','amber','green'].entries()){
   mesh.getColorAt(3*axis+i,color);assert.equal(Math.max(color.r,color.g,color.b)>.5,mappedAspect(t,-70,axis)===aspect);
  }
  assert.ok(mappedAspect(t,-70,0)==='red'||mappedAspect(t,-70,1)==='red');
 }
 assert.equal(mappedAspect(31,70,0),'amber');assert.equal(mappedAspect(34,70,0),'red');assert.equal(mappedAspect(34,70,1),'red');
});

test('red stops the bumper of both vehicle lengths across lane and tile refreshes then releases on green',()=>{
 for(const bus of [0,1]){
  const sim=new AmbientTraffic(2);sim.setRoads([street],{x:0,z:150});sim.setLocalStops([stop]);
  const car=sim.cars[0];sim.cars=[car];car.s=102;car.speed=8;car.bus=bus;sim.time=35;
  for(let i=0;i<420;i++)sim.tick(1/30,[]);
  assert.equal(car.speed,0);const expected=150-5.95-(bus?5.2:2.4)-.25;
  assert.ok(Math.abs(car.s-expected)<.02);
  sim.setRoads([street],{x:0,z:160});sim.setLocalStops([stop]);sim.tick(.05,[]);
  assert.equal(car.speed,0);assert.ok(Math.abs(car.s-expected)<.02);
  sim.time=70;for(let i=0;i<180;i++)sim.tick(1/30,[]);
  assert.ok(car.s>154);
 }
});

test('late amber clears the stop line and an elevated lane ignores surface signal nodes',()=>{
 const sim=new AmbientTraffic(2);sim.setRoads([street],{x:0,z:150});sim.setLocalStops([stop]);
 const car=sim.cars[0];sim.cars=[car];car.s=140;car.speed=7;car.bus=0;sim.time=33.9;
 for(let i=0;i<45;i++)sim.tick(1/30,[]);assert.ok(car.s>150);
 const bridge={...street,bridge:true,layer:1};
 sim.setSignals([{id:70,x:0,z:150}]);sim.setRoads([bridge],{x:0,z:150});sim.setLocalStops([stop]);
 assert.ok(sim.cars.every(c=>!c.lane.stops?.length));
});

test('the city facility register keeps adjacent junctions distinct and both sides of Sungnyemun together',async()=>{
 const {readFileSync}=await import('node:fs');
 const features:StreetFeature[]=JSON.parse(readFileSync(new URL('../public/data/seoul-street-features.json',import.meta.url),'utf8'));
 const ids=crossingControllers(features);
 assert.equal(ids.get(-37151),-1000625);assert.equal(ids.get(-37152),-1000625);
 assert.equal(ids.get(-37155),-1006479);assert.equal(ids.get(-38429),-1007087);
 for(const f of features)if(f[7])assert.equal(ids.get(f[0]),-1000000-f[7]);
});

test('moving to the free lane keeps a red signal in effect',()=>{
 const sim=new AmbientTraffic(2);sim.setRoads([street],{x:0,z:150});sim.setLocalStops([stop]);
 const car=sim.cars[0];sim.cars=[car];sim.time=36;car.bus=0;car.s=120;car.speed=2;sim.tick(0,[]);
 const lane=car.lane.index;sim.tick(.05,[{x:car.x,z:car.z+8}]);assert.notEqual(car.lane.index,lane);
 for(let i=0;i<380;i++)sim.tick(1/30,[]);
 assert.ok(Math.abs((150-5.95)-(car.s+2.4)-.25)<.02);assert.equal(car.speed,0);
});
