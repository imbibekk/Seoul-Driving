import {obstacle,type Obstacle} from './simulation';
/**
 * Landmarks the native game models by hand (Seoul/Source/Seoul/Private/MetroPlaces*.inl, MetroVenue*.inl, MetroLandings.inl).
 * pipeline/landmarks bakes that code on this map's own outlines, so each model replaces one mapped building.
 */
export type NativeSite={name:string;x:number;z:number;ids:string[]};
const site=(name:string,x:number,z:number,...ids:string[]):NativeSite=>({name,x,z,ids});
export const NATIVE_SITES=[
 site('stimson',-3421,883,'g46342-3'),site('underwood',-3374,846,'g46347-4'),site('appenzeller',-3350,902,'g46352-3'),site('engineering',-3662,1460,'g46650-4'),
 site('yonsei-gate',-3546,1508),site('church',-3471,1650,'w324258395-0'),site('church-annex',-3435,1647,'g47477-4'),
 site('uplex',-3563,1919,'w356392577-0'),site('hyundai',-3633,1994,'r19696463-0'),site('books',-3525,2029,'w356219103-0'),site('sinchon-square',-3550,1892),
 site('museum',83,9,'141957171'),site('kt-west',77,206,'141957176'),site('climbing',10074,69,'w1324922781-0'),
 site('guil-station',-9602,8730,'r19442518-0'),
 site('stadium',-7019,624,'g1027-10','r9176866-0'),
 site('ferry-magok',-11739,-115,'w1418419406-0'),site('ferry-mangwon',-7264,2162,'w1418419420-0'),site('ferry-yeouido',-3750,5017,'w1441742055-0'),site('ferry-oksu',3614,3918,'w1418419418-0'),
 site('ferry-apgujeong',3482,5268,'w1418419409-0'),site('ferry-seoulforest',5640,4023,'w1458956838-0'),site('ferry-ttukseom',7894,5028,'w1418419412-0'),site('ferry-jamsil',9509,6148,'w1418419415-0')];
/** Models whose native code draws walls only; the roof deck comes from the mapped outline. */
export const FLAT_ROOFS=new Set(['uplex','hyundai','engineering','church-annex','books','museum','kt-west']);
const replaced=new Set(NATIVE_SITES.flatMap(s=>s.ids));
export const isNativeSite=(id:number|string)=>replaced.has(String(id));
const disc=(x:number,z:number,r:number)=>Array.from({length:12},(_,i)=>({x:x+r*Math.cos(i*Math.PI/6),z:z+r*Math.sin(i*Math.PI/6)}));
const wall=(ax:number,az:number,bx:number,bz:number,r:number)=>{const l=Math.hypot(bx-ax,bz-az),ux=(bx-ax)/l*r,uz=(bz-az)/l*r;return [{x:ax-ux-uz,z:az-uz+ux},{x:bx+ux-uz,z:bz+uz+ux},{x:bx+ux+uz,z:bz+uz-ux},{x:ax-ux+uz,z:az-uz-ux}];};
/** Solid street furniture that has no mapped building: siteObstacle in MetroPlaces.inl. */
const solids:[number,{x:number;z:number}[]][]=[
 [12,disc(-3493.663,1201.555,4.4)],[10,disc(-3550.429,1891.672,1.5)],[4,wall(-3551.497,1503.878,-3553.288,1510.835,.7)],[4,wall(-3539.886,1506.505,-3541.589,1513.507,.7)],
 [3,wall(-3564.158+.4,1501.696,-3564.078,1508.575,.4)],[3,wall(-3564.078,1508.575,-3567.06,1513.807,.4)],[3,wall(-3567.06,1513.807,-3571.542,1518.449,.4)],[3,wall(-3571.542,1518.449,-3582.518,1525.095,.4)],
 [3,wall(-3528.99,1505.135,-3527.94,1517.87,.45)],[3.5,wall(-3527.94,1517.87,-3522.187,1528.023,1.1)]];
export function nativeColliders([x0,z0,x1,z1]:number[],height:(x:number,z:number)=>number):Obstacle[]{
 return solids.filter(([,r])=>r[0].x>=x0&&r[0].x<x1&&r[0].z>=z0&&r[0].z<z1).map(([h,r])=>({...obstacle(r),height:height(r[0].x,r[0].z)+h}));}
