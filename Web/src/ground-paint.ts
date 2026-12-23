import {aboveGround} from './buried-ways';
import type {Building,Ring,Road} from './city';
import type {TileData} from './streaming';
import {isDeckRoad} from './bridge-kind';
import {OPEN_GROUND,LOT,PAVED,paintLots} from './lots';
export type Brush=CanvasRenderingContext2D|OffscreenCanvasRenderingContext2D;
export function polygon(c:Brush,ring:Ring,holes:Ring[]=[],color:string){c.fillStyle=color;c.beginPath();for(const r of [ring,...holes]){r.forEach((p,i)=>i?c.lineTo(p[0],p[1]):c.moveTo(p[0],p[1]));c.closePath();}c.fill('evenodd');}
function drawRoad(c:Brush,r:Road,width:number,color:string,dash:number[]=[]){c.strokeStyle=color;c.lineWidth=width;c.lineJoin='round';c.lineCap='round';c.setLineDash(dash);c.beginPath();r.points.forEach((p,i)=>i?c.lineTo(p[0],p[1]):c.moveTo(p[0],p[1]));c.stroke();c.setLineDash([]);}
/** Sets the brush to world metres for a tile. */
export function tileBrush(c:Brush,[x0,z0,x1,z1]:number[],resolution:number){c.setTransform(resolution/(x1-x0),0,0,resolution/(z1-z0),-x0*resolution/(x1-x0),-z0*resolution/(z1-z0));}
export function paintRoads(c:Brush,roads:Road[]){for(const r of roads){const foot=['footway','path','pedestrian','cycleway'].includes(r.kind);drawRoad(c,r,r.width+2,foot?PAVED:'#d6d4c6');// The street mesh covers the asphalt. Painting it narrower keeps the blurred edge underneath: halfway between asphalt and paving
 // lies the grey that urbanGround() reads as a yard, which drew a dark line along every kerb.
 drawRoad(c,r,foot?r.width:Math.max(r.width*.5,r.width-3),foot?PAVED:'#555d61');
 // Han River bike paths (한강 자전거도로) are dark asphalt with a dashed yellow centre line, not the beige of footpaths.
 if(r.kind==='cycleway'){const w=Math.max(2.6,r.width);drawRoad(c,r,w,'#4c5356');drawRoad(c,r,.45,'#d9b347',[3,3]);}
 if(r.width>7){drawRoad(c,r,.5,r.oneway?'#dce0d7':'#d7b253',r.oneway?[4,7]:[]);}}}
/** Ground colours of a tile, painted from its map records. Runs in a worker where the browser allows it. */
export function paintGround(c:Brush,data:TileData){
 const [x0,z0,x1,z1]=data.bounds,roads=aboveGround(data.roads.filter(r=>!isDeckRoad(r)));
 c.fillStyle=OPEN_GROUND;c.fillRect(x0,z0,x1-x0,z1-z0);paintLots(c as CanvasRenderingContext2D,roads,data.buildings as Building[],data.edges);
 // Land-use polygons can include entire developed blocks. Retain the mapped
 // park, but keep its raster mask off the street shoulders and building bases.
 for(const a of data.areas)if(a.kind!=='water')polygon(c,a.ring,a.holes,['forest','wood','scrub'].includes(a.kind)?'#6d8b60':'#94a771');
 for(const b of data.buildings){
  if(b.palace||b.ring.length<3)continue;
  c.beginPath();b.ring.forEach(([x,z],i)=>i?c.lineTo(x,z):c.moveTo(x,z));c.closePath();
  c.lineWidth=2.6;c.strokeStyle=LOT;c.stroke();
 }
 for(const r of roads)if(r.width>=5.5&&r.width<7&&r.kind==='residential')drawRoad(c,r,r.width+2.2,LOT);
 for(const a of data.areas)if(a.kind==='water')polygon(c,a.ring,a.holes,'#448e99');
 paintRoads(c,roads);
}
