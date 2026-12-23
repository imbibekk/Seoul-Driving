import type {Building,Ring,Road} from './city';
/** Unmapped ground, laid out as the native ground material does it: grass on open land, weathered concrete within 8 m of any
 * road or building, and block paving only in the strip beside the road. urbanGround() tells the three apart by these colours. */
export const OPEN_GROUND='#94a771',LOT='#a9aaa2',PAVED='#d6d4c6';
const narrow=(r:Road)=>['footway','path','cycleway'].includes(r.kind);
/** A neighbouring tile's outline whose yard or pavement reaches into this one: 0 building, 1 road, 2 path; width; flat x,z list. */
export type LotEdge=[kind:number,width:number,points:number[]];
export function paintLots(c:CanvasRenderingContext2D,roads:Road[],buildings:Building[],edges:LotEdge[]=[]){
 const trace=(ring:Ring)=>{c.beginPath();ring.forEach((p,i)=>i?c.lineTo(p[0],p[1]):c.moveTo(p[0],p[1]));};
 c.lineJoin=c.lineCap='round';
 const along=(r:Road,width:number,color:string)=>{trace(r.points);c.strokeStyle=color;c.lineWidth=width;c.stroke();};
 const around=(b:Building,width:number,color:string)=>{if(b.ring.length<3)return;trace(b.ring);c.closePath();c.fillStyle=c.strokeStyle=color;c.lineWidth=width;c.fill();c.stroke();};
 for(const r of roads)along(r,r.width+(narrow(r)?3:16),LOT);
 for(const b of buildings)around(b,16,LOT);
 const beyond=(p:number[],width:number,color:string,closed:boolean)=>{c.beginPath();for(let i=0;i<p.length;i+=2)i?c.lineTo(p[i],p[i+1]):c.moveTo(p[i],p[i+1]);if(closed)c.closePath();c.strokeStyle=color;c.lineWidth=width;c.stroke();};
 for(const [kind,width,p] of edges)beyond(p,kind?width+(kind===2?3:16):16,LOT,!kind);
 // Palace courts and gate plazas are laid in stone throughout.
 for(const b of buildings)if(b.palace)around(b,60,PAVED);
 for(const [kind,width,p] of edges)if(kind===1)beyond(p,width+5.6,PAVED,false);
 for(const r of roads)if(!narrow(r))along(r,r.width+5.6,PAVED);
}
