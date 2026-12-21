import * as T from 'three';
import {Batch,type Building} from './city';
import {inside} from './simulation';
/** Individually tuned, interpretive roof details over preserved mapped footprints/heights.
 * These are authored architectural treatments, not surveyed or photogrammetric roof models. */
export const ROOF_ANCHORS:Record<string,{color:string;plant:number;screen:boolean}>={
 '223158436':{color:'#b9b2a1',plant:1.7,screen:false}, // Sejong Center
 '141957171':{color:'#c6c4ba',plant:2.1,screen:false}, // history museum
 '141957172':{color:'#aba99f',plant:3.2,screen:true},  // Kyobo
 '141957176':{color:'#bfc3c0',plant:2.4,screen:true},  // KT
 '233593617':{color:'#bcb6a7',plant:2.8,screen:true},  // Press Center
 '332565592':{color:'#8c9d9e',plant:3.5,screen:true},  // Finance Center
};
export function makeAnchorRoofs(buildings:Building[]){const batch=new Batch(),group=new T.Group(),metal=new T.MeshStandardMaterial({color:'#677576',roughness:.65,metalness:.45}),dark=new T.MeshStandardMaterial({color:'#313b3e',roughness:.8});for(const b of buildings){const profile=ROOF_ANCHORS[String(b.id)];if(!profile)continue;const ring=b.ring.map(p=>({x:p[0],z:p[1]})),xs=b.ring.map(p=>p[0]),zs=b.ring.map(p=>p[1]),minX=Math.min(...xs),maxX=Math.max(...xs),minZ=Math.min(...zs),maxZ=Math.max(...zs),initialX=(minX+maxX)/2,initialZ=(minZ+maxZ)/2,w=Math.min(14,(maxX-minX)*.3),d=Math.min(11,(maxZ-minZ)*.3);let cx=initialX,cz=initialZ;const holes=(b.holes||[]).map(r=>r.map(p=>({x:p[0],z:p[1]})));const fits=(x:number,z:number)=>[-1,0,1].every(a=>[-1,0,1].every(c=>{const p={x:x+a*(w+1)/2,z:z+c*(d+1)/2};return inside(p,ring)&&!holes.some(h=>inside(p,h));}));if(!fits(cx,cz)){const candidates:{x:number;z:number}[]=[];for(let x=minX+w/2+1;x<maxX-w/2;x+=2)for(let z=minZ+d/2+1;z<maxZ-d/2;z+=2)if(fits(x,z))candidates.push({x,z});candidates.sort((a,b)=>Math.hypot(a.x-initialX,a.z-initialZ)-Math.hypot(b.x-initialX,b.z-initialZ));if(!candidates.length)continue;({x:cx,z:cz}=candidates[0]);}const mat=new T.MeshStandardMaterial({color:profile.color,roughness:.9});batch.box(cx,b.height+.18,cz,w+1,.3,d+1,mat);batch.box(cx,b.height+profile.plant/2,cz,w,profile.plant,d,profile.screen?metal:mat);batch.box(cx,b.height+profile.plant+.12,cz,w+.5,.24,d+.5,mat);if(profile.screen)for(let y=.4;y<profile.plant;y+=.28)for(const side of [-1,1])batch.box(cx,b.height+y,cz+side*(d/2+.03),w,.07,.06,dark);for(const side of [-1,1]){batch.cylinder(cx+side*w*.27,b.height+profile.plant+.35,cz,.95,.4,dark);batch.cylinder(cx+side*w*.27,b.height+profile.plant+.57,cz,1.02,.07,metal);}for(let i=0;i<3;i++){const x=cx+(i-1)*2.2,z=cz+d/2+3;if([-1,1].every(a=>[-1,1].every(c=>{const p={x:x+a*.8,z:z+c*.6};return inside(p,ring)&&!holes.some(h=>inside(p,h));})))batch.box(x,b.height+.45,z,1.6,.8,1.2,metal);}}
 batch.flush(group);group.userData.interpretiveRoofDetails=true;return group;}
