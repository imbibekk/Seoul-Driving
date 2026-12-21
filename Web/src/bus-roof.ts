import * as T from 'three';

/** Cross-sections of the raised equipment cover on the low-floor CNG bus.
 * The leading end slopes up from the cab. The back drops almost vertically. */
export function busRoofCover(){
 const profile=[
  [-4.45,.83,.10],[-4.29,.91,.22],[-3.92,.97,.52],[-3.57,.98,.62],
  [-.64,.98,.62],[-.44,.97,.58],[-.30,.93,.39],[-.22,.89,.10]
 ];
 const positions:number[]=[],indices:number[]=[];
 const bottom=2.93;
 for(const [z,r,h] of profile){
  for(const [u,v] of [[-1,0],[-1,.25],[-.97,.71],[-.92,.92],[-.81,1],[.81,1],[.92,.92],[.97,.71],[1,.25],[1,0]]){
   positions.push(u*r,bottom+v*h,z);
  }
 }
 const n=10;
 for(let i=0;i<profile.length-1;i++)for(let j=0;j<n-1;j++){
  const a=i*n+j,b=a+1;
  indices.push(a,a+n,b,b,a+n,b+n);
 }
 for(const rear of [false,true]){
  const ring=rear?(profile.length-1)*n:0,cap=positions.length/3;
  positions.push(...positions.slice(ring*3,(ring+n)*3));
  for(let j=1;j<n-1;j++)indices.push(cap,cap+(rear?j+1:j),cap+(rear?j:j+1));
 }
 const g=new T.BufferGeometry();g.setAttribute('position',new T.Float32BufferAttribute(positions,3));g.setIndex(indices);g.computeVertexNormals();return g;
}
