// Packs routes (public/trips/*.json to data/trips/*.bin) and shop records (data/seoul-pois to data/pois), checking that each file reads back exactly.
import {readFileSync,writeFileSync,mkdirSync,readdirSync} from 'node:fs';
import {gzipSync,gunzipSync} from 'node:zlib';
import {isDeepStrictEqual} from 'node:util';
import {packTrip,unpackTrip} from '../src/trip-pack';
let before=0,after=0;
const each=(from:string,to:string,filter:RegExp,pack:(v:any)=>Uint8Array,read:(b:Uint8Array)=>unknown)=>{mkdirSync(to,{recursive:true});let n=0;
 for(const f of readdirSync(from).filter(f=>filter.test(f))){const text=readFileSync(from+f),source=JSON.parse(text.toString(),(_,v)=>v===0?0:v),zipped=gzipSync(pack(source),{level:9});
  if(!isDeepStrictEqual(read(gunzipSync(zipped)),source))throw Error(f+' changed in packing');
  zipped[9]=255;/* same bytes on every system */writeFileSync(to+f.replace('.json','.bin'),zipped);before+=text.length;after+=zipped.length;n++;}
 console.log(`${from}: ${n} files identical, ${(before/1e6).toFixed(1)} MB to ${(after/1e6).toFixed(1)} MB so far`);};
each('public/trips/','public/data/trips/',/^\d+-\d+\.json$/,packTrip,unpackTrip);
each('public/data/seoul-pois/','public/data/pois/',/\.json$/,v=>Buffer.from(JSON.stringify(v)),b=>JSON.parse(Buffer.from(b).toString()));
const json=(v:unknown)=>Buffer.from(JSON.stringify(v)),parse=(b:Uint8Array)=>JSON.parse(Buffer.from(b).toString());
each('public/data/seoul/','public/data/wide/',/^(manifest|terrain|horizon|tunnels)\.json$/,json,parse);
each('public/data/','public/data/wide/',/^seoul-(skyline|street-features)\.json$/,json,parse);
