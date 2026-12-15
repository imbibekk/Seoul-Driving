import {bank} from './hongdae.json'
// Close the north bank outside the render bounds. The opposite bank is off map.
export const river=[...bank,[bank.at(-1)[0],2800],[bank[0][0],2800]]
export function inPolygon(x,z,p){
 let inside=false
 for(let i=0,j=p.length-1;i<p.length;j=i++){
  const [a,b]=p[i],[u,v]=p[j]
  if((b>z)!=(v>z)&&x<(u-a)*(z-b)/(v-b)+a)inside=!inside
 }
 return inside
}
export function inRiver(x,z){return z>200&&inPolygon(x,z,river)}
