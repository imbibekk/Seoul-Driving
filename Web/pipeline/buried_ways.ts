// Lists the stretches of mapped surface ways that run in a roofed approach to a tunnel, so that they are not drawn on the hill above it: node --import tsx pipeline/buried_ways.ts
import {readFileSync,writeFileSync} from 'node:fs';import {Tunnels,roofed} from '../src/tunnels.ts';import {Terrain} from '../src/terrain.ts';
const t=new Terrain(JSON.parse(readFileSync('public/data/seoul/terrain.json','utf8'))),tunnels=new Tunnels(JSON.parse(readFileSync('public/data/seoul/tunnels.json','utf8')),(x,z)=>t.height(x,z)),out:Record<string,number[][]>={};let metres=0;
for(const s of tunnels.strips){const D=tunnels.depth(s);s.points.forEach((p,i)=>{if(roofed(s,D[i])){(out[s.way]??=[]).push([Math.round(p[0]),Math.round(p[1])]);if(i)metres+=Math.hypot(p[0]-s.points[i-1][0],p[1]-s.points[i-1][1]);}});}
for(const k in out)out[k]=out[k].filter((_,i,a)=>i%3===0||i===a.length-1);
writeFileSync('src/buried-ways.json',JSON.stringify(out));console.log(Object.keys(out).length,'ways,',Math.round(metres),'m roofed');
