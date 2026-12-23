import type {TerrainData} from './terrain';
import type {TileData} from './streaming';
import type {PreparedTile} from './tile-geometry';
import type {DeckParts} from './bridges';
import type {Road} from './city';
export type TileOptions={skip?:number[];resolution:number;preview:number};
export type BuiltTile={prepared:PreparedTile;ms:number;raw?:Uint8Array;ground?:ImageBitmap;preview?:ImageBitmap};
type Job={worker:Slot;resolve:(r:any)=>void;reject:(e:Error)=>void;timer:ReturnType<typeof setTimeout>};
type Slot={worker:Worker;jobs:number};
/** Builds tiles and bridge decks away from the driving thread. Workers start as they are needed, up to `size`. */
export class TileWorkerPool {
 private slots:Slot[]=[];private id=0;private pending=new Map<number,Job>();
 constructor(private terrain:TerrainData,readonly size=1){this.create();}
 private create(){const w=new Worker(new URL('./tile.worker.ts',import.meta.url),{type:'module'}),slot:Slot={worker:w,jobs:0};w.postMessage({type:'init',terrain:this.terrain});w.onmessage=({data})=>{const p=this.pending.get(data.id);if(!p)return;clearTimeout(p.timer);this.pending.delete(data.id);p.worker.jobs--;if(data.error)p.reject(new Error(data.error));else p.resolve(data);};w.onerror=()=>this.reset(slot,'Tile worker failed');this.slots.push(slot);return slot;}
 private reset(slot:Slot,message:string){slot.worker.terminate();this.slots=this.slots.filter(s=>s!==slot);for(const [id,p] of [...this.pending])if(p.worker===slot){clearTimeout(p.timer);this.pending.delete(id);p.reject(new Error(message));}}
 private send<R>(message:object,transfer:Transferable[]=[]){let slot=this.slots.reduce<Slot|undefined>((a,b)=>!a||b.jobs<a.jobs?b:a,undefined);if(!slot||slot.jobs&&this.slots.length<this.size)slot=this.create();const at=slot,id=++this.id;at.jobs++;
  return new Promise<R>((resolve,reject)=>{const timer=setTimeout(()=>this.reset(at,'Tile geometry timed out'),30000);this.pending.set(id,{worker:at,resolve,reject,timer});at.worker.postMessage({...message,id},transfer);});}
 build(tile:TileData){return this.send<BuiltTile>({type:'tile',tile});}
 /** Unzips, decodes, builds and paints one city package. */
 open(zipped:ArrayBuffer,options:TileOptions){return this.send<BuiltTile>({type:'package',zipped,options},[zipped]);}
 decks(roads:Road[]){return this.send<{decks:DeckParts}>({type:'decks',roads}).then(r=>r.decks);}
 dispose(){for(const s of [...this.slots])this.reset(s,'Tile worker disposed');}
}
