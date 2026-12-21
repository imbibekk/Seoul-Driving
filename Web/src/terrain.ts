export type TerrainData={x0:number;z0:number;step:number;cols:number;rows:number;values:number[];baseline:number};
export class Terrain {
 constructor(public data:TerrainData){}
 height(x:number,z:number){const d=this.data,xx=Math.max(0,Math.min(d.cols-1.001,(x-d.x0)/d.step)),zz=Math.max(0,Math.min(d.rows-1.001,(z-d.z0)/d.step)),i=Math.floor(xx),j=Math.floor(zz),u=xx-i,v=zz-j;const vertex=(i:number,j:number)=>{const x=d.x0+i*d.step,z=d.z0+j*d.step,blend=Math.max(0,Math.min(1,Math.max((Math.abs(x)-700)/300,(Math.abs(z)-900)/300)));return (d.values[j*d.cols+i]-d.baseline)*blend*blend*(3-2*blend);};const a=vertex(i,j),b=vertex(i+1,j),c=vertex(i,j+1),e=vertex(i+1,j+1);return u+v<=1?a+(b-a)*u+(c-a)*v:e+(c-e)*(1-u)+(b-e)*(1-v);}
}
