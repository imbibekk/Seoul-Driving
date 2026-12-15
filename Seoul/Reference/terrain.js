// Skadi cells use latitude and longitude. Smooth the lower envelope to reduce
// surface clutter and interpolate between cells with a cubic B-spline.
import {grid,cx,cz,dx,dz} from './terrain.json'
import {inRiver} from './river.js'
const offsets=[]
for(let j=-6;j<=6;j++)for(let i=-6;i<=6;i++){
 const d2=(i*dx)**2+(j*dz)**2
 if(d2<145**2)offsets.push([i,j,Math.exp(-d2/(2*54**2))])
}
const H=grid.map((row,z)=>row.map((h,x)=>{
 let sum=0,weight=0
 for(let [i,j,w] of offsets){
  const v=grid[z+j]?.[x+i]
  if(v===undefined)continue
  const k=w*Math.exp(-v/5)
  sum+=k*v;weight+=k
 }
 // Smooth the transition to a level surface on the river side of the bank.
 const u=(x-cx)*dx,v=(z-cz)*dz
 if(inRiver(u,v))return 7
 return sum/weight
}))
function spline(a,b,c,d,t){
 return (a*(1-t)**3+b*(4-6*t*t+3*t**3)+c*(1+3*t+3*t*t-3*t**3)+d*t**3)/6
}
function interp(r,i,t){return spline(r[i-1],r[i],r[i+1],r[i+2],t)}
export function height(x,z){
 const u=Math.max(1,Math.min(H[0].length-2.001,cx+x/dx)),v=Math.max(1,Math.min(H.length-2.001,cz+z/dz))
 const i=Math.floor(u),j=Math.floor(v),t=u-i
 return spline(interp(H[j-1],i,t),interp(H[j],i,t),interp(H[j+1],i,t),interp(H[j+2],i,t),v-j)
}
export function slope(x,z,ax,az,half=2){
 return (height(x+half*ax,z+half*az)-height(x-half*ax,z-half*az))/(2*half)
}
