// Run the original profile function over a tile at a time. No network or transpiler.
import {createInterface} from "node:readline";
import {pathToFileURL} from "node:url";
const {facadeProfile,inSeongsu}=await import(pathToFileURL(process.argv[2]).href);
const kinds=["curtain","stone-office","civic","retail","brick","residential"];
for await (const line of createInterface({input:process.stdin,crlfDelay:Infinity})){
 const result=JSON.parse(line).map(b=>{
  const f=facadeProfile(b),kind=kinds.indexOf(f.family);
  // A signed bit shift in the reference can yield a negative array subscript.
  // Keep the family, using a valid entry in its palette only for missing values.
  const missing=!f.color;
  if(missing&&kind===5&&f.brickFace){
   let seed=0;for(const ch of String(b.id))seed=(seed*31+ch.charCodeAt(0))>>>0;
   f.color=['#b46a52','#9c5a45','#8a6250'][Math.abs((seed>>4)%10)%3];
  }
  if(kind<0||!/^#[\da-f]{6}$/i.test(f.color))throw Error(b.id+JSON.stringify(f));
  return [kind,f.color.slice(1),Math.round(f.bay*10),Math.round(f.window*100),Math.round(f.floor*10),Number(f.brickFace),f.label||'',Number(inSeongsu(b)),Number(missing)];
 });
 process.stdout.write(JSON.stringify(result)+'\n');
}
