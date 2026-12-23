import test from 'node:test';
import assert from 'node:assert/strict';
import {readFileSync,readdirSync} from 'node:fs';
import {gunzipSync} from 'node:zlib';
import {unpackTrip} from '../src/trip-pack.ts';
import {followShownLights} from '../src/shown-lights.ts';
import {Pilot} from '../src/pilot.ts';
const root=new URL('../public/data/trips/',import.meta.url),load=(f:string)=>unpackTrip(gunzipSync(readFileSync(new URL(f,root)))) as any;
test('the autopilot stops at the bar of the signal that is shown, and goes when it turns green',()=>{
 const trip=load('0-9.bin');let state='red';const r=followShownLights(trip,()=>state),own=r.lights.filter(l=>r.shown!.has(l));assert.equal(own.length,2);
 const stop=own[1],p=r.points.find(q=>q[2]>=stop[0]-8)!,i=r.points.indexOf(p),n=r.points[i+1],v={x:p[0],z:p[1],yaw:Math.atan2(n[0]-p[0],p[1]-n[1]),speed:0,steering:0},pilot=new Pilot(),none={throttle:0,steer:0,brake:false};
 pilot.begin(r,true);pilot.index=i;pilot.input(v,none,1/60,[],0);assert.equal(pilot.cue,'Red signal');state='green';const go=pilot.input(v,none,1/60,[],0);assert.notEqual(pilot.cue,'Red signal');assert.ok(go.throttle>0);
});
test('every route through the centre meets a shown signal instead of a generic one',()=>{
 let met=0;for(const f of readdirSync(root).filter(f=>f.endsWith('.bin'))){const t=load(f),r=followShownLights(t,()=>'red');met+=r.shown!.size;for(let i=1;i<r.lights.length;i++)assert.ok(r.lights[i][0]>=r.lights[i-1][0],f);}
 assert.ok(met>=30,String(met));
});
