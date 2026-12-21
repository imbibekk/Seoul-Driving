import {prepareTile} from './tile-geometry';
import {Terrain,type TerrainData} from './terrain';
import type {TileData} from './streaming';
let terrain:Terrain;
self.onmessage=({data}:{data:{type:string;terrain?:TerrainData;id:number;tile:TileData}})=>{if(data.type==='init'){terrain=new Terrain(data.terrain!);return;}try{const start=performance.now(),prepared=prepareTile(data.tile,terrain),buffers=new Set<ArrayBuffer>();const visit=(v:unknown)=>{if(ArrayBuffer.isView(v))buffers.add(v.buffer as ArrayBuffer);else if(v&&typeof v==='object')Object.values(v).forEach(visit);};visit(prepared);self.postMessage({id:data.id,prepared,ms:performance.now()-start}, {transfer:[...buffers]});}catch(e){self.postMessage({id:data.id,error:String(e)});}};
