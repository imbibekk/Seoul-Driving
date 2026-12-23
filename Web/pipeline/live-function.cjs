// Vercel Node function. No browser-supplied URLs, forwarding headers or raw provider responses.
'use strict';
const https=require('node:https');
const {signal,buses,speeds,corridor}=require('./observations.cjs');
const catalog=require('./catalog.json');
const sites=new Map(catalog.sites),zones=new Map(catalog.zones);
const routes=new Set(catalog.routes),links=new Set(catalog.links);
const roads=new Map(catalog.roads.map(([id,name,ids])=>[id,{name,ids:new Set(ids)}]));
const traffic='https://data.seoul.go.kr/SeoulRtd/';
const topis='https://topis.seoul.go.kr/map/';
const controller='https://t-data.seoul.go.kr/apig/apiman-gateway/tapi/v2xSignalPhaseTimingFusionCurrentInfo/1.0';
function request(url,headers={},body){
 return new Promise((resolve,reject)=>{
  const timer=AbortSignal.timeout(5500);
  const req=https.request(url,{method:body?'POST':'GET',signal:timer,headers:{
   'User-Agent':'SeoulDelivery/1.0','Accept':'application/json',...headers,
   ...(body?{'Content-Type':'application/x-www-form-urlencoded','Content-Length':Buffer.byteLength(body)}:{})
  }},res=>{
   const chunks=[];let bytes=0;
   res.on('error',reject);
   if(res.statusCode!==200){res.destroy();reject(new Error('unavailable'));return}
   res.on('data',chunk=>{
    bytes+=chunk.length;
    if(bytes>3000000)res.destroy(new Error('oversize'));else chunks.push(chunk);
   });
   res.on('end',()=>resolve({text:Buffer.concat(chunks).toString('utf8'),cookies:res.headers['set-cookie']||[]}));
  });
  req.on('error',reject);req.end(body);
 });
}
async function observe(kind,id){
 if(kind==='signal'){
  const key=process.env.SEOUL_TDATA_API_KEY;
  if(!key)return null;
  const params=new URLSearchParams({itstId:String(id),type:'json',numOfRows:'1',pageNo:'1',apikey:key});
  const r=await request(controller+'?'+params);
  return signal(id,sites.get(id),JSON.parse(r.text),Date.now());
 }
 if(kind==='bus'){
  const r=await request(topis+'busMap/getBusPosition.do',{Referer:topis+'openBusMap.do'},'url=%2FgetBusPosByRtidDetourAt&routId='+id);
  return buses(id,JSON.parse(r.text).rows,Date.now());
 }
 if(kind==='axis'){
  const {name,ids}=roads.get(id);
  const parts=await Promise.all([1,2].map(async direction=>{
   const form='axisCd='+id+'&axisDirDivCd='+direction;
   try{
    const r=await request(topis+'trafficMap/selectRoadDetailList.do',
     {Referer:topis+'openTrafficMap.do','X-Requested-With':'XMLHttpRequest'},form);
    const rows=JSON.parse(r.text).rows;
    return [direction,Array.isArray(rows)?rows:[]];
   }catch{return [direction,[]]}
  }));
  return corridor(id,name,ids,parts,Date.now());
 }
 const name=zones.get(id);
 const page=await request(traffic,{Accept:'text/html'});
 const Cookie=page.cookies.map(c=>c.split(';')[0]).join('; ');
 const r=await request(traffic+'api/road?'+new URLSearchParams({hotspotNm:name}),{Referer:traffic,Cookie});
 return speeds(id,name,links,JSON.parse(r.text).row,Date.now());
}
// Cache identical in-flight calls. Per-instance admission bounds bursts even on cold CDN misses.
const cache=new Map(),ttl={axis:40,road:60,bus:16,signal:6};
const recent={axis:[],road:[],bus:[],signal:[]};
function get(kind,id){
 const now=Date.now(),key=kind+'/'+id,hit=cache.get(key);
 if(hit&&hit.until>now)return hit.promise;
 const log=recent[kind];
 while(log.length&&log[0]<=now-60000)log.shift();
 if(log.length>=(kind==='signal'?10:30))return null;
 log.push(now);
 const promise=observe(kind,id).catch(()=>null);
 cache.set(key,{until:now+ttl[kind]*1000,promise});
 return promise;
}
module.exports=async function handler(req,res){
 const q=new URL(req.url,'https://localhost').searchParams;
 const kind=q.get('kind'),raw=q.get('id'),id=Number(raw);
 const valid=kind==='axis'?roads.has(id):kind==='road'?zones.has(id):kind==='signal'?sites.has(id):kind==='bus'&&routes.has(id);
 const site=req.headers['sec-fetch-site'];
 if(req.method!=='GET'||site&&site!=='same-origin'&&site!=='none'||q.size!==2||!valid||String(id)!==raw){
  res.writeHead(404,{'Cache-Control':'no-store'});res.end();return;
 }
 const data=await get(kind,id);
 const age=data?.stamp?Math.max(0,Math.ceil((Date.now()-data.stamp)/1000)):0;
 const seconds=data?Math.max(0,Math.min(ttl[kind],(kind==='signal'?12:600)-age)):3;
 res.writeHead(200,{'Content-Type':'application/json; charset=utf-8','X-Content-Type-Options':'nosniff',
  'Cache-Control':'public, max-age=0, must-revalidate','Vercel-CDN-Cache-Control':'public, s-maxage='+seconds});
 res.end(JSON.stringify(data));
};
