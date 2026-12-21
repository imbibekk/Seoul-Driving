import type {TerrainData} from './terrain';
import type {TileData} from './streaming';
import type {PreparedTile} from './tile-geometry';
type Result={prepared:PreparedTile;ms:number};
/** A single worker keeps peak memory bounded; sequential nearest-first streaming supplies backpressure. */
export class TileWorkerPool {
 private worker:Worker|null;private id=0;private pending=new Map<number,{resolve:(r:Result)=>void;reject:(e:Error)=>void;timer:ReturnType<typeof setTimeout>}>();
 constructor(private terrain:TerrainData){this.worker=this.create();}
 private create(){const w=new Worker(new URL('./tile.worker.ts',import.meta.url),{type:'module'});w.postMessage({type:'init',terrain:this.terrain});w.onmessage=({data})=>{const p=this.pending.get(data.id);if(!p)return;clearTimeout(p.timer);this.pending.delete(data.id);if(data.error)p.reject(new Error(data.error));else p.resolve(data);};w.onerror=()=>this.reset('Tile worker failed');return w;}
 private reset(message:string){this.worker?.terminate();this.worker=null;for(const p of this.pending.values()){clearTimeout(p.timer);p.reject(new Error(message));}this.pending.clear();}
 build(tile:TileData){if(!this.worker)this.worker=this.create();const id=++this.id;return new Promise<Result>((resolve,reject)=>{const timer=setTimeout(()=>this.reset('Tile geometry timed out'),30000);this.pending.set(id,{resolve,reject,timer});this.worker!.postMessage({type:'tile',id,tile});});}
 dispose(){this.worker?.terminate();this.worker=null;for(const p of this.pending.values()){clearTimeout(p.timer);p.reject(new Error('Tile worker disposed'));}this.pending.clear();}
}
