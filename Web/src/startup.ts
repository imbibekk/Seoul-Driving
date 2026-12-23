import type * as T from 'three';
import {inflate} from './city-pack';
/**
 * Download order. The map comes first, because nothing can be driven without it; then the cars. The sky, the crowd and distant car models follow once the city can be driven.
 * Without this the browser shares a slow connection equally between everything.
 */
const requested=new Map<string,Promise<Response>>();
let openMap!:()=>void,openScenery!:()=>void,openCrowd!:()=>void;
/** Resolves once the map has arrived. */
export const mapArrived=new Promise<void>(r=>openMap=r);
/** Resolves once the city can be driven. */
export const playable=new Promise<void>(r=>openScenery=r);
/** Resolves once the sky has arrived as well. */
export const skyArrived=new Promise<void>(r=>openCrowd=r);
if(typeof window==='undefined'){openMap();openScenery();openCrowd();}
/** Requests everything the first view needs at once. */
export function requestMap(urls:string[],others:Promise<unknown>[]=[]){
 for(const url of urls)requested.set(url,fetch(url,{priority:'high'} as RequestInit).then(async r=>new Response(await r.arrayBuffer(),{status:r.status,headers:{'content-type':r.headers.get('content-type')??''}})));
 void Promise.allSettled([...requested.values(),...others]).then(openMap);
}
export const nowPlayable=()=>openScenery();
export const skyDone=()=>openCrowd();
/** The response already on its way, or a new request. */
/** A large record file from data/wide (pipeline/pack_trips.ts), unzipped. */
export async function wideFile(name:string){const r=await mapFile(`./data/wide/${name}.bin`);return r.ok?new Response(await inflate(await r.arrayBuffer()) as Uint8Array<ArrayBuffer>):r;}
export function mapFile(url:string){const early=requested.get(url);requested.delete(url);return early??fetch(url);}

let prepare:((o:T.Object3D,textures:T.Texture[])=>Promise<void>)|undefined;
export function onPrepare(run:NonNullable<typeof prepare>){prepare=run;}
/** Compiles and uploads late arrivals a little at a time, so they can appear without a stutter. */
export const prepareLate=async(o:T.Object3D,textures:T.Texture[]=[])=>{await prepare?.(o,textures);};
