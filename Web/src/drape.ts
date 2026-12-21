/** Adapted from Procedural Tokyo, Yong Su (MIT), world/drape.js.
 * Split every surface against one world-aligned terrain triangulation.
 * Copyright and license: public/licenses/tokyo-MIT.txt. */
export type Vertex=number[];
export function createDraper(height:(x:number,z:number)=>number,step=50,x0=0,z0=0){
 const clip=(poly:Vertex[],distance:(p:Vertex)=>number)=>{const out:Vertex[]=[];let a=poly.at(-1)!,da=distance(a);for(const b of poly){const db=distance(b);if((da>=0)!==(db>=0)){const t=da/(da-db);out.push(a.map((v,i)=>v+(b[i]-v)*t));}if(db>=0)out.push(b);a=b;da=db;}return out;};
 const triangle=(a:Vertex,b:Vertex,c:Vertex,emit:(a:Vertex,b:Vertex,c:Vertex)=>void)=>{const minZ=Math.min(a[1],b[1],c[1]),maxZ=Math.max(a[1],b[1],c[1]);for(let j=Math.floor((minZ-z0)/step);j<=Math.floor((maxZ-z0)/step);j++){const z=z0+j*step;let row=clip([a,b,c],p=>p[1]-z);if(row.length<3)continue;row=clip(row,p=>z+step-p[1]);if(row.length<3)continue;const minX=Math.min(...row.map(p=>p[0])),maxX=Math.max(...row.map(p=>p[0]));for(let i=Math.floor((minX-x0)/step);i<=Math.floor((maxX-x0)/step);i++){const x=x0+i*step;let cell=clip(row,p=>p[0]-x);if(cell.length<3)continue;cell=clip(cell,p=>x+step-p[0]);if(cell.length<3)continue;for(const side of [1,-1]){const poly=clip(cell,p=>side*(step-(p[0]-x)-(p[1]-z)));for(let k=1;k+1<poly.length;k++){const p=poly[0],q=poly[k],r=poly[k+1];if(Math.abs((q[0]-p[0])*(r[1]-p[1])-(q[1]-p[1])*(r[0]-p[0]))>1e-9)emit(p,q,r);}}}}};
 const segment=(a:Vertex,b:Vertex,emit:(a:Vertex,b:Vertex)=>void)=>{const cuts=[0,1];for(const [start,end] of [[a[0]-x0,b[0]-x0],[a[1]-z0,b[1]-z0],[a[0]+a[1]-x0-z0,b[0]+b[1]-x0-z0]]){if(start===end)continue;for(let k=Math.floor(Math.min(start,end)/step)+1;k*step<Math.max(start,end);k++)cuts.push((k*step-start)/(end-start));}cuts.sort((a,b)=>a-b);const at=(t:number)=>a.map((v,i)=>v+(b[i]-v)*t);for(let k=1;k<cuts.length;k++)if(cuts[k]-cuts[k-1]>1e-9)emit(at(cuts[k-1]),at(cuts[k]));};
 const append=(out:number[],a:Vertex,b:Vertex,c:Vertex,lift:number)=>triangle(a,b,c,(p,q,r)=>{for(const v of [p,q,r])out.push(v[0],height(v[0],v[1])+lift,v[1]);});
 return {triangle,segment,append};
}
