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
  for (const obstacle of obstacles) {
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
 allows(x: number, z: number, pit: number) {
  const radius = pit ? grateRadius : trunkRadius;
  for (const s of this.roads.near(x, z)) {
   if (projectToRoad(x, z, s).distance < s.road.width / 2 + radius + curbAllowance) return false;
  }
  const obstacles = this.buildings.get(Math.floor(x / 64) + '_' + Math.floor(z / 64));
  return !obstacles || !blocked({x, z}, radius, obstacles);
 }
}
