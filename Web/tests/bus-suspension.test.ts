import test from 'node:test';
import assert from 'node:assert/strict';
import { Matrix4,Raycaster,Vector3 } from 'three';
import { BusSuspension,busStopPose } from '../src/bus-suspension';
import { busBodyOffset,busRoadMatrix,BUS_SILL_X,BUS_FLOOR_Y } from '../src/bus-road';
import { seoulBus } from '../src/seoul-bus';

test('the stationary bus lowers its entrance 65 mm while the opposite sill stays level',()=>{
 const body=busBodyOffset(new Matrix4(),undefined,busStopPose(4,10).kneel);
 const dropped=(x:number)=>BUS_FLOOR_Y-new Vector3(x,BUS_FLOOR_Y,-4.13).applyMatrix4(body).y;
 assert.ok(Math.abs(dropped(BUS_SILL_X)-.065)<.0001);
 assert.ok(Math.abs(dropped(-BUS_SILL_X))<.0001);
 assert.equal(busStopPose(4,10).door,1);
 assert.equal(busStopPose(9.05,10).door,0);
 assert.ok(busStopPose(9.05,10).kneel>.95);
 assert.deepEqual(busStopPose(10,10),{door:0,kneel:0});
 assert.deepEqual(busStopPose(0,0),{door:0,kneel:0});
});

test('the braking nose dip and outside lean respond to acceleration and settle at rest',()=>{
 for(const hz of [20,60,120]){
  const ride=new BusSuspension(),dt=1/hz;
  for(let i=0;i<hz;i++)ride.step(dt,4-2*i*dt,4-2*(i+1)*dt,i*.2*dt,(i+1)*.2*dt);
  assert.ok(ride.pitch.value<-.009&&ride.roll.value>.003);
  const m=busBodyOffset(new Matrix4(),ride);
  const point=(x:number,z:number)=>new Vector3(x,1,z).applyMatrix4(m).y;
  assert.ok(point(0,-4)<point(0,4));
  assert.ok(point(-1,0)<point(1,0));
  for(let i=0;i<hz*3;i++)ride.step(dt,0,0,.2,.2);
  assert.ok(Math.abs(ride.pitch.value)+Math.abs(ride.roll.value)<.000001);
 }
});

test('near bus doors and driver ride on the same body while axle axes stay on the street',()=>{
 const bus=seoulBus('#275e94',true,120,true);
 const body=bus.getObjectByName('Sprung bus body')!;
 const door=bus.getObjectByName('Bus front door')!;
 assert.equal(door.parent,body);
 bus.matrixAutoUpdate=false;
 busRoadMatrix(bus.matrix,300,600,.6,(x,z)=>.04*x-.025*z);
 bus.updateMatrixWorld(true);
 const axle=bus.matrixWorld.clone(),upright=door.getWorldPosition(new Vector3());
 busBodyOffset(body.matrix,undefined,1);
 bus.updateMatrixWorld(true);
 assert.ok(upright.y-door.getWorldPosition(new Vector3()).y>.063);
 assert.ok(bus.matrixWorld.equals(axle));
});

test('the entrance floor, nosing and standing aisle meet their modeled heights',()=>{
 const bus=seoulBus('#275e94',true,120,true);
 bus.userData.setDoors(1);
 bus.updateMatrixWorld(true);
 for(const [x,z,height] of [[1.20,-4.13,.350],[1.25,-4.13,.352],[0,-1.06,.350],[0,2.75,.770]]){
  const ray=new Raycaster(new Vector3(x,.96,z),new Vector3(0,-1,0));
  const hit=ray.intersectObject(bus,true)[0];
  assert.ok(hit&&Math.abs(hit.point.y-height)<.001,`floor at ${x}, ${z} is ${hit?.point.y}`);
 }
});
