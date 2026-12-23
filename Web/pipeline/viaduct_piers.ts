// Places the piers of the metro viaducts clear of every mapped lane below: node --import tsx pipeline/viaduct_piers.ts
// The track is measured (OpenStreetMap); where its piers stand is inferred. One entry per support: x, z, yaw, deck height, then the sideways position of each column.
import {readFileSync,readdirSync,writeFileSync} from 'node:fs';import {gunzipSync} from 'node:zlib';import {unpackTile} from '../src/city-pack.ts';import {onCarriageway} from '../src/canopies.ts';
const WHEELS=/^(motorway|trunk|primary|secondary|tertiary)(_link)?$|^(residential|unclassified|living_street|service)$/,grid=new Map<string,any[]>(),seen=new Set<number|string>(),dir='public/data/city/';
for(const f of readdirSync(dir).filter(f=>/^-?\d+_-?\d+\.bin$/.test(f)))for(const r of (unpackTile(gunzipSync(readFileSync(dir+f))) as any).roads){if(!WHEELS.test(r.kind)||r.bridge||r.layer>0||r.layer<0)continue;
 for(let i=1;i<r.points.length;i++){const a=r.points[i-1],b=r.points[i],id=[r.id,a,b].join();if(seen.has(id))continue;seen.add(id);const s={kind:r.kind,width:r.width,points:[a,b]};
  for(let x=Math.floor((Math.min(a[0],b[0])-12)/40);x<=Math.floor((Math.max(a[0],b[0])+12)/40);x++)for(let z=Math.floor((Math.min(a[1],b[1])-12)/40);z<=Math.floor((Math.max(a[1],b[1])+12)/40);z++){const k=x+'_'+z;let l=grid.get(k);if(!l)grid.set(k,l=[]);l.push(s);}}}
const clear=(x:number,z:number,half:number)=>!onCarriageway(x,z,grid.get(Math.floor(x/40)+'_'+Math.floor(z/40))??[],half+.25);
const net=JSON.parse(readFileSync('public/data/seoul-subway.json','utf8')),out:number[][]=[];let moved=0,portals=0,none=0,kept=0;
for(const t of net.tracks){const p=t.points,L=[0];for(let i=1;i<p.length;i++)L.push(L[i-1]+Math.hypot(p[i][0]-p[i-1][0],p[i][1]-p[i-1][1]));let k=1;
 const at=(d:number)=>{d=Math.max(0,Math.min(L[L.length-1],d));k=1;while(k<p.length-1&&L[k]<d)k++;const l=L[k]-L[k-1]||1,f=(d-L[k-1])/l,a=p[k-1],b=p[k];return {x:a[0]+(b[0]-a[0])*f,z:a[1]+(b[1]-a[1])*f,h:a[2]+(b[2]-a[2])*f,nx:-(b[1]-a[1])/l,nz:(b[0]-a[0])/l,yaw:-Math.atan2(b[1]-a[1],b[0]-a[0])};};
 for(let d=32;d<L[L.length-1];d+=32){if(at(d).h<=2.5)continue;let best:any,cost=Infinity;
  for(let s=-12;s<=12;s+=2){const q=at(d+s);if(q.h<=2.5)continue;
   for(let o=-3.6;o<=3.61;o+=.4){const c=Math.abs(o)*2+Math.abs(s)*.5;if(c<cost&&clear(q.x+q.nx*o,q.z+q.nz*o,1.2)){cost=c;best=[q,[o]];}}
   for(let l=5;l<=15&&30+Math.abs(s)*.5<cost;l+=1)for(let r=5;r<=15;r+=1){const c=30+l+r+Math.abs(s)*.5;if(c<cost&&clear(q.x-q.nx*l,q.z-q.nz*l,.9)&&clear(q.x+q.nx*r,q.z+q.nz*r,.9)){cost=c;best=[q,[-l,r]];}}}
  if(!best){none++;continue;}if(best[1].length>1)portals++;else if(cost>.1)moved++;else kept++;const q=best[0];out.push([+q.x.toFixed(1),+q.z.toFixed(1),+q.yaw.toFixed(3),+q.h.toFixed(1),...best[1].map((v:number)=>+v.toFixed(1))]);}}
writeFileSync('src/viaduct-piers.json',JSON.stringify(out));console.log({kept,moved,portals,none});
