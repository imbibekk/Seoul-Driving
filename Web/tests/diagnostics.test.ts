import test from 'node:test';
import assert from 'node:assert/strict';
import {FrameHistory} from '../src/diagnostics';
import {QualityController} from '../src/quality';
import {corridorGuide} from '../src/route-guide';
import type {CorridorData} from '../src/traffic';
test('frame recorder bounds its history and retains long-frame count',()=>{const f=new FrameHistory();for(let i=0;i<2000;i++)f.add(16);f.add(80);assert.equal(f.snapshot().samples,1800);assert.equal(f.snapshot().p95,16);assert.equal(f.snapshot().longFrames,1);});
test('automatic quality adapts only after sustained slow rendering',()=>{const q=new QualityController();for(let i=0;i<100;i++)q.frame(30);assert.equal(q.detailed,true);for(let i=0;i<100;i++)q.frame(30);assert.equal(q.detailed,false);const h=new QualityController('high',true);for(let i=0;i<300;i++)h.frame(50);assert.equal(h.detailed,true);});
test('route guidance cannot reverse a directed carriageway',()=>{const d:CorridorData={version:1,nodes:{},edges:[],routes:[{id:'r',name:'test',points:[[0,0],[0,300]],speed:10,level:0}]};assert.equal(corridorGuide(d,{x:0,z:250},{x:0,z:20}),undefined);const p=corridorGuide(d,{x:0,z:20},{x:10,z:250});assert.ok(p&&p[0][1]<p.at(-1)![1]);});
