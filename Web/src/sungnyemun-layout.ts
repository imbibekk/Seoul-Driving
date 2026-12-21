/** Outer granite footprint and lower pavilion roof from the mapped OSM outlines
 * in tile -1_1, in the game's east/south metre coordinates. */
export const SUNGNYEMUN_ID='r10647050-0';
export const gateFrame={x:-144.82,z:1559.88,yaw:-Math.atan2(22.922,25.641),width:34.39,depth:21.55};
const partIds=new Set(['r10647048-0','r10647048-1','r10647049-0','r10647049-1','w767663127-0','w767663128-0']);
export function isSungnyemunPart(id:number|string){return partIds.has(String(id));}
