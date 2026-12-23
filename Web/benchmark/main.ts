// Draws the same nine mapped tiles, trees and shadows with WebGLRenderer, WebGPURenderer, or WebGPURenderer on its WebGL2 backend.
// Materials are plain physically based ones, because the game's own surface shaders exist only as GLSL.
import * as T from 'three';
import {WebGPURenderer} from 'three/webgpu';
import {inflate,unpackTile} from '../src/city-pack';
import {prepareTile,type PackedGeometry} from '../src/tile-geometry';
import {Terrain} from '../src/terrain';
import {treeModel} from '../src/trees';
const q=new URLSearchParams(location.search),kind=q.get('renderer')??'webgl',[cx,cz]=(q.get('tile')??'-4_1').split('_').map(Number);
const get=(url:string)=>fetch(url).then(r=>{if(!r.ok)throw Error(url);return r;});
const terrain=new Terrain(await (await get('/data/seoul/terrain.json')).json());
const renderer=kind==='webgl'?new T.WebGLRenderer({antialias:true,powerPreference:'high-performance'}):new WebGPURenderer({antialias:true,powerPreference:'high-performance',forceWebGL:kind==='webgpu-gl'});
if(!(renderer instanceof T.WebGLRenderer))await renderer.init();
renderer.setSize(innerWidth,innerHeight);renderer.shadowMap.enabled=true;renderer.shadowMap.type=T.PCFSoftShadowMap;renderer.toneMapping=T.ACESFilmicToneMapping;document.body.append(renderer.domElement);
const scene=new T.Scene(),camera=new T.PerspectiveCamera(58,innerWidth/innerHeight,1,8000);scene.background=new T.Color('#9fb8d0');scene.add(new T.HemisphereLight('#cfe0f0','#8a8272',1.4));
const sun=new T.DirectionalLight('#fff4d8',3);sun.castShadow=true;sun.shadow.mapSize.setScalar(4096);Object.assign(sun.shadow.camera,{left:-150,right:150,top:150,bottom:-150,near:1,far:2000});scene.add(sun,sun.target);
const surface=(color:string,vertexColors=false)=>new T.MeshStandardMaterial({color,roughness:.85,vertexColors});
const wall=surface('#ffffff',true),roof=surface('#ffffff',true),road=surface('#3c4043'),paint=surface('#e8e8e0'),land=surface('#a9aaa2'),bark=surface('#6b5a49'),leaf=new T.MeshStandardMaterial({color:'#7d8a5a',side:T.DoubleSide});
const mesh=(g:T.BufferGeometry,m:T.Material,cast=false)=>{const o=new T.Mesh(g,m);o.castShadow=cast;o.receiveShadow=true;scene.add(o);};
const unpack=(p:PackedGeometry)=>{const g=new T.BufferGeometry();g.setAttribute('position',new T.BufferAttribute(p.position,3));g.setAttribute('normal',new T.BufferAttribute(p.normal,3));if(p.color)g.setAttribute('color',new T.BufferAttribute(p.color,3));if(p.index)g.setIndex(new T.BufferAttribute(p.index,1));return g;};
const raw=(a:Float32Array)=>{const g=new T.BufferGeometry();g.setAttribute('position',new T.BufferAttribute(a,3));g.computeVertexNormals();return g;};
for(let i=-1;i<=1;i++)for(let j=-1;j<=1;j++){
 const r=await fetch(`/data/city/${cx+i}_${cz+j}.bin`);if(!r.ok)continue;const tile=unpackTile(await inflate(await r.arrayBuffer())),p=prepareTile(tile,terrain),[x0,z0,x1,z1]=tile.bounds;
 const g=new T.PlaneGeometry(x1-x0,z1-z0,20,20).rotateX(-Math.PI/2).translate((x0+x1)/2,0,(z0+z1)/2),a=g.getAttribute('position');for(let k=0;k<a.count;k++)a.setY(k,terrain.height(a.getX(k),a.getZ(k)));g.computeVertexNormals();mesh(g,land);
 for(const w of p.walls)if(w)mesh(unpack(w),wall,true);for(const w of p.roofs)if(w)mesh(unpack(w),roof);for(const w of p.palace)mesh(unpack(w.geometry),surface('#'+w.color.toString(16).padStart(6,'0')),true);
 mesh(raw(p.roads.asphalt),road);for(const w of [p.roads.white,p.roads.yellow])if(w.length)mesh(raw(w),paint);
 const n=p.trunks.length/7,by=new Map<number,number[]>();for(let k=0;k<n;k++){const s=p.trunks[k*7+6];by.set(s,[...(by.get(s)??[]),k]);}
 for(const [s,list] of by){const model=treeModel(s,1,0);for(const [geometry,m] of [[model.wood,bark],[model.cards,leaf]] as const){const o=new T.InstancedMesh(geometry,m,list.length);list.forEach((k,x)=>o.setMatrixAt(x,new T.Matrix4().makeTranslation(p.trunks[k*7],p.trunks[k*7+1],p.trunks[k*7+2])));o.receiveShadow=true;o.computeBoundingSphere();scene.add(o);}}
}
const at={x:cx*1000+500,z:cz*1000+500};let turn=0,calls=0,triangles=0;
const cpu:number[]=[],gaps:number[]=[];let last=0;
const view=()=>{const y=terrain.height(at.x,at.z);camera.position.set(at.x,y+6,at.z);camera.lookAt(at.x+Math.sin(turn)*50,y+4,at.z-Math.cos(turn)*50);sun.position.set(at.x-400,y+650,at.z+300);sun.target.position.set(at.x,y,at.z);};
const draw=()=>{turn+=.01;view();const s=performance.now();renderer.render(scene,camera);const e=performance.now();if(last){gaps.push(e-last);cpu.push(e-s);}last=e;calls=Math.max(calls,(renderer.info.render as {calls?:number;drawCalls?:number}).drawCalls??renderer.info.render.calls);triangles=Math.max(triangles,renderer.info.render.triangles);};
const first=performance.now();view();renderer.render(scene,camera);const firstFrame=performance.now()-first;let n=0;
const median=(a:number[])=>+[...a].sort((x,y)=>x-y)[a.length>>1].toFixed(2),p99=(a:number[])=>+[...a].sort((x,y)=>x-y)[Math.floor(a.length*.99)].toFixed(2);
const loop=()=>{draw();if(++n===60){cpu.length=gaps.length=0;}if(n<760)requestAnimationFrame(loop);else (window as unknown as {result:unknown}).result={kind,backend:(renderer as unknown as {backend?:{constructor:{name:string};isWebGPUBackend?:boolean}}).backend?.isWebGPUBackend?'WebGPU':'WebGL2',firstFrame:Math.round(firstFrame),frame:+(gaps.reduce((a,b)=>a+b,0)/gaps.length).toFixed(2),p99:p99(gaps),cpu:median(cpu),calls,triangles};};
requestAnimationFrame(loop);
