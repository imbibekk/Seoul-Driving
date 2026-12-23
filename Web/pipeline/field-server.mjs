// Serve only the game release and an allow-listed, loopback-only observation API.
import {execFile} from 'node:child_process';
import {fileURLToPath} from 'node:url';
import {serve} from './serve.mjs';
const helper=fileURLToPath(new URL('./field_feed.py',import.meta.url));
const expiry={bus:20000,signal:8500,road:75000};
const cooldown={bus:6500,signal:8200,road:15000};
const cache=new Map(),next=new Map();
function response(kind,key){
 const now=Date.now(),id=kind+'/'+key,previous=cache.get(id);
 if(previous&&previous.until>now)return previous.data;
 if((next.get(kind)??0)>now)return null;
 next.set(kind,now+cooldown[kind]);
 const data=new Promise(resolve=>execFile('python3',[helper,kind,key],{timeout:24500,maxBuffer:120000},(err,stdout)=>{
  if(err)return resolve(null);
  try{const d=JSON.parse(stdout);resolve(d?.id===Number(key)?d:null);}catch{resolve(null);}
 }));
 cache.set(id,{data,until:now+expiry[kind]});
 if(cache.size>100)cache.delete(cache.keys().next().value);
 return data;
}
export function field(req,res,name){
 const match=/^[/]field[/](bus|signal|road)[/]([1-9]\d{0,9})$/.exec(name);
 const port=req.socket.localPort;
 if(!match||req.method!=='GET'||!['127.0.0.1:'+port,'localhost:'+port].includes(req.headers.host)||
   req.headers['sec-fetch-site']&&req.headers['sec-fetch-site']!=='same-origin'){
  res.writeHead(404).end();return;
 }
 Promise.resolve(response(match[1],match[2])).then(d=>{
  res.writeHead(200,{'Content-Type':'application/json','Cache-Control':'no-store','X-Content-Type-Options':'nosniff'});
  res.end(JSON.stringify(d));
 });
}
if(process.argv[1]===fileURLToPath(import.meta.url)){
 const server=await serve('release',Number(process.argv[2]||4796),{field});
 console.log('Seoul Driving Game · http://127.0.0.1:'+server.address().port);
}
