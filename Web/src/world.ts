import {terraceRails} from './woldae';
import {KYOBO_ID,kyoboEntrance} from './kyobo-entrance';
import {isGojongPart,gojongColliders} from './gojong-layout';
import {pilotEntranceColliders} from './pilot-frontage';
import {obstacle,project,type Obstacle} from './simulation';
import type {MapData} from './city';
export const SEJONG=project(37.5729184,126.9769125);
export const YI=project(37.5709682,126.9769505);
export const SPAWN={x:24,z:220,yaw:0,speed:0};
export const PICKUP={x:-91,z:202};
export const DESTINATION={x:-39,z:-173};
export function boxObstacle(x:number,z:number,w:number,d:number,height:number):Obstacle{return {...obstacle([{x:x-w/2,z:z-d/2},{x:x+w/2,z:z-d/2},{x:x+w/2,z:z+d/2},{x:x-w/2,z:z+d/2}]),height};}
export function worldColliders(data:MapData){const colliders:Obstacle[]=data.buildings.filter(b=>!isGojongPart(b.id)&&b.type!=='shelter'&&b.id!==170199440).map(b=>({...obstacle((b.id===KYOBO_ID?kyoboEntrance(b)?.footprint:undefined)??b.ring.map(p=>({x:p[0],z:p[1]}))),height:b.height,holes:b.holes?.map(r=>r.map(p=>({x:p[0],z:p[1]})))}));
 // Match the stone gate piers to the three openings, not a solid footprint.
 const gx=-16.4,gz=-216.4;for(const [offset,width] of [[-20.7,6.6],[-7,7.2],[7,7.2],[20.7,6.6]])colliders.push(boxObstacle(gx+offset,gz,width,12,8));
 // Perimeter segments match the visible palace walls exactly.
 colliders.push(boxObstacle(-119.2,gz,157.6,2.5,4),boxObstacle(112.8,gz,210.4,2.5,4));
 colliders.push(boxObstacle(SEJONG.x,SEJONG.z,10,9,10),boxObstacle(YI.x,YI.z,10,9,17));
 colliders.push(...terraceRails);
 colliders.push(...gojongColliders(data.buildings));
 colliders.push(...pilotEntranceColliders(data.buildings,data.roads));
 return colliders;
}
