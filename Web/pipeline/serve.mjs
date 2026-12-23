// Serves a finished build the way the hosts do: production security headers, compression and caching. Usage: node pipeline/serve.mjs [dist] [port]
import http from 'node:http';import fs from 'node:fs';import path from 'node:path';import zlib from 'node:zlib';import {fileURLToPath} from 'node:url';
const HEADERS=JSON.parse(fs.readFileSync(new URL('./headers.json',import.meta.url),'utf8'));
const TYPES={'.html':'text/html; charset=utf-8','.js':'text/javascript','.css':'text/css','.json':'application/json','.txt':'text/plain','.glb':'model/gltf-binary','.bin':'application/octet-stream','.webp':'image/webp','.jpg':'image/jpeg','.png':'image/png','.hdr':'application/octet-stream','.woff2':'font/woff2','.wasm':'application/wasm'};
const SQUEEZE=new Set(['.html','.js','.css','.json','.txt']);
/** Compressed copies are kept, as a host's edge would. */
const kept=new Map();
export function serve(root,port=0,{headers=HEADERS,host='127.0.0.1',field}={}){
 const base=path.resolve(root);
 const server=http.createServer((req,res)=>{
  let name;try{name=decodeURIComponent(new URL(req.url,'http://x').pathname);}catch{res.writeHead(400).end();return;}
  if(name.startsWith('/field/')&&field)return field(req,res,name);
  const file=path.join(base,name.endsWith('/')?name+'index.html':name);
  if(!file.startsWith(base+path.sep)||!fs.existsSync(file)||!fs.statSync(file).isFile()){res.writeHead(404,headers.all).end('Not found');return;}
  const ext=path.extname(file),stat=fs.statSync(file),tag=`"${stat.size.toString(36)}-${Math.floor(stat.mtimeMs).toString(36)}"`,h={...headers.all,'Content-Type':TYPES[ext]??'application/octet-stream',ETag:tag,'Cache-Control':/^\/assets\//.test(name)?headers.immutable:/^\/(materials|models|trips|data)\//.test(name)?headers.content:'public, max-age=0, must-revalidate'};
  if(req.headers['if-none-match']===tag){res.writeHead(304,h).end();return;}
  let body=fs.readFileSync(file);
  if(SQUEEZE.has(ext)&&/\bbr\b|gzip/.test(req.headers['accept-encoding']??'')){const br=/\bbr\b/.test(req.headers['accept-encoding']),key=file+tag+br;let small=kept.get(key);if(!small)kept.set(key,small=br?zlib.brotliCompressSync(body,{params:{[zlib.constants.BROTLI_PARAM_QUALITY]:5}}):zlib.gzipSync(body,{level:6}));body=small;h['Content-Encoding']=br?'br':'gzip';h.Vary='Accept-Encoding';}
  h['Content-Length']=body.length;res.writeHead(200,h);res.end(req.method==='HEAD'?undefined:body);
 });
 return new Promise((ok,no)=>{server.once('error',no);server.listen(port,host,()=>ok(server));});
}
if(process.argv[1]&&fileURLToPath(import.meta.url)===path.resolve(process.argv[1])){const s=await serve(process.argv[2]??'dist',Number(process.argv[3]??4795));console.log(`Seoul Driving Game with production headers: http://127.0.0.1:${s.address().port}/`);}
