import {Municipal} from '../src/municipal.ts';
// Drives routes with the game's own car, autopilot, street traffic, parked cars and building collisions, without a browser.
// node --import tsx pipeline/drive_traffic.ts [part/parts] [from-to …]. Unlike validate.ts the road is not empty.
// Not included: people on foot, and the crossing bars refined by street-details.ts (signals come from the raw records).
import {readFileSync,existsSync,readdirSync} from 'node:fs';
import {gunzipSync} from 'node:zlib';
import {Pilot} from '../src/pilot.ts';
import {advance,blocked,BOUNDS} from '../src/simulation.ts';
import {AmbientTraffic} from '../src/ambient-traffic.ts';
import {inTheWay,Traffic,vehicleCircles,bodyCircles,circlesOverlap} from '../src/traffic.ts';
import {gwanghwamunTrafficData} from '../src/gwanghwamun-drive.ts';
import {pilotLanes} from '../src/pilot-lanes.ts';
import {parkingSpots,routeLane} from '../src/parked-cars.ts';
import {unpackTrip} from '../src/trip-pack.ts';
import {unpackTile} from '../src/city-pack.ts';
import {prepareTile} from '../src/tile-geometry.ts';
import {BridgeDecks} from '../src/bridges.ts';
import {carryOnAll} from '../src/avenue-ends.ts';
import {followShownLights} from '../src/shown-lights.ts';
import {Tunnels} from '../src/tunnels.ts';
import {OpenRoads} from '../src/open-road.ts';
import {Terrain} from '../src/terrain.ts';
import {worldColliders} from '../src/world.ts';
import {terraceVehicleBarrier} from '../src/woldae.ts';
import {heritageCourt} from '../src/uijeongbu.ts';
Object.assign(BOUNDS,{minX:-30000,minZ:-30000,maxX:30000,maxZ:30000});
const json=(f:string)=>JSON.parse(readFileSync('public/data/'+f,'utf8')),terrain=new Terrain(json('seoul/terrain.json')),core=json('gwanghwamun.json'),corridor=json('seoul-corridor.json');
const coreColliders=[...worldColliders(core),terraceVehicleBarrier,heritageCourt];
const signals=(d=>d.features??d.records??d)(json('seoul-street-features.json')).filter((r:unknown[])=>r[1]==='traffic_signals').map(([id,,x,z]:number[])=>({id,x,z}));
const tunnels=new Tunnels(json('seoul/tunnels.json'),(x,z)=>terrain.height(x,z));
type Tile={key:string;roads:ReturnType<typeof unpackTile>['roads'];colliders:ReturnType<typeof prepareTile>['colliders']};
const tiles=new Map<string,Tile|undefined>();
function tile(i:number,j:number){const k=i+'_'+j;if(!tiles.has(k)){const f=`public/data/city/${k}.bin`;if(!existsSync(f))tiles.set(k,undefined);else{const d=unpackTile(gunzipSync(readFileSync(f)));tiles.set(k,{key:k,roads:d.roads,colliders:prepareTile(d,terrain).colliders});}if(tiles.size>40)tiles.delete(tiles.keys().next().value!);}return tiles.get(k);}
const municipalData=(name:string)=>JSON.parse(gunzipSync(readFileSync('public/data/municipal/'+name+'.bin')).toString());
const time=process.env.TRAFFIC_KST??'2026-12-23T18:00:00+09:00';
const municipal=new Municipal(municipalData('traffic'),municipalData('buses'),Date.parse(time));
const TRACE=!!process.env.TRACE;
/** SEED and TRAFFIC_KST choose another random traffic pattern and hour. */
export function drive(key:string,seed=Number(process.env.SEED??17)){
 const route=unpackTrip(gunzipSync(readFileSync(`public/data/trips/${key}.bin`))),inLane=routeLane(route.points);
 const ambient=new AmbientTraffic(140,(x,z)=>Math.abs(x)<700&&Math.abs(z)<900);ambient.municipal=municipal;ambient.setSignals(signals);(ambient as unknown as {seed:number}).seed=seed;
 const traffic=new Traffic(gwanghwamunTrafficData(corridor),seed,carryOnAll(pilotLanes(corridor,core.roads)));traffic.municipal=municipal;traffic.handover=a=>ambient.adopt(a.pose,a.speed,a.id,a.bus);for(let i=0;i<240;i++)traffic.tick(.1,[],()=>false,()=>true);
 const [[x,z],[u,v]]=route.points,car={x,z,yaw:Math.atan2(u-x,z-v),speed:0,steering:0},pilot=new Pilot();tunnels.own=()=>pilot.level();
 const open=new OpenRoads();open.setRoute(route.points);let near:Tile[]=[],nearKey='',ambientKey='',px=Infinity,pz=Infinity,parked:{x:number;z:number;radius:number}[]=[],last=0,moved=0,longest=0;
 const ground=(x:number,z:number)=>terrain.height(x,z),bridges=new BridgeDecks(ground);let surfaceY=0,deckKey='';
 ambient.apart=(c,preview)=>Math.hypot(c.x-car.x,c.z-car.z)<90&&bridges.apart(c,c.lane.road,surfaceY,tunnels.wayFloor(c.x,c.z,c.lane.road.id),car,preview);
 const refresh=()=>{
  const k=Math.round(car.x/200)+':'+Math.round(car.z/200);
  if(k!==nearKey){nearKey=k;near=[];const seen=new Set<string>();for(const dx of [-600,0,600])for(const dz of [-600,0,600]){const i=Math.floor((car.x+dx)/1000),j=Math.floor((car.z+dz)/1000);if(seen.has(i+'_'+j))continue;seen.add(i+'_'+j);const t=tile(i,j);if(t)near.push(t);}}
  open.update(()=>[...core.roads,...near.flatMap(t=>t.roads)],car,`${near.length}:${Math.round(car.x/120)}:${Math.round(car.z/120)}`);
  const loaded=near.map(t=>t.key).join();if(loaded!==deckKey){deckKey=loaded;bridges.build(near.flatMap(t=>t.roads));}
  if(k!==ambientKey){ambientKey=k;ambient.setRoads([...near.flatMap(t=>t.roads),...tunnels.roads],car,650,[car]);}
  if(Math.hypot(car.x-px,car.z-pz)>60){px=car.x;pz=car.z;parked=parkingSpots([...core.roads,...near.flatMap(t=>t.roads)],px,pz,180,240).filter(s=>!inLane(s)).flatMap(s=>[-1.5,0,1.5].map(d=>({x:s.x+Math.sin(s.yaw)*d,z:s.z-Math.cos(s.yaw)*d,radius:.9})));}
 };
 refresh();ambient.clearAround(car,14);for(const a of traffic.agents)if(circlesOverlap(vehicleCircles(a.pose,a.bus),vehicleCircles(car),.7))a.active=false;
 let solids:ReturnType<typeof wallsNear>=[];const trail:string[]=[];pilot.begin(followShownLights(route,(p,id)=>traffic.light(p,id)),true);const neutral={throttle:0,steer:0,brake:false},dt=1/60;let hit='',firstContact:unknown;
 for(let step=0;step<60*7200&&pilot.auto;step++){
  if(step%6===0){refresh();solids=wallsNear(car,near);}
  {const g=tunnels.floor(car.x,car.z,step<2?undefined:surfaceY)??ground(car.x,car.z),d=bridges.deck(car.x,car.z,0,undefined,step<600?undefined:surfaceY);surfaceY=d===undefined?g:step<600||Math.abs(d-surfaceY)<2.5||d-g<1.2?d:g;}
  const close=(cs:{x:number;z:number;radius:number}[])=>cs.filter(c=>Math.hypot(c.x-car.x,c.z-car.z)<60);
  const agents=traffic.circles(-1,car),kerb=close(parked);

  const input=pilot.input(car,neutral,dt,[...agents,...kerb,...ambient.hazards(car)],ambient.time);
  const bodies=[...traffic.agents.filter(a=>a.active&&Math.hypot(a.pose.x-car.x,a.pose.z-car.z)<20).flatMap(a=>bodyCircles(a.pose,a.bus)),...ambient.cars.filter(c=>Math.hypot(c.x-car.x,c.z-car.z)<20&&!ambient.apart(c)).flatMap(c=>bodyCircles(c,!!c.bus)),...kerb];
  const inWay=inTheWay(car,bodies);
  const before={...car},stopped=advance(car,input,dt,[],p=>tunnels.wall(p,surfaceY,open)||ground(p.x,p.z)-surfaceY<=3&&blocked(p,1.7,solids)&&!open.has(p)||circlesOverlap(bodyCircles(p),inWay));
  if(stopped){
   if(!firstContact){
    const other=ambient.cars.filter(c=>!ambient.apart(c)&&circlesOverlap(bodyCircles(c,!!c.bus),bodyCircles(car),.25)).sort((a,b)=>Math.hypot(a.x-car.x,a.z-car.z)-Math.hypot(b.x-car.x,b.z-car.z))[0];
    const light=route.lights.find(q=>q[0]>=pilot.metres-1),phase=light?(ambient.time+light[1])%70:0;
    firstContact={x:car.x,z:car.z,metres:pilot.metres,speed:before.speed,brake:input.brake,cue:pilot.cue,
     signal:light&&light[0]-pilot.metres<60?(pilot.route?.shown?.get(light)?.()??(light[2]===0?phase<31:phase>=35&&phase<66))?'green':'red':null,
     other:other?.id,relativeSpeed:other?before.speed-other.speed*Math.cos(before.yaw-other.yaw):null};
   }
   const street=ambient.circles(car),p={...car,x:car.x+Math.sin(car.yaw)*.2,z:car.z-Math.cos(car.yaw)*.2},own=vehicleCircles(p),touch=(cs:typeof street)=>circlesOverlap(own,cs,.15);
   hit=tunnels.blocks(p,surfaceY)?'tunnel wall':blocked(p,1.75,solids)&&ground(p.x,p.z)-surfaceY<3?'building':touch(kerb)?'parked car':touch(street)?'street car':touch(agents)?'avenue car':'?';
   if(hit==='street car'){const c=ambient.cars.find(c=>circlesOverlap(own,vehicleCircles(c,!!c.bus),.15));if(c){const dx=c.x-car.x,dz=c.z-car.z;hit+=` (ahead ${(dx*Math.sin(car.yaw)-dz*Math.cos(car.yaw)).toFixed(1)}, right ${(dx*Math.cos(car.yaw)+dz*Math.sin(car.yaw)).toFixed(1)}, turned ${Math.round((c.yaw-car.yaw)*57.3)}°, its speed ${c.speed.toFixed(1)}, mine ${before.speed.toFixed(1)}, id ${c.id})`;}}}
  if(TRACE&&step%12===0){trail.push([pilot.seconds.toFixed(1),car.speed.toFixed(1),pilot.cue,`patience${pilot.patience.toFixed(0)}claim${pilot.claim(car).length}`,'BY',...ambient.cars.filter(c=>route.points.slice(pilot.index,pilot.index+90).some(q=>q[2]-pilot.metres<25&&vehicleCircles(c,!!c.bus).some(o=>Math.hypot(o.x-q[0],o.z-q[1])<o.radius+1.4))).map(c=>`${c.id}s${c.s.toFixed(0)}/${c.lane.length.toFixed(0)}${c.lane.road.name||c.lane.road.kind}h${((ambient as any).held.get(c.id)??0).toFixed(0)}`),'ALL',...ambient.cars.filter(c=>Math.hypot(c.x-car.x,c.z-car.z)<22).map(c=>{const dx=c.x-car.x,dz=c.z-car.z;return `${c.id}:a${(dx*Math.sin(car.yaw)-dz*Math.cos(car.yaw)).toFixed(1)}r${(dx*Math.cos(car.yaw)+dz*Math.sin(car.yaw)).toFixed(1)}t${Math.round((c.yaw-car.yaw)*57.3)}v${c.speed.toFixed(1)}`;}),...traffic.agents.filter(a=>a.active&&Math.hypot(a.pose.x-car.x,a.pose.z-car.z)<22).map(a=>{const c=a.pose,dx=c.x-car.x,dz=c.z-car.z;return `A:a${(dx*Math.sin(car.yaw)-dz*Math.cos(car.yaw)).toFixed(1)}r${(dx*Math.cos(car.yaw)+dz*Math.sin(car.yaw)).toFixed(1)}t${Math.round((c.yaw-car.yaw)*57.3)}v${a.speed.toFixed(1)}`;})].join(' '));if(trail.length>14)trail.shift();}
  pilot.record(stopped,Math.hypot(car.x-before.x,car.z-before.z),Math.abs(before.speed));
  ambient.untangle=pilot.patience>16;
  ambient.tick(dt,[car,...traffic.agents.filter(a=>a.active).map(a=>a.pose)],pilot.claim(car));
  if(Math.abs(car.x)<1500&&Math.abs(car.z)<1700)traffic.tick(dt,vehicleCircles(car),p=>Math.hypot(p.x-car.x,p.z-car.z)<85,()=>true,bodyCircles(car));
  if(pilot.metres>last+1){last=pilot.metres;moved=step;}const wait=(step-moved)*dt;longest=Math.max(longest,wait);if(wait>240)break;
 }
 if(TRACE&&!pilot.arrived&&pilot.auto)console.log('QUEUE '+traffic.agents.filter(a=>a.active&&a.wait>50&&Math.hypot(a.pose.x-car.x,a.pose.z-car.z)<350).map(a=>`${a.route.name}${a.route.id}@${Math.round(a.pose.x)},${Math.round(a.pose.z)}y${Math.round(a.pose.yaw*57)}w${Math.round(a.wait)}${a.bus?'B':''}q${a.squeeze??0}`).join(' '));
 if(TRACE&&!pilot.arrived)console.log(trail.join('\n'));
 if(!pilot.arrived){const T:any=traffic;console.log('ME',car.x.toFixed(1),car.z.toFixed(1),(car.yaw*57.3).toFixed(0),'patience',(pilot as any).patience,'off',(pilot as any).offset,'t',traffic.time.toFixed(0));
 for(const a of traffic.agents)if(a.active&&Math.hypot(a.pose.x-car.x,a.pose.z-car.z)<70)console.log('AG',a.id,a.route.name,a.route.id,a.pose.x.toFixed(1),a.pose.z.toFixed(1),(a.pose.yaw*57.3).toFixed(0),'v',a.speed.toFixed(1),'w',a.wait.toFixed(0),a.bus?'BUS':'','sq',a.squeeze??0,'d',a.distance.toFixed(0),'/',a.route.length.toFixed(0),'pull',a.pullingAway);
 for(const c of ambient.cars)if(Math.hypot(c.x-car.x,c.z-car.z)<70)console.log('AM',c.id,c.lane.road.name,c.x.toFixed(1),c.z.toFixed(1),(c.yaw*57.3).toFixed(0),'v',c.speed.toFixed(1),'w',((c as any).wait??0).toFixed(0),(c as any).bus?'BUS':'','apart',ambient.apart(c));
 for(const p of pilot.route!.points.filter(p=>p[2]>pilot.metres-10&&p[2]<pilot.metres+40).filter((_,i)=>i%3===0))console.log('PT',p.map(v=>v.toFixed(1)).join(' '));}
 return {key,time,slot:municipal.slot,profiles:ambient.matched.size,lines:ambient.busLines.size,calls:ambient.calls,peakCars:ambient.peakCars,result:pilot.arrived?'arrived':pilot.auto?'stuck':'collision',metres:Math.round(pilot.metres),of:Math.round(route.length),seconds:Math.round(pilot.seconds),longestWait:Math.round(longest),contacts:pilot.impacts,at:[Math.round(car.x),Math.round(car.z)],cue:pilot.cue,hit,firstContact};
}
function wallsNear(p:{x:number;z:number},near:Tile[]){const out=[];for(const list of [coreColliders,...near.map(t=>t.colliders)])for(const o of list)if(o.maxX>p.x-12&&o.minX<p.x+12&&o.maxZ>p.z-12&&o.minZ<p.z+12)out.push(o);return out;}
const [part='1/1',...only]=process.argv.slice(2),[n,of]=part.split('/').map(Number),all=only.length?only:readdirSync('public/data/trips').filter(f=>f.endsWith('.bin')).map(f=>f.slice(0,-4)).sort();
all.forEach((key,i)=>{if(i%of===n-1)console.log(JSON.stringify(drive(key)));});
