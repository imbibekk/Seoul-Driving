import type {Building} from './city';
import {facadeProfile} from './facade-profile';

export type WindowPlan=[number,number,number];

/** A stable footprint key is available even on a distant box with no building ID. */
export function footprintLightKey(x:number,z:number){
 const ix=Math.round(x*10),iz=Math.round(z*10);
 const hash=Math.imul(ix,73856093)^Math.imul(iz,19349663);
 return 1+((hash>>>0)%2039);
}

export function buildingWindowPlan(b:Building,base:number,height:number,typicalFloor=facadeProfile(b).floor):WindowPlan{
 let x0=Infinity,z0=Infinity,x1=-Infinity,z1=-Infinity;
 for(const [x,z] of b.ring){x0=Math.min(x0,x);z0=Math.min(z0,z);x1=Math.max(x1,x);z1=Math.max(z1,z);}
 const count=b.floors?Math.round(b.floors*height/b.height):0;
 const floors=count>0&&height/count>=2.4&&height/count<=6?count:Math.max(1,Math.round(height/typicalFloor));
 const homes=['apartments','residential','house','detached'].includes(b.type);
 return [footprintLightKey((x0+x1)/2,(z0+z1)/2)*(homes?-1:1),base+.3,floors/Math.max(.3,height-.3)];
}

/** Procedural interior radiance in linear space. One light schedule covers all
 * walls of a floor; suites and fitted partitions introduce variation along it. */
export const windowLightingGLSL=`
float windowHash(vec2 p){
 vec3 q=fract(vec3(p.xyx)*vec3(.1031,.1030,.0973));
 q+=dot(q,q.yzx+33.33);return fract((q.x+q.y)*q.z);
}
vec2 windowTangent(vec3 facadeNormal){
 // Pick a consistent tangent when opposite faces share a floor.
 vec2 tangent=normalize(vec2(facadeNormal.z,-facadeNormal.x)+vec2(.000001));
 if(tangent.x<-.0001||(abs(tangent.x)<.0001&&tangent.y<0.))tangent=-tangent;
 return tangent;
}
vec3 nightWindow(vec3 world,vec3 facadeNormal,vec3 plan,vec3 toEye){
 float key=abs(plan.x),home=step(plan.x,0.);
 vec2 tangent=windowTangent(facadeNormal);
 float along=dot(world.xz,tangent)/3.2;
 vec2 cell=vec2(along,(world.y-plan.y)*plan.z);
 vec2 grid=floor(cell),uv=fract(cell);
 float floorSeed=windowHash(vec2(key,grid.y)),building=windowHash(vec2(key,13.7));
 float run=mix(3.,7.,building),suite=windowHash(vec2(floor((grid.x+mod(key,5.))/run),grid.y+key));
 float room=windowHash(grid+vec2(key,11.));
 float working=step(.57+.16*building,floorSeed);
 float lit=mix(step(mix(.93,.19,working),suite)*step(.045,room),step(.66,room),home);
 float lamp=windowHash(vec2(key+grid.y,floor((grid.x+mod(key,5.))/run)));
 float warm=mix(step(.88,lamp)*.68,smoothstep(.25,.84,lamp),home);
 vec3 tint=mix(vec3(.82,.96,1.),vec3(1.,.72,.46),warm);
 // Back wall, suspended ceiling strip and a partition seen through the glass.
 float depth=1./max(.42,abs(dot(facadeNormal,toEye)));
 vec2 back=uv-vec2(dot(toEye.xz,tangent),toEye.y)*min(1.7,depth)*.18;
 float ceiling=smoothstep(.52,.79,back.y);
 float aa=max(.012,fwidth(cell.y));
 float strip=smoothstep(.77-aa,.77+aa,back.y)*(1.-smoothstep(.88-aa,.88+aa,back.y));
 float partitionShade=mix(.58,1.,smoothstep(.02,.13,abs(back.x-.22)));
 float blind=mix(1.,.32,step(.76,room)*smoothstep(.48,.53,uv.y));
 float energy=(.13+.26*ceiling+.57*strip)*partitionShade*blind*(.70+.60*lamp);
 // When individual bays become subpixel retain floor-to-floor differences;
 // average entire floors only when they are also below the pixel footprint.
 vec2 footprint=fwidth(cell);
 float suiteMean=mix(mix(.065,.77,working),.34,home);
 float filtered=mix(lit*energy,suiteMean*.26,smoothstep(.32,1.5,footprint.x));
 filtered=mix(filtered,mix(.08,.089,home),smoothstep(.28,1.18,footprint.y));
 // Average unresolved lamps' colour as well as intensity, including when
 // a whole floor fits in one pixel but adjacent suites are still resolved.
 float unresolved=max(smoothstep(.32,1.5,footprint.x),smoothstep(.28,1.18,footprint.y));
 vec3 meanTint=mix(vec3(.835,.940,.956),vec3(.91,.84,.73),home);
 return mix(tint,meanTint,unresolved)*filtered;
}
`;
