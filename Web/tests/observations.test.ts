import {test} from 'node:test';
import assert from 'node:assert/strict';
import {readFileSync} from 'node:fs';
import {gunzipSync} from 'node:zlib';
import {signal,buses,speeds,corridor} from '../pipeline/observations.cjs';
const now=Date.parse('2026-12-23T18:00:00+09:00');
test('signal timing rejects expired, mismatched, ambiguous and unopposed green',()=>{
 const green='protected-Movement-Allowed',red='stop-And-Remain';
 const r={itstId:20,trsmUtcTime:now,ntStsgStatNm:green,ntStsgRmdrCs:110};
 assert.equal(signal(20,[0],[r],now),null);
 const q={...r,stStsgStatNm:green,stStsgRmdrCs:80};
 assert.equal(signal(20,[0],[{...q,stStsgStatNm:red}],now),null);
 assert.deepEqual(signal(20,[0,0],[q],now),{id:20,stamp:now,states:[[0,2,now+8000]]});
 assert.equal(signal(20,[0],[{...q,wtStsgStatNm:green,wtStsgRmdrCs:60}],now),null);
 assert.equal(signal(21,[0],[q],now),null);
 assert.equal(signal(20,[0],[q],now+13000),null);
 assert.equal(signal(20,[0],[q],now+7950),null);
});
test('only unique recent, anonymous in-city bus positions are returned',()=>{
 const r={dataTm:'20261223175955',gpsX:126.977,gpsY:37.574,stopFlag:'1',vehId:'private',plainNo:'private'};
 assert.deepEqual(buses(3,[r,r,{...r,gpsX:0}],now),{id:3,positions:[[0,0,now-5000,true]]});
 assert.equal(buses(3,[r],now+90000),null);
});
test('timed road readings reject wrong areas, unknown links and conflicting speeds',()=>{
 const r={ROAD_TRAFFIC_TIME:'2026-12-23 17:59',HOTSPOTNM:'A',LINK_ID:'1000000100',SPD:14};
 const read=(rows:unknown[],t=now)=>speeds(1,'A',new Set([1000000100]),rows,t);
 assert.equal(read([r,{...r,SPD:30}]),null);
 assert.equal(read([{...r,HOTSPOTNM:'B'},{...r,LINK_ID:'1'}]),null);
 assert.equal(read([r],now+540000),null);
 assert.deepEqual(read([r,r]).rows,[[1000000100,14]]);
});
test('TOPIS must match the exact road, travel direction and link, with a separate fetch time',()=>{
 const r={axisCd:'472',axisName:'통일로',axisDirDivCd:'1',speed:12,linkId:'1010002000'};
 const read=(rows:unknown[])=>corridor(472,'통일로',new Set([1010002000]),[[1,rows]],now);
 assert.deepEqual(read([r]),{id:472,received:now,rows:[[1010002000,12]]});
 assert.equal(read([r,{...r,speed:30}]),null);
 for(const change of [{axisDirDivCd:'2'},{axisCd:'12'},{axisName:'망우로'},{linkId:'3'},{speed:0}])assert.equal(read([{...r,...change}]),null);
});
test('packed terrain and skyline are the exact datasets used in route checks',()=>{
 for(const [name,file] of [['terrain','seoul/terrain'],['seoul-skyline','seoul-skyline']]){
  const game=JSON.parse(gunzipSync(readFileSync('public/data/wide/'+name+'.bin')).toString());
  assert.deepEqual(game,JSON.parse(readFileSync('public/data/'+file+'.json','utf8')));
 }
});

import {createRequire} from 'node:module';
import {mkdtempSync,copyFileSync,writeFileSync,rmSync} from 'node:fs';
import {tmpdir} from 'node:os';
import {join} from 'node:path';
import {EventEmitter} from 'node:events';
import https from 'node:https';
test('the deployed handler rejects arbitrary requests and never reflects an upstream error or credential',async t=>{
 const dir=mkdtempSync(join(tmpdir(),'seoul-observations-'));
 t.after(()=>rmSync(dir,{recursive:true,force:true}));
 for(const f of ['live-function.cjs','observations.cjs'])copyFileSync('pipeline/'+f,join(dir,f));
 writeFileSync(join(dir,'catalog.json'),JSON.stringify({sites:[[4,[0]]],zones:[],links:[],routes:[],roads:[]}));
 const handler=createRequire(import.meta.url)(join(dir,'live-function.cjs'));
 const previous=process.env.SEOUL_TDATA_API_KEY;
 const fixture='private-test-value';
 process.env.SEOUL_TDATA_API_KEY=fixture;
 t.after(()=>{if(previous===undefined)delete process.env.SEOUL_TDATA_API_KEY;else process.env.SEOUL_TDATA_API_KEY=previous});
 let calls=0;
 t.mock.method(https,'request',(url:string)=>{
  calls++;
  const req=Object.assign(new EventEmitter(),{end:()=>req.emit('error',new Error(url))});
  return req;
 });
 const invoke=async (query:string,method='GET',site='same-origin')=>{
  let status=0,body='';
  await handler({url:'/api/observations?'+query,method,headers:{'sec-fetch-site':site}},
   {writeHead(code:number){status=code},end(s=''){body=s}});
  return [status,body];
 };
 const ok='kind=signal&id=4';
 for(const q of [ok+'&extra=1',ok+'&id=5','kind=signal&id=5','kind=signal&id=04','kind=unknown&id=4'])
  assert.deepEqual(await invoke(q),[404,'']);
 assert.deepEqual(await invoke(ok,'GET','cross-site'),[404,'']);
 assert.deepEqual(await invoke(ok,'POST'),[404,'']);
 assert.equal(calls,0);
 assert.deepEqual(await Promise.all([invoke(ok),invoke(ok)]),[[200,'null'],[200,'null']]);
 assert.equal(calls,1);
});
