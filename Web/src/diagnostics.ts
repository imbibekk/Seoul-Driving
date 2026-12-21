/** Bounded frame history; loading and suspended tabs are not driving samples. */
export class FrameHistory {
 private samples:number[]=[];private cursor=0;longFrames=0;
 add(ms:number){if(!Number.isFinite(ms)||ms<=0)return;if(ms>50)this.longFrames++;if(this.samples.length<1800)this.samples.push(ms);else{this.samples[this.cursor]=ms;this.cursor=(this.cursor+1)%1800;}}
 snapshot(){const s=[...this.samples].sort((a,b)=>a-b),q=(p:number)=>s.length?+s[Math.min(s.length-1,Math.floor(s.length*p))].toFixed(2):0;return {samples:s.length,p50:q(.5),p95:q(.95),p99:q(.99),longFrames:this.longFrames};}
}
export const CAPTURE_POSES:Record<string,{x:number;z:number;yaw:number;camera?:string}>={exit6:{x:-115,z:438.6,yaw:1.72},avenue:{x:24,z:220,yaw:0},junction:{x:23,z:475,yaw:0},kyobo:{x:24,z:375,yaw:0},frontage:{x:29,z:100,yaw:Math.PI/2},palace:{x:15,z:-90,yaw:0},cityhall:{x:18,z:820,yaw:Math.PI},sungnyemun:{x:-59,z:1251.8,yaw:-2.876},overview:{x:24,z:220,yaw:0,camera:'overview'}};
