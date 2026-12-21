import type {Road} from './city';
export type RoadSegment={road:Road;ax:number;az:number;bx:number;bz:number;length:number;ux:number;uz:number};
/** Small spatial bins avoid scanning the entire streamed road network for each wall or prop. */
export class RoadIndex {
 private bins=new Map<string,RoadSegment[]>();
 constructor(roads:Road[],x:number,z:number,radius=420,includePaths=false){for(const road of roads){if(!includePaths&&['footway','path','pedestrian','cycleway','steps','bridleway'].includes(road.kind))continue;for(let i=1;i<road.points.length;i++){const [ax,az]=road.points[i-1],[bx,bz]=road.points[i],pad=road.width/2+24;if(Math.max(ax,bx)+pad<x-radius||Math.min(ax,bx)-pad>x+radius||Math.max(az,bz)+pad<z-radius||Math.min(az,bz)-pad>z+radius)continue;const length=Math.hypot(bx-ax,bz-az);if(length<.02)continue;const seg={road,ax,az,bx,bz,length,ux:(bx-ax)/length,uz:(bz-az)/length};for(let xx=Math.floor((Math.max(x-radius,Math.min(ax,bx))-pad)/64);xx<=Math.floor((Math.min(x+radius,Math.max(ax,bx))+pad)/64);xx++)for(let zz=Math.floor((Math.max(z-radius,Math.min(az,bz))-pad)/64);zz<=Math.floor((Math.min(z+radius,Math.max(az,bz))+pad)/64);zz++){const key=`${xx}_${zz}`,bin=this.bins.get(key)||[];bin.push(seg);this.bins.set(key,bin);}}}}
 near(x:number,z:number){return this.bins.get(`${Math.floor(x/64)}_${Math.floor(z/64)}`)||[];}
}
export function projectToRoad(x:number,z:number,s:RoadSegment){const t=Math.max(0,Math.min(1,((x-s.ax)*s.ux+(z-s.az)*s.uz)/s.length)),qx=s.ax+s.ux*s.length*t,qz=s.az+s.uz*s.length*t;return {x:qx,z:qz,distance:Math.hypot(x-qx,z-qz)};}
