import {prepareTile} from './tile-geometry';
import {Terrain,type TerrainData} from './terrain';
import {inflate,unpackTile} from './city-pack';
import {paintGround,tileBrush} from './ground-paint';
import {aboveGround} from './buried-ways';
import {BridgeDecks} from './bridges';
import type {TileData} from './streaming';
import type {TileOptions} from './tile-workers';
import type {Road} from './city';
let terrain:Terrain;
type Message={type:string;terrain?:TerrainData;id:number;tile:TileData;zipped:ArrayBuffer;options:TileOptions;roads:Road[]};
/** Every buffer and picture in an answer changes hands instead of being copied. */
function answer(result:Record<string,unknown>){const moved=new Set<Transferable>();const visit=(v:unknown)=>{if(ArrayBuffer.isView(v))moved.add(v.buffer as ArrayBuffer);else if(typeof ImageBitmap!=='undefined'&&v instanceof ImageBitmap)moved.add(v);else if(v&&typeof v==='object')Object.values(v).forEach(visit);};visit(result);self.postMessage(result,{transfer:[...moved]});}
self.onmessage=async({data}:{data:Message})=>{
 if(data.type==='init'){terrain=new Terrain(data.terrain!);return;}
 try{const start=performance.now();
  if(data.type==='decks'){const b=new BridgeDecks((x,z)=>terrain.height(x,z));b.build(data.roads);answer({id:data.id,decks:b.parts(),ms:performance.now()-start});return;}
  if(data.type==='tile'){answer({id:data.id,prepared:prepareTile(data.tile,terrain),ms:performance.now()-start});return;}
  const raw=await inflate(data.zipped),tile=unpackTile(raw),{skip,resolution,preview}=data.options,result:Record<string,unknown>={id:data.id,raw};
  const core=new Set(skip??[]);tile.renderRoads=aboveGround(tile.roads.filter(r=>!core.has(r.id)));
  result.prepared=prepareTile(tile,terrain);
  if(typeof OffscreenCanvas!=='undefined'){const canvas=new OffscreenCanvas(resolution,resolution),c=canvas.getContext('2d');
   if(c){tileBrush(c,tile.bounds,resolution);paintGround(c,tile);const small=new OffscreenCanvas(preview,preview),s=small.getContext('2d')!;s.imageSmoothingQuality='high';s.drawImage(canvas,0,0,preview,preview);result.preview=small.transferToImageBitmap();result.ground=canvas.transferToImageBitmap();}}
  result.ms=performance.now()-start;answer(result);
 }catch(e){self.postMessage({id:data.id,error:String(e)});}
};
