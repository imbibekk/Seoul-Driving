import {Pilot, type Trip} from '../src/pilot.ts';
import {advance,BOUNDS} from '../src/simulation.ts';
import {readFileSync} from 'node:fs';
const catalog=JSON.parse(readFileSync('public/trips/index.json','utf8'));
Object.assign(BOUNDS,{minX:-30000,minZ:-30000,maxX:30000,maxZ:30000});
const neutral={throttle:0,steer:0,brake:false};
const failures=[];let total=0;
for(const key of Object.keys(catalog.metres)){
 const route=JSON.parse(readFileSync('public/trips/'+key+'.json','utf8')) as Trip;
 const [[x,z],[u,v]]=route.points,car={x,z,yaw:Math.atan2(u-x,z-v),speed:0};
 const p=new Pilot();p.begin(route,true);let last=0,changed=0;
 for(let i=0;i<120000&&p.auto;i++){
  advance(car,p.input(car,neutral,.05,[],i*.05),.05,[]);
  if(p.metres>last+1){last=p.metres;changed=i;}
  if(i-changed>1600)break;
 }
 total++;
 if(!p.arrived)failures.push({key,metres:p.metres,offset:p.offset,cue:p.cue});
}
console.log(JSON.stringify({total,arrivals:total-failures.length,failures}));
if(failures.length)process.exitCode=1;
