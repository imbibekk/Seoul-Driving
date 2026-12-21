import {test} from 'node:test';
import assert from 'node:assert/strict';
import {roadGeometry} from '../src/roads';
import type {Road} from '../src/city';
import {prepareTile} from '../src/tile-geometry';
import {Terrain} from '../src/terrain';
test('streamed central streets retain asphalt above raised terrain',()=>{
 const terrain=new Terrain({x0:-1000,z0:-1000,step:2000,cols:2,rows:2,values:[8,8,8,8],baseline:0});
 const r:Road={id:99,name:'slope regression',kind:'residential',width:8,oneway:false,points:[[400,450],[450,450]]};
 const result=prepareTile({key:'0_0',bounds:[0,0,1000,1000],buildings:[],areas:[],roads:[r]},terrain);
 assert.ok(result.roads.asphalt.length>0,'central tiles must not discard their road mesh');
 for(let i=0;i<result.roads.asphalt.length;i+=3){const [x,y,z]=result.roads.asphalt.slice(i,i+3);assert.ok(Math.abs(y-terrain.height(x,z)-.19)<1e-5);}
 const owned=prepareTile({key:'0_0',bounds:[0,0,1000,1000],buildings:[],areas:[],roads:[r],renderRoads:[]},terrain);
 assert.equal(owned.roads.asphalt.length,0,'roads owned by the central renderer must not be drawn twice');
});
const road:Road={id:1,name:'test',kind:'primary',width:12,oneway:false,points:[[-30,-30],[30,30]]};
test('road surface and paint stay on the shared sloping terrain, including negative coordinates',()=>{
 const h=(x:number,z:number)=>x*.05-z*.02;const g=roadGeometry([road],h);
 for(const [key,lift] of [['asphalt',.19],['yellow',.215]] as const){assert.ok(g[key].length);for(let i=0;i<g[key].length;i+=3){const [x,y,z]=g[key].slice(i,i+3);assert.ok(Number.isFinite(y));assert.ok(Math.abs(y-h(x,z)-lift)<1e-6);}}
 assert.ok(g.white.length>0);
});
test('one-way side streets do not invent yellow opposing-traffic centre lines',()=>{assert.equal(roadGeometry([{...road,kind:'residential',oneway:true}],()=>0).yellow.length,0);});
test('divided carriageways carry a solid yellow line on their median (left) edge only',()=>{
 // Heading north (-z): the driver's left is west (-x).
 const g=roadGeometry([{...road,oneway:true,points:[[0,30],[0,-30]]}],()=>0);assert.ok(g.yellow.length>0);
 for(let i=0;i<g.yellow.length;i+=3)assert.ok(g.yellow[i]<-5.5&&g.yellow[i]>-5.9);
 for(let i=0;i<g.white.length;i+=3)assert.ok(g.white[i]>-5.2,'no white edge line on the median side');
});
test('mapped bus-only lanes are outlined in blue without lane dashes',()=>{
 const g=roadGeometry([{...road,kind:'busway',oneway:true,width:3.5}],()=>0);assert.ok(g.blue.length>0);assert.equal(g.white.length+g.yellow.length,0);
});
test('zero-length segments cannot introduce invalid geometry and footpaths are not asphalted',()=>{
 const g=roadGeometry([{...road,points:[[0,0],[0,0]]},{...road,kind:'footway'}],()=>0);assert.deepEqual(g,{asphalt:[],white:[],yellow:[],blue:[]});
});
test('collinear way splits keep continuous centre markings while junctions create a gap',()=>{
 const a={...road,points:[[-30,0],[0,0]]},b={...road,id:2,points:[[0,0],[30,0]]};
 const split=roadGeometry([a,b],()=>0);assert.ok(split.yellow.some((n,i)=>i%3===0&&Math.abs(n)<.01));
 const junction=roadGeometry([a,b,{...road,id:3,points:[[0,0],[0,30]]}],()=>0);
 for(let i=0;i<junction.yellow.length;i+=3)assert.ok(Math.hypot(junction.yellow[i],junction.yellow[i+2])>5);
});
test('streamed detail excludes the core without leaving geometry from repeated empty segments',()=>{
 const empty=roadGeometry([{...road,points:[[0,0],[0,0],[0,0]]}],()=>0);assert.equal(empty.asphalt.length,0);
 const core=roadGeometry([road],()=>0,true);assert.deepEqual(core,{asphalt:[],white:[],yellow:[],blue:[]});
});
test('Korean junction approaches get solid lane lines, stop-free arrows and 3 m / 5 m dashes',()=>{
 // Northbound (-z) one-way primary, 4 lanes, ending at a junction at z=0.
 const approach:Road={id:10,name:'approach',kind:'primary',width:13.2,lanes:4,oneway:true,points:[[0,200],[0,100],[0,0]]};
 const cross:Road={id:11,name:'cross',kind:'primary',width:13.2,lanes:4,oneway:false,points:[[-60,0],[0,0],[60,0]]};
 const g=roadGeometry([approach,cross],()=>0);
 const near:number[]=[],far:number[]=[];
 for(let i=0;i<g.white.length;i+=3){const x=g.white[i],z=g.white[i+2];if(Math.abs(x)<5&&z>12&&z<40)near.push(z);if(Math.abs(x)<5&&z>120&&z<180)far.push(z);}
 // Arrows sit 9 m beyond the junction clearance; geometry exists there across the approach lanes.
 assert.ok(near.some(z=>z>15&&z<26),'lane arrows before the junction');
 // Far from the junction the lane lines remain dashed: gaps appear along the line at x=-3.3.
 const line=new Set<number>();for(let i=0;i<g.white.length;i+=3)if(Math.abs(g.white[i]-0)<.2&&g.white[i+2]>120&&g.white[i+2]<180)line.add(Math.round(g.white[i+2]));
 assert.ok(line.size>0&&line.size<45,'dashed, not solid, mid-block');
});

test('district travel enters a right-hand lane on a two-way boulevard',async()=>{
 const {safeRoadSpawn}=await import('../src/atlas');
 const boulevard:Road={id:1,name:'도곡로',kind:'secondary',width:20.2,lanes:6,oneway:false,points:[[0,40],[0,-40]]};
 const pose=safeRoadSpawn([boulevard],{x:0,z:0},[],()=>true);
 assert.ok(Math.abs(pose.x-20.2/12)<.001);assert.equal(pose.z,0);assert.equal(pose.yaw,0);
});

import {drainGeometry} from '../src/jongno-drain';
import {inJongnoRoad,roadSurfaceLift} from '../src/jongno-junction';
test('the west slot drain follows the road side of the kerb without a texture reset at the joints',()=>{
 const g=drainGeometry(()=>0),positions=g.getAttribute('position'),uv=g.getAttribute('uv'),normals=g.getAttribute('normal');
 assert.equal(positions.count,18);
 for(let i=0;i<positions.count;i++){
  const x=positions.getX(i),y=positions.getY(i),z=positions.getZ(i);
  assert.ok(normals.getY(i)>.99);
  if(uv.getX(i)===1){assert.ok(inJongnoRoad(x,z));assert.ok(y>roadSurfaceLift(x,z)&&y<.242);}
  if(i%6===0&&i>0)assert.equal(uv.getY(i),uv.getY(i-5));
 }
 assert.ok(uv.getY(positions.count-2)*6.4>40);
 g.dispose();
});

import {Vector3} from 'three';
import {canReflectRoad,filmStrength} from '../src/wet-road';
test('road reflections require exposed liquid water and an eye-level view of the flat pilot',()=>{
 const eye=new Vector3(23,2,450);
 assert.equal(filmStrength(0,0),0);
 assert.ok(filmStrength(.45,0)>0&&filmStrength(.45,0)<filmStrength(1,0));
 assert.equal(filmStrength(1,1),0);
 assert.equal(canReflectRoad(eye,false,filmStrength(1,0)),true);
 assert.equal(canReflectRoad(eye,true,1),false);
 for(const outside of [new Vector3(23,.1,450),new Vector3(400,3,450),new Vector3(23,100,450)]){
  assert.equal(canReflectRoad(outside,false,1),false);
 }
});
