import test from 'node:test';
import assert from 'node:assert/strict';
import {readFileSync} from 'node:fs';
import {gunzipSync} from 'node:zlib';
import {kst,Municipal,serviceWindow} from '../src/municipal.ts';
import {FieldLights,sector} from '../src/field-light.ts';
import type {Site,Trace} from '../src/municipal.ts';
import {Pilot} from '../src/pilot.ts';
import {AmbientTraffic} from '../src/ambient-traffic.ts';

const data=(name:string)=>JSON.parse(gunzipSync(readFileSync('public/data/municipal/'+name+'.bin')).toString());
const now=Date.parse('2026-12-23T09:00:00Z');
const m=new Municipal(data('traffic'),data('buses'),now);
test('every district has directed speeds, C-ITS candidates and scheduled bus calls',()=>{
 assert.equal(m.data.districts.length,25);
 assert.equal(m.data.ids.length,m.index.size);
 assert.equal(m.data.coverage.reduce((a,b)=>a+b,0),m.data.edges.length);
 assert.equal(m.data.volumes.length,138);
 assert.equal(m.buses.lines.length,712);
 assert.ok(m.buses.lines.filter(q=>serviceWindow(q[0],now)).length>=710);
 const served=new Set(Array.from(m.departures.values()).flat().map(q=>q.stop[4]));
 for(let gu=0;gu<25;gu++){
  assert.ok(m.data.coverage[gu]>0);
  assert.ok(m.data.sites.some(s=>s[2]===gu&&Math.max(s[5],s[6])>=0));
  assert.ok(served.has(gu),m.data.districts[gu]);
 }
 const traces=data('paths') as Trace[];
 assert.ok(traces.length>32000);
 for(const [i,seq,xy] of traces){
  assert.equal(xy.length%2,0);assert.ok(xy.every(Number.isFinite));
  assert.ok(m.buses.lines[i][2].some(q=>q[0]===seq));
 }
});
test('profile lookup uses Seoul day, month and hour with Sunday/weekday crossover',()=>{
 assert.equal(kst(now).slot,546);
 assert.equal(kst(Date.parse('2026-01-04T14:59:00Z')).slot,47);
 assert.equal(kst(Date.parse('2026-01-04T15:00:00Z')).slot,0);
});
test('the overnight last departure belongs to the previous service day',()=>{
 assert.equal(serviceWindow(100100009,Date.parse('2026-12-26T00:04:00+09:00'))?.gap,8);
 assert.equal(serviceWindow(100100009,Date.parse('2026-12-26T00:06:00+09:00'))?.running,false);
 assert.equal(serviceWindow(-1,now),undefined);
});
test('a live speed only replaces its TOPIS ID and expires into the historical profile',()=>{
 const city=new Municipal(m.data,m.buses,now),hist=city.pace(0),id=city.data.ids[0];
 city.ingest(now-600000,[[id,12]]);city.ingest(now+5,[[id,15]]);
 city.ingest(now,[[-1,1],[id,NaN],[id,0],[id,260]]);
 assert.equal(city.current.size,0);
 city.ingest(now,[[id,8.2]]);city.ingest(now-900,[[id,1]]);
 assert.equal(city.pace(0),8.2);
 city.clock(now+600000);assert.equal(city.pace(0),hist);
 assert.equal(city.current.size,0);
});
test('time limited signal changes only affect the correct mapped approach',()=>{
 const f=new FieldLights(),site:Site=[81,'A',0,10,0,0,2];
 const rows=[{road:45,x:10,z:0,id:42,dx:0,dz:1,axis:0,setback:6},{road:46,x:10,z:0,id:42,dx:1,dz:0,axis:1,setback:5}];
 f.configure([site]);f.attach(rows);
 assert.equal(sector(0,-1),sector(0,1));
 assert.equal(f.nearby(20,10),site);
 f.set({id:81,stamp:now,states:[[0,2,now+11000],[2,2,now+8000]]},now);
 assert.equal(f.reading(now),undefined);
 f.set({id:81,stamp:now,states:[[0,2,now+11000],[2,0,now+17000]]},now);
 assert.equal(f.aspect(42,0,now),'green');assert.equal(f.aspect(42,1,now),'red');
 assert.equal(f.aspect(41,0,now),undefined);
 assert.equal(f.aspect(42,0,now+11000),undefined);
 assert.equal(f.reading(now+12000),undefined);
 f.configure([site,[82,'B',0,12,2,0,2]]);
 assert.equal(f.nearby(10,0),undefined);
 assert.equal(f.aspect(42,0,now),undefined);
});
test('creeping merges retain a prediction when the moving preview drops out',()=>{
 const a=new AmbientTraffic(2);
 const vehicle={id:1,x:3.5,z:-15,s:5,lat:0,yaw:-.65,speed:0,lane:{pts:[[6.5,-11],[-2.5,-23]],length:15,cum:[0,15]}};
 a.cars.push(vehicle as any);
 const p={x:0,z:0,yaw:0,speed:13};
 assert.ok(a.hazards(p).length>a.circles(p).length);
 vehicle.yaw=.65;
 assert.equal(a.hazards(p).length,a.circles(p).length);
});
test('a stalled turn never authorizes creeping through a physical obstruction',()=>{
 const pilot=new Pilot(),trip=JSON.parse(readFileSync('public/trips/7-11.json','utf8'));
 pilot.begin(trip,true);pilot.index=8126;pilot.patience=95;pilot.cue='Traffic ahead';
 const v={x:5.524,z:-140.7771,yaw:-1.81,speed:0};
 const input=pilot.input(v,{brake:false,throttle:0,steer:0},1/60,[{x:2.7,z:-140.4,radius:1.2}],10);
 // It may back away from the obstruction, but never push on into it.
 assert.ok(input.throttle<=0&&(input.brake||input.throttle<0));
 const boxedIn=new Pilot();boxedIn.begin(trip,true);boxedIn.index=8126;boxedIn.patience=95;boxedIn.cue='Traffic ahead';
 const held=boxedIn.input({...v},{brake:false,throttle:0,steer:0},1/60,[{x:2.7,z:-140.4,radius:1.2},{x:v.x-Math.sin(v.yaw)*4,z:v.z+Math.cos(v.yaw)*4,radius:1.2}],10);
 assert.ok(held.brake);assert.equal(held.throttle,0);
});
test('the TOPIS directory names every directed link exactly once and maps to street positions',()=>{
 const rows=JSON.parse(readFileSync('pipeline/topis-roads.json','utf8')) as [number,string,number[]][];
 const links=rows.flatMap(r=>r[2]);
 assert.equal(new Set(rows.map(r=>r[0])).size,rows.length);
 assert.equal(links.length,m.data.ids.length);
 assert.deepEqual(new Set(links),new Set(m.data.ids));
 for(const [,x,z] of m.data.edges.filter((_,i)=>i%50===0))assert.ok(m.nearestProfile({x,z}));
 assert.equal(m.nearestProfile({x:30000,z:30000}),undefined);
});
test('TOPIS lookup expires after 90s and cannot override a time-stamped city speed',()=>{
 const city=new Municipal(m.data,m.buses,now),base=city.pace(0),id=city.data.ids[0];
 city.ingestRoad(now+1,[[id,12]]);city.ingestRoad(now-90000,[[id,14]]);
 city.ingestRoad(now,[[-1,1],[id,0],[id,NaN],[id,200]]);
 assert.equal(city.recentRoads.size,0);
 city.ingestRoad(now,[[id,8]]);city.ingestRoad(now-1000,[[id,2]]);
 assert.equal(city.pace(0),8);assert.equal(city.moving(0),8*1.22/3.6);
 city.ingest(now-570000,[[id,11]]);
 assert.equal(city.pace(0),11);
 city.clock(now+30000);assert.equal(city.pace(0),8);
 city.clock(now+90000);assert.equal(city.pace(0),base);
});
