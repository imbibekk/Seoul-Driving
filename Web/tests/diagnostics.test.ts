import test from 'node:test';
import assert from 'node:assert/strict';
import {FrameHistory} from '../src/diagnostics';
import {QualityController} from '../src/quality';
import {corridorGuide} from '../src/route-guide';
import type {CorridorData} from '../src/traffic';
test('frame recorder bounds its history and retains long-frame count',()=>{const f=new FrameHistory();for(let i=0;i<2000;i++)f.add(16);f.add(80);assert.equal(f.snapshot().samples,1800);assert.equal(f.snapshot().p95,16);assert.equal(f.snapshot().longFrames,1);});
test('automatic quality softens the picture first, then drops effects, and wins detail back once',()=>{
 const q=new QualityController(),slow=(s:number)=>{for(let t=0;t<s*1000;t+=30)q.frame(30);},smooth=(s:number)=>{for(let t=0;t<s*1000;t+=16)q.frame(16);};
 slow(3);assert.equal(q.level,0);slow(2);assert.equal(q.detailed,true);assert.ok(q.ratioFor(1)<1);slow(9);assert.equal(q.detailed,false);
 const low=q.level;smooth(40);assert.equal(q.level,low-1);slow(4);assert.equal(q.level,low);smooth(200);assert.equal(q.level,low,'a failed step is not tried again');
 const phone=new QualityController('auto',true);for(let i=0;i<2000;i++)phone.frame(33);assert.equal(phone.level,0);
});
test('explicit quality never adapts',()=>{const h=new QualityController('high',true);for(let i=0;i<300;i++)h.frame(50);assert.equal(h.detailed,true);});
test('route guidance cannot reverse a directed carriageway',()=>{const d:CorridorData={version:1,nodes:{},edges:[],routes:[{id:'r',name:'test',points:[[0,0],[0,300]],speed:10,level:0}]};assert.equal(corridorGuide(d,{x:0,z:250},{x:0,z:20}),undefined);const p=corridorGuide(d,{x:0,z:20},{x:10,z:250});assert.ok(p&&p[0][1]<p.at(-1)![1]);});
