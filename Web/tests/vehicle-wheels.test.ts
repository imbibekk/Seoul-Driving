import { test } from 'node:test';
import assert from 'node:assert/strict';
import { InstancedMesh, Matrix4, Scene } from 'three';
import { busAxles, sedanAxles, TrafficWheels, vehicleWheel, WheelMotion, wheelSteer } from '../src/vehicle-wheels';

function close(actual: number, expected: number, tolerance = 1e-6) {
  assert.ok(Math.abs(actual - expected) < tolerance, `${actual} should equal ${expected}`);
}

test('bus hubs keep their phase at a stop and retrace their rotation in reverse', () => {
  const motion = new WheelMotion(busAxles);
  motion.observe({ x: 0, z: 2, yaw: 0 }, 1);
  motion.observe({ x: 0, z: 1, yaw: 0 }, 2);
  motion.observe({ x: 0, z: 1, yaw: 0 }, 3);
  for (const angle of motion.spin) close(angle, -1 / busAxles.radius);
  motion.observe({ x: 0, z: 2, yaw: 0 }, 4);
  for (const angle of motion.spin) close(angle, 0);
  motion.observe({ x: 0, z: 12, yaw: 0 }, 5);
  motion.observe({ x: 0, z: 13, yaw: 0 }, 8);
  for (const angle of motion.spin) close(angle, 0);
});

test('inside and outside sedan wheels steer and roll on their own arcs', () => {
  const { halfTrack, radius, front, rear } = sedanAxles;
  const motion = new WheelMotion(sedanAxles);
  motion.advance(1, .09);
  for (const [index, x] of [-halfTrack, halfTrack].entries()) {
    const rearTravel = 1 - x * .09;
    close(-motion.spin[index * 2 + 1] * radius, rearTravel);
    close(-motion.spin[index * 2] * radius, Math.hypot(rearTravel, (rear - front) * .09));
    close(Math.tan(wheelSteer(.09, x, rear - front)), (rear - front) * .09 / rearTravel);
  }
});

test('swapping instance slots and crossing the wheel detail boundary preserve vehicle-specific motion', () => {
  const scene = new Scene(), wheels = new TrafficWheels(scene, 2, 0);
  const moving = {}, parked = {}, pose = (x:number,z:number) => ({x,z,yaw:0});
  const matrix = new Matrix4();
  wheels.reset();
  wheels.add(moving, pose(0, 0), matrix, false, 34 ** 2);
  wheels.add(parked, pose(2, 0), matrix, false, 34 ** 2);
  wheels.finish();
  wheels.reset();
  wheels.add(parked, pose(2, 0), matrix, false, 38 ** 2);
  wheels.add(moving, pose(0, -1), matrix, false, 38 ** 2);
  wheels.finish();
  const mesh = scene.getObjectByName('Traffic wheels sedan distant') as InstancedMesh;
  assert.equal(mesh.count, 8);
  const hub = new Matrix4();
  mesh.getMatrixAt(3, hub);
  close(hub.elements[5], 1);
  mesh.getMatrixAt(7, hub);
  close(hub.elements[5], Math.cos(-1 / sedanAxles.radius));
  close(hub.elements[6], Math.sin(-1 / sedanAxles.radius));
  wheels.reset();
  wheels.add(moving, pose(0, -1), matrix, false, 34 ** 2);
  wheels.finish();
  assert.equal(mesh.count, 4);
  wheels.reset();
  wheels.add(moving, pose(0, -1), matrix, false, 32 ** 2);
  wheels.finish();
  assert.equal(mesh.count, 0);
});

test('near and distant wheel geometry retain the same ground contact radius', () => {
  for (const kind of ['sedan', 'busFront', 'busRear'] as const) {
    const radius = kind === 'sedan' ? sedanAxles.radius : busAxles.radius;
    for (const compact of [true, false]) {
      const geometry = vehicleWheel(kind, compact);
      geometry.computeBoundingBox();
      close(geometry.boundingBox!.min.y, -radius);
      close(geometry.boundingBox!.max.y, radius);
    }
  }
});
