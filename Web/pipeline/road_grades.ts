// Measures how the driven surface rises and falls along every route. Usage: node --import tsx pipeline/road_grades.ts [terrain.json]
import {readFileSync,readdirSync} from 'node:fs';import {gunzipSync} from 'node:zlib';
import {Terrain} from '../src/terrain.ts';import {unpackTrip} from '../src/trip-pack.ts';
const terrain=new Terrain(JSON.parse(readFileSync(process.argv[2]??'public/data/seoul/terrain.json','utf8')));
let skipped=0;const seen=new Set<string>(),game:number[]=[],own:number[]=[],kinkG:number[]=[],kinkO:number[]=[],diff:number[]=[];const worst:[number,number,number,number,string][]=[];
for(const f of readdirSync('public/data/trips').filter(f=>f.endsWith('.bin'))){const p=unpackTrip(gunzipSync(readFileSync('public/data/trips/'+f))).points;
 for(let i=20;i+20<p.length;i+=5){const [x,z]=p[i],k=Math.round(x/6)+','+Math.round(z/6);if(seen.has(k))continue;seen.add(k);
  let a=i,b=i;while(a>0&&p[i][2]-p[a][2]<10)a--;while(b<p.length-1&&p[b][2]-p[i][2]<10)b++;
  const l=p[i][2]-p[a][2],r=p[b][2]-p[i][2];if(l<5||r<5)continue;
  const g=[a,i,b].map(j=>terrain.height(p[j][0],p[j][1])),o=[a,i,b].map(j=>p[j][4]);
  if(Math.max(...g.map((v,n)=>Math.abs(v-o[n])))>3){skipped++;continue;}const G=(g[2]-g[0])/(l+r),O=(o[2]-o[0])/(l+r),K=Math.abs((g[2]-g[1])/r-(g[1]-g[0])/l),Q=Math.abs((o[2]-o[1])/r-(o[1]-o[0])/l);
  game.push(Math.abs(G));own.push(Math.abs(O));kinkG.push(K);kinkO.push(Q);diff.push(g[1]-o[1]);worst.push([Math.abs(G)-Math.abs(O),x,z,G,f]);}}
const q=(a:number[],s=1)=>{const b=[...a].sort((m,n)=>m-n);return [.05,.5,.9,.99,.999].map(t=>+(b[Math.floor(t*(b.length-1))]*s).toFixed(1)).join(' ');};
console.log(game.length,'places at street level,',skipped,'on bridges or in tunnels left out. percentiles 5 50 90 99 99.9');console.log('grade % game',q(game,100),'| unreal',q(own,100));console.log('kink % game',q(kinkG,100),'| unreal',q(kinkO,100));console.log('game minus unreal height m',q(diff));
console.log('over 8% grade: game',game.filter(v=>v>.08).length,'unreal',own.filter(v=>v>.08).length,' kink over 4%: game',kinkG.filter(v=>v>.04).length,'unreal',kinkO.filter(v=>v>.04).length);
worst.sort((a,b)=>b[0]-a[0]);console.log(worst.slice(0,12).map(w=>w.map(v=>typeof v==='number'?+v.toFixed(2):v).join(' ')).join('\n'));
