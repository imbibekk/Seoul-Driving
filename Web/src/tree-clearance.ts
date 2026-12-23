import type {Road} from './city';
import {isDeckRoad} from './bridge-kind';
import {RoadIndex, projectToRoad} from './road-index';
import {blocked, type Obstacle} from './simulation';

// Circumscribed radius protects even a rotated grate at a bend or junction.
export const TREE_GRATE_WIDTH = 1.24;
const grateRadius = TREE_GRATE_WIDTH / Math.SQRT2;
const trunkRadius = .5;
const curbAllowance = .32;

export class TreeClearance {
 private roads: RoadIndex;
 private buildings = new Map<string, Obstacle[]>();
 constructor(roads: Road[], obstacles: Obstacle[]) {
  this.roads = new RoadIndex(roads.filter(r => !isDeckRoad(r)), 0, 0, Infinity, true);
  for (const r of roads) if (!isDeckRoad(r)) for (const [x, z] of r.points) this.widen(x, z, r.width / 2 + 2);
  for (const obstacle of obstacles) {
   this.widen(obstacle.minX, obstacle.minZ, 2);this.widen(obstacle.maxX, obstacle.maxZ, 2);
   for (let x = Math.floor((obstacle.minX - grateRadius) / 64); x <= Math.floor((obstacle.maxX + grateRadius) / 64); x++) {
    for (let z = Math.floor((obstacle.minZ - grateRadius) / 64); z <= Math.floor((obstacle.maxZ + grateRadius) / 64); z++) {
     const key = x + '_' + z;
     let bin = this.buildings.get(key);
     if (!bin) this.buildings.set(key, bin = []);
     bin.push(obstacle);
    }
   }
  }
 }
 private extent = [Infinity, Infinity, -Infinity, -Infinity];
 private widen(x: number, z: number, margin: number) {
  const e = this.extent;
  e[0] = Math.min(e[0], x - margin);e[1] = Math.min(e[1], z - margin);
  e[2] = Math.max(e[2], x + margin);e[3] = Math.max(e[3], z + margin);
 }
 /** Whether anything indexed here could reach this point at all. */
 covers(x: number, z: number) {
  const e = this.extent;
  return x >= e[0] && z >= e[1] && x <= e[2] && z <= e[3];
 }
 allows(x: number, z: number, pit: number) {
  const radius = pit ? grateRadius : trunkRadius;
  for (const s of this.roads.near(x, z)) {
   if (projectToRoad(x, z, s).distance < s.road.width / 2 + radius + curbAllowance) return false;
  }
  const obstacles = this.buildings.get(Math.floor(x / 64) + '_' + Math.floor(z / 64));
  return !obstacles || !blocked({x, z}, radius, obstacles);
 }
}
