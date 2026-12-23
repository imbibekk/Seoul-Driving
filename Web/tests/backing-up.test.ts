import test from 'node:test';import assert from 'node:assert/strict';
import {Traffic,circlesOverlap,bodyCircles} from '../src/traffic.ts';
// Two lanes that run together, with a car on each side by side at the join.
const lanes=[{id:'a',name:'종로',speed:8,level:0,points:[[2000,2000],[2000,1800]]},{id:'b',name:'종로',speed:8,level:0,points:[[2004,2000],[2004,1912],[2000,1900],[2000,1800]]}];
test('two cars locked nose to flank at a merge sort themselves out',()=>{
 const t=new Traffic({version:1,routes:lanes,edges:[],nodes:{}} as never,1);
 assert.ok(t.agents.length>=2);
 const [a,b]=[t.agents.find(q=>q.route.id==='a')!,t.agents.find(q=>q.route.id==='b')!];
 for(const q of t.agents)q.active=q===a||q===b;
 const put=(q:typeof a,z:number,x:number,yaw:number,d:number)=>{q.distance=d;q.speed=0;q.pose={x,z,yaw,speed:0};q.wait=60;};
 put(a,1904,2000,0,96);put(b,1905.5,2001.9,-.32,95);
 let apart=true;for(let i=0;i<60*40;i++){t.tick(1/60,[],()=>true,()=>true);if(i>600&&a.active&&b.active&&circlesOverlap(bodyCircles(a.pose),bodyCircles(b.pose),-.4))apart=false;}
 assert.ok(apart);assert.ok(!a.active||a.distance>150,'the first car drove on');assert.ok(!b.active||b.distance>130,'the second followed');
});
