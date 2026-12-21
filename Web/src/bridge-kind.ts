import type {Road} from './city';
const NON_VEHICLE=new Set(['footway','path','pedestrian','cycleway','steps','bridleway','track']);
export const isVehicleRoad=(road:Road)=>!NON_VEHICLE.has(road.kind);
export const isDeckRoad=(road:Road)=>!!road.bridge&&isVehicleRoad(road);
