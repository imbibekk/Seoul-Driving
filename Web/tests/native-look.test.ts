import test from 'node:test';
import assert from 'node:assert/strict';
import {existsSync,readdirSync,readFileSync} from 'node:fs';
import {gunzipSync} from 'node:zlib';
import {readClip} from '../src/citizens';
import * as T from 'three';
import {cascadeChunk,aimShadow,alignSky} from '../src/realism';
import {fieldLevel} from '../src/glazing';
import {FLEET,fleetKind,plateText} from '../src/fleet';
import {atmosphere} from '../src/live-seoul';
import {DriverHead,limitAt,seatFov} from '../src/driver-seat';
import {QualityController} from '../src/quality';
import {lampGlow,streetLight} from '../src/street-light';

test('every fleet vehicle has its models and a plausible wheelbase',()=>{
 for(const {body,rim,axles} of Object.values(FLEET)){
  for(const name of [body,rim,body+'Far'])assert.ok(existsSync(new URL(`../public/models/fleet/${name}.glb`,import.meta.url)),name);
  assert.ok(axles.front<0&&axles.rear>0);assert.ok(axles.rear-axles.front>2.4&&axles.rear-axles.front<3);assert.ok(axles.radius>.29&&axles.radius<.37);
 }
});
test('traffic mixes body types and never picks a taxi by chance',()=>{
 const seen=new Set(Array.from({length:300},(_,i)=>fleetKind(i)));
 assert.deepEqual([...seen].sort(),['crossover','fastback','hatch','sedan','truck']);assert.equal(fleetKind(41),fleetKind(41));
});
test('plates follow the private and commercial Korean formats',()=>{
 for(let i=0;i<64;i++){assert.match(plateText(i,false),/^\d{3}[가-힣] \d{4}$/);assert.match(plateText(i,true),/^서울 3\d[바사아자] \d{4}$/);}
});
test('two shadow ranges replace the single sun shadow only when both exist',()=>{
 const chunk=T.ShaderChunk.lights_fragment_begin;assert.match(chunk,/NUM_DIR_LIGHT_SHADOWS == 2/);
 assert.throws(()=>cascadeChunk('changed'),/Unexpected/);
});
test('small movements leave the shadow grid in place',()=>{
 const sun=new T.DirectionalLight(),offset=new T.Vector3(-400,470,300);sun.shadow.mapSize.setScalar(4096);const c=sun.shadow.camera;c.left=-150;c.right=150;
 const right=new T.Vector3().crossVectors(new T.Vector3(0,1,0),offset.clone().normalize()).normalize(),texel=300/4096;
 for(const step of [0,.013,.4,7.77]){aimShadow(sun,new T.Vector3(100+step,2,-40),offset);const k=sun.target.position.dot(right)/texel;assert.ok(Math.abs(k-Math.round(k))<1e-3);}
});
test('the sky photograph is turned to the scene sun and its disc is capped',()=>{
 const w=64,h=32,data=new Uint16Array(w*h*4).fill(T.DataUtils.toHalfFloat(.5));const at=(8*w+50)*4;for(let i=0;i<3;i++)data[at+i]=T.DataUtils.toHalfFloat(5000);
 const sky=new T.DataTexture(data,w,h,T.RGBAFormat,T.HalfFloatType),sun=new T.Vector3(-400,470,300);alignSky(sky,sun);
 let peak=0;for(const v of sky.image.data as Uint16Array)peak=Math.max(peak,T.DataUtils.fromHalfFloat(v));
 assert.ok(peak<5000);assert.ok(Number.isFinite(sun.y)&&sun.y>0);
});
test('rain shortens the view and reflected heights keep their order',()=>{
 const base={cloudCover:20,weatherCode:0,precipitation:0,visibility:24000,pm25:12,temperature:18} as Parameters<typeof atmosphere>[1];
 assert.ok(atmosphere(40,{...base!,weatherCode:63,precipitation:3}).fogFar<atmosphere(40,base).fogFar*.4);
 assert.ok(fieldLevel(0)>0&&fieldLevel(60)>fieldLevel(20)&&fieldLevel(9999)===255);
});
test('every walking figure decodes, stands at human height and keeps a foot on the ground',()=>{
 const folder=new URL('../public/models/people/',import.meta.url),files=readdirSync(folder).filter(f=>/^person\d+\.bin$/.test(f));assert.equal(files.length,19);
 for(const file of files){
  const raw=gunzipSync(readFileSync(new URL(file,folder))),{head,near,far,data}=readClip(raw.buffer.slice(raw.byteOffset,raw.byteOffset+raw.length) as ArrayBuffer);
  assert.ok(head.stature>1.5&&head.stature<1.95,file);assert.ok([...near,...far].every(i=>i<head.verts),file);
  for(let f=0;f<head.frames;f++){let low=9;for(let i=0;i<head.verts;i++)low=Math.min(low,data[(f*head.verts+i)*4+1]/12000);assert.ok(Math.abs(low)<.05,`${file} frame ${f}: ${low}`);}
  if(head.hand)assert.equal(head.hand.length,17);
 }
});
test('street light reaches every lit built-in material and shares one set of uniforms',()=>{
 assert.ok(T.ShaderChunk.lights_fragment_end.includes('uStreetLight')&&T.ShaderChunk.lights_pars_begin.includes('uStreetRect'));
 const a=T.UniformsUtils.clone(T.ShaderLib.standard.uniforms) as Record<string,T.IUniform>,b=T.UniformsUtils.clone(T.ShaderLib.lambert.uniforms) as Record<string,T.IUniform>;
 assert.equal(a.uStreetRect,streetLight.rect);assert.equal(b.uStreetLight,streetLight.map);
 assert.equal((T.UniformsUtils.clone(T.ShaderLib.basic.uniforms) as Record<string,T.IUniform>).uStreetRect,undefined);
});
test('every figure faces outward, near and far',()=>{
 const folder=new URL('../public/models/people/',import.meta.url);
 for(const file of readdirSync(folder).filter(f=>/^person\d+\.bin$/.test(f))){
  const raw=gunzipSync(readFileSync(new URL(file,folder))),c=readClip(raw.buffer.slice(raw.byteOffset,raw.byteOffset+raw.byteLength) as ArrayBuffer),at=(i:number)=>new T.Vector3().fromArray(c.data,(16*c.head.verts+i)*4);
  for(const index of [c.near,c.far]){let volume=0;for(let t=0;t<index.length;t+=3){const [a,b,d]=[at(index[t]),at(index[t+1]),at(index[t+2])];volume+=a.dot(b.cross(d))/6/12000**3;}
   assert.ok(volume>.03&&volume<.25,`${file} encloses ${volume.toFixed(3)} m³`);}
 }
});
test('automatic quality steps down within seconds, however slow the computer, and ignores pauses',()=>{
 for(const ms of [30,60,220,450]){const q=new QualityController('auto');let t=0;while(!q.frame(ms)&&t<60000)t+=ms;assert.ok(t>3000&&t<6000,`${ms} ms frames took ${t} ms`);}
 const steady=new QualityController('auto');for(let i=0;i<5000;i++)assert.equal(steady.frame(i%200?16:3000),false);
});
test('wipers sweep out and back in rain, pause longer in drizzle and stay parked when dry',()=>{
 const run=(rain:number)=>{const h=new DriverHead();let peak=0,moving=0;for(let i=0;i<3600;i++){h.update(1/60,8,0,rain,0);peak=Math.max(peak,h.blade);if(h.active)moving++;}return {peak,moving};};
 const dry=run(0),drizzle=run(.25),storm=run(1);
 assert.equal(dry.peak,0);assert.ok(drizzle.peak>77&&drizzle.peak<=78);assert.ok(storm.moving>drizzle.moving*1.3);
});
test('the driver sees 99 degrees across on a wide screen and a sane view on any phone',()=>{
 const across=(a:number)=>2*Math.atan(Math.tan(seatFov(a)*Math.PI/360)*a)*180/Math.PI;
 assert.ok(Math.abs(across(16/9)-99)<.1);for(const a of [.46,.75,1,2.2,3.5]){const f=seatFov(a);assert.ok(f>=48&&f<=78);}
});
test('the dashboard shows the mapped limit of the road under the car, or none',()=>{
 const road=(z:number,maxspeed?:string,kind='primary')=>({points:[[-50,z],[50,z]],width:10,kind,maxspeed});
 const roads=[road(0,'60'),road(30,'30'),road(60),road(1,'5','footway')];
 assert.equal(limitAt(roads,0,1),60);assert.equal(limitAt(roads,0,29),30);assert.equal(limitAt(roads,0,60),undefined);assert.equal(limitAt(roads,0,200),undefined);
});
test('street lamps reach every lit material and stay off by day',()=>{
 const u=T.UniformsUtils.clone(T.ShaderLib.standard.uniforms) as Record<string,T.IUniform>;
 assert.equal(u.uLampGlow,lampGlow.map);assert.equal(u.uLampRect,lampGlow.rect);assert.equal(u.uLampGround,lampGlow.ground);
 assert.equal(lampGlow.rect.value.w,0);
});
