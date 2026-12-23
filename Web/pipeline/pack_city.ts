// Packs the mapped city: public/data/seoul/<tile>.json and its lot edges into public/data/city/<tile>.bin, checking that every record survives exactly.
// Usage: node --import tsx pipeline/pack_city.ts
import {readFileSync,writeFileSync,mkdirSync,readdirSync,rmSync,existsSync} from 'node:fs';import {gzipSync,constants} from 'node:zlib';import {isDeepStrictEqual} from 'node:util';
import {packTile,unpackTile} from '../src/city-pack.ts';
const from='public/data/',out=from+'city/';rmSync(out,{recursive:true,force:true});mkdirSync(out,{recursive:true});
const total={tiles:0,json:0,packed:0,buildings:0,roads:0,areas:0,points:0,decodeMs:0};let worst=0;
for(const f of readdirSync(from+'seoul').filter(f=>/^-?\d+_-?\d+\.json$/.test(f)).sort()){
 const text=readFileSync(from+'seoul/'+f,'utf8'),key=f.slice(0,-5),tile=JSON.parse(text),e=from+'seoul-edges/'+f,edges=existsSync(e)?JSON.parse(readFileSync(e,'utf8')):[];
 const raw=packTile(tile,edges),t=performance.now(),back=unpackTile(raw) as any;total.decodeMs+=performance.now()-t;const {edges:e2=[],...rest}=back;
 if(!isDeepStrictEqual(rest,tile)||!isDeepStrictEqual(e2,edges))throw Error('Tile '+key+' did not survive packing');
 const zip=gzipSync(raw,{level:9,memLevel:9,strategy:constants.Z_DEFAULT_STRATEGY});writeFileSync(out+key+'.bin',zip);
 total.tiles++;total.json+=Buffer.byteLength(text);total.packed+=zip.length;worst=Math.max(worst,zip.length);total.buildings+=tile.buildings.length;total.roads+=tile.roads.length;total.areas+=tile.areas.length;
 for(const b of tile.buildings)total.points+=b.ring.length;for(const r of tile.roads)total.points+=r.points.length;
}
console.log(JSON.stringify({...total,decodeMs:+(total.decodeMs/total.tiles).toFixed(2)+' per tile',jsonMB:+(total.json/1e6).toFixed(1),packedMB:+(total.packed/1e6).toFixed(1),medianLimitKB:Math.round(worst/1024)}));
