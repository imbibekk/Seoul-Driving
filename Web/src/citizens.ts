import * as T from 'three';
import {prepareLate,skyArrived} from './startup';
import {seoulMonth} from './live-seoul';

/** People, outfits and walks from the native game, animated on the GPU: every vertex reads its place in the walk from a texture. */
type Head={verts:number;frames:number;near:number;far:number;stride:number;stature:number;hand?:number[][]};
interface Clip{head:Head;near:T.BufferGeometry;far:T.BufferGeometry;frames:T.DataTexture}
const SHEET=2048,NEAR=26**2;
/** Outfit tints of the native materials (linear); the first is the scanned cloth itself. */
const OUTFITS:Record<number,{amount:number;tints:number[][]}>={
 0:{amount:.88,tints:[[.335,.052,.037],[.054,.142,.079],[.573,.356,.148],[.061,.086,.221]]},
 1:{amount:.86,tints:[[.412,.542,.191],[.457,.085,.09],[.113,.141,.35],[.529,.233,.113]]},
 3:{amount:.89,tints:[[1.226,.083,.014],[.367,.505,.253],[1.719,.64,.052],[.17,.054,.202]]},
 2:{amount:.95,tints:[[0.318,0.327,0.382],[2.727,2.182,1.364],[1.545,0.409,0.455],[2.364,3.182,4.364]]},
 6:{amount:.95,tints:[[0.185,0.189,0.207],[0.087,0.120,0.239],[0.370,0.359,0.217],[0.435,0.250,0.130]]},
 7:{amount:.95,tints:[[0.375,0.500,1.083],[3.500,2.417,1.417],[1.417,1.417,1.500],[0.458,0.833,0.625]]},
 4:{amount:.96,tints:[[1.709,.681,.85],[.332,1.31,.985],[.696,1.021,2.655],[2.333,1.831,.818]]},
 5:{amount:.81,tints:[[.051,.079,.216],[.178,.079,.133],[.216,.392,.333],[.484,.19,.055]]}};
/** Rocketbox townspeople, fetched once the first eight are walking. Mean brightness of the upper garment (0: keep it as it is) and what it is dyed. */
const wool=[.022,.022,.026],navy=[.026,.033,.062],camel=[.36,.24,.13],oat=[.5,.45,.37],wine=[.16,.03,.04],ash=[.2,.205,.215],moss=[.085,.1,.055],sky=[.26,.36,.5];
const TOWN:Record<number,{upper:number;dyes:number[][];season:'all'|'warm'}>={
 8:{upper:0.4494,dyes:[camel,ash,oat,wool],season:'all'},9:{upper:0.016,dyes:[navy,wool,moss,wine],season:'all'},10:{upper:0.0863,dyes:[ash,wool,camel,navy],season:'all'},
 11:{upper:0.2047,dyes:[wine,navy,ash,moss],season:'all'},12:{upper:0.3175,dyes:[navy,ash,moss,wine],season:'all'},13:{upper:0,dyes:[],season:'all'},
 14:{upper:0.0384,dyes:[navy,camel,wool,moss],season:'all'},15:{upper:0.0531,dyes:[wool,navy,moss,ash],season:'all'},16:{upper:0,dyes:[],season:'warm'},17:{upper:0,dyes:[],season:'warm'},18:{upper:0.0392,dyes:[wool,ash,navy],season:'all'}};
/** Mean brightness of the trousers as scanned (from bake_citizens.mjs), and the colours they are swapped for: black, charcoal, dark and mid denim, beige, grey. */
const TROUSERS:Record<number,number>={0:.0068,1:.2179,2:.0075,4:.2454,6:.0376,7:.0044,8:0.089,9:0.085,10:0.0045,11:0.0136,12:0.0121,14:0.0341,15:0.0421,17:0.1408};
const LOWER=[[.012,.012,.014],[.045,.046,.05],[.022,.032,.062],[.075,.125,.215],[.33,.25,.16],[.16,.16,.165]];
/** Which bags fit which figure, as in the native wardrobe. */
const BAGS:Record<number,number[]>={0:[0,1,7],1:[2,3,8],2:[],3:[],6:[],7:[],4:[4,5],5:[6]};
export function readClip(bytes:ArrayBuffer){
 const size=new DataView(bytes).getUint32(0,true),head=JSON.parse(new TextDecoder().decode(new Uint8Array(bytes,4,size))) as Head;
 let at=4+size;const take=<A>(make:new(b:ArrayBuffer,o:number,n:number)=>A,n:number)=>{const v=new make(bytes,at,n);at+=Math.ceil(n*2/4)*4;return v;};
 const {verts,frames}=head,uv=take(Uint16Array,verts*2),near=take(Uint16Array,head.near),far=take(Uint16Array,head.far),delta=take(Int16Array,verts*frames*4);
 const data=new Int16Array(SHEET*Math.ceil(verts*frames/SHEET)*4);
 for(let k=0,o=0;k<4;k++)for(let f=0;f<frames;f++)for(let i=0;i<verts;i++,o++){const q=(f*verts+i)*4+k;data[q]=delta[o]+(f?data[q-verts*4]:i?data[q-4]:0);}
 return {head,uv,near,far,data};
}
async function loadClip(name:string):Promise<Clip>{
 const response=await fetch(`./models/people/${name}.bin`);if(!response.ok||!response.body)throw Error('Missing figure '+name);
 const c=readClip(await new Response(response.body.pipeThrough(new DecompressionStream('gzip'))).arrayBuffer()),{verts}=c.head;
 const frames=new T.DataTexture(c.data,SHEET,c.data.length/4/SHEET,T.RGBAIntegerFormat,T.ShortType);frames.internalFormat='RGBA16I';frames.needsUpdate=true;
 const standing=new Float32Array(verts*3);for(let i=0;i<verts;i++)for(let k=0;k<3;k++)standing[i*3+k]=c.data[(16*verts+i)*4+k]/12000;
 const position=new T.BufferAttribute(standing,3),normal=new T.BufferAttribute(new Float32Array(verts*3),3),uv=new T.BufferAttribute(c.uv,2,true);
 const shape=(index:Uint16Array)=>new T.BufferGeometry().setAttribute('position',position).setAttribute('normal',normal).setAttribute('uv',uv).setIndex(new T.BufferAttribute(index,1));
 return {head:c.head,near:shape(c.near),far:shape(c.far),frames};
}
const HEAD=`#include <common>
 uniform highp isampler2D walkFrames;uniform int walkVerts;attribute vec4 gait;uniform float walkTall;
 /** Swings the right arm forward from the shoulder, as when tapping a card. */
 void walkReach(inout vec3 p,inout vec3 n){float h=p.y/walkTall,a=gait.w*smoothstep(.15,.208,p.x)*(1.-smoothstep(1.28,1.46,h))*smoothstep(.55,.77,h),c=cos(a),s=sin(a);
  float f=-p.z+.027,u=p.y-1.32*walkTall;p.z=.027-(f*c-u*s);p.y=1.32*walkTall+f*s+u*c;float nf=-n.z;n.z=-(nf*c-n.y*s);n.y=nf*s+n.y*c;}
 ivec4 walkTexel(int f){int i=(int(gait.z)*17+f)*walkVerts+gl_VertexID;return texelFetch(walkFrames,ivec2(i&${SHEET-1},i>>11),0);}
 vec3 walkNormal(int w){int n=w+32768;vec2 e=vec2(float(n>>8),float(n&255))/127.5-1.;vec3 v=vec3(e,1.-abs(e.x)-abs(e.y));if(v.z<0.)v.xy=(1.-abs(v.yx))*vec2(v.x<0.?-1.:1.,v.y<0.?-1.:1.);return normalize(v);}`;
/** Features that differ between people who share a model. lower.w carries a personal number (0: leave as scanned); positions are those of the standing figure. */
const FEATURES=`
 varying vec4 vHair,vSkin;
 float ownPart(float who,float k){return fract(sin(who*12.9898+k*78.233)*43758.5453);}
 void ownFeatures(inout vec3 p,vec3 rest,float who){
  float h=rest.y/(walkTall*1.66),head=smoothstep(.865,.9,h);vHair=vec4(0.);vSkin=vec4(1.,1.,1.,smoothstep(.36,.4,h));if(who<.5)return;
  // Width of the skull, breadth of the jaw, length of the face and how far the nose stands out.
  float wide=(ownPart(who,1.)-.5)*.13,jaw=(ownPart(who,2.)-.5)*.22*(1.-smoothstep(.9,.935,h)),tall=(ownPart(who,3.)-.5)*.09,nose=(ownPart(who,4.)-.5)*.008;
  p.x+=rest.x*(wide+jaw)*head;p.y+=(rest.y-.9*walkTall*1.66)*tall*head;
  p.z-=nose*head*(1.-smoothstep(.006,.022,abs(rest.x)))*(1.-smoothstep(.0,.02,abs(h-.922)));
  float c=ownPart(who,5.),deep=ownPart(who,6.);
  // Black for about half, then dark, warm and ash brown; a few are greying.
  vec3 dye=c<.5?vec3(.016,.014,.014):c<.7?vec3(.045,.026,.017):c<.84?vec3(.085,.045,.025):c<.94?vec3(.075,.058,.045):vec3(.17,.168,.165);
  vHair=vec4(dye,head*(c<.5?.35:.85));vSkin.rgb=mix(vec3(1.07,1.06,1.06),vec3(.83,.755,.69),deep*deep);
 }`;
const POSE=`float walkAt=fract(gait.x)*16.;int walkA=int(walkAt)&15;
 ivec4 walk0=walkTexel(walkA),walk1=walkTexel((walkA+1)&15),walkRest=walkTexel(16);`;
function animate(material:T.Material,clip:Clip,depth:boolean,cloth?:T.Texture,trousers=1){
 material.onBeforeCompile=s=>{s.uniforms.walkFrames={value:clip.frames};s.uniforms.walkVerts={value:clip.head.verts};s.uniforms.walkTall={value:clip.head.stature/1.66};
  s.vertexShader=s.vertexShader.replace('#include <common>',HEAD+(cloth?'\nattribute vec4 outfit,lower;varying vec4 vOutfit,vLower;'+FEATURES:''));
  if(!depth)s.vertexShader=s.vertexShader.replace('#include <beginnormal_vertex>',`${POSE}
   vec3 objectNormal=mix(walkNormal(walkRest.w),mix(walkNormal(walk0.w),walkNormal(walk1.w),fract(walkAt)),gait.y);
   if(gait.w>.001){vec3 rp=mix(vec3(walkRest.xyz),mix(vec3(walk0.xyz),vec3(walk1.xyz),fract(walkAt)),gait.y)/12000.;walkReach(rp,objectNormal);}`);
  s.vertexShader=s.vertexShader.replace('#include <begin_vertex>',`${depth?POSE:''}
   vec3 transformed=mix(vec3(walkRest.xyz),mix(vec3(walk0.xyz),vec3(walk1.xyz),fract(walkAt)),gait.y)/12000.;if(gait.w>.001){vec3 rn=vec3(0.,1.,0.);walkReach(transformed,rn);}${cloth?'vOutfit=outfit;vLower=vec4(lower.rgb,mod(lower.w,2.));ownFeatures(transformed,vec3(walkRest.xyz)/12000.,floor(lower.w*.5));':''}`);
  if(cloth){s.uniforms.clothMap={value:cloth};s.uniforms.trouserMean={value:trousers};s.fragmentShader=s.fragmentShader.replace('#include <common>','#include <common>\nuniform sampler2D clothMap;uniform float trouserMean;varying vec4 vOutfit,vLower,vHair,vSkin;')
   .replace('#include <map_fragment>',`#include <map_fragment>
    vec2 clothAt=texture2D(clothMap,vMapUv).rb;float clothLight=dot(diffuseColor.rgb,vec3(.3,.59,.11));
    diffuseColor.rgb=mix(diffuseColor.rgb,clothLight*vOutfit.rgb,clothAt.x*vOutfit.a);
    // Keep the folds of the scanned trousers, softened because black cloth exaggerates them.
    diffuseColor.rgb=mix(diffuseColor.rgb,vLower.rgb*clamp(sqrt(clothLight/trouserMean),.55,1.5),smoothstep(.3,.7,clothAt.y)*vLower.a);
    {vec3 own=sampledDiffuseColor.rgb;float bare=(1.-clothAt.x)*(1.-smoothstep(.2,.6,clothAt.y)),warm=own.r/max(own.b,.002);
     float skinny=smoothstep(.1,.2,own.r)*smoothstep(1.25,1.6,warm)*(1.-smoothstep(5.,8.,warm))*step(own.g,own.r)*bare*vSkin.w;diffuseColor.rgb*=mix(vec3(1.),vSkin.rgb,skinny);
     float dark=(1.-smoothstep(.05,.11,clothLight))*bare*vHair.a;diffuseColor.rgb=mix(diffuseColor.rgb,vHair.rgb*clamp(.45+clothLight/.03,.45,2.),dark);}`);}
 };
 material.customProgramCacheKey=()=>`citizen-${depth}-${!!cloth}`;return material;
}
class Figure{
 private meshes:T.InstancedMesh[];private gaits:T.InterleavedBufferAttribute[]=[];private outfits:T.InterleavedBufferAttribute[]=[];private lowers:T.InterleavedBufferAttribute[]=[];private people:T.InstancedInterleavedBuffer[]=[];
 constructor(group:T.Group,readonly clip:Clip,material:T.Material,capacity:number,name:string){
  const shadow=animate(new T.MeshDepthMaterial({depthPacking:T.RGBADepthPacking}),clip,true);
  this.meshes=[clip.near,clip.far].map((g,i)=>{
   // One buffer per model holds everything about a person except where they stand.
   const people=new T.InstancedInterleavedBuffer(new Float32Array(capacity*12),12);people.setUsage(T.DynamicDrawUsage);this.people.push(people);const gait=new T.InterleavedBufferAttribute(people,4,0),outfit=new T.InterleavedBufferAttribute(people,4,4);
   const lower=new T.InterleavedBufferAttribute(people,4,8);g.setAttribute('lower',lower);this.lowers.push(lower);g.setAttribute('gait',gait);g.setAttribute('outfit',outfit);this.gaits.push(gait);this.outfits.push(outfit);
   const m=new T.InstancedMesh(g,material,capacity);m.name=name+(i?' distant':'');m.count=0;m.frustumCulled=false;m.castShadow=m.receiveShadow=true;m.customDepthMaterial=shadow;group.add(m);return m;});
 }
 begin(){for(const m of this.meshes)m.count=0;}
 add(matrix:T.Matrix4,far:boolean,phase:number,blend:number,set:number,tint?:number[],amount=0,reach=0,lower?:number[],own=0){
  const k=far?1:0,m=this.meshes[k],i=m.count;if(i>=m.instanceMatrix.count)return;m.count++;
  m.setMatrixAt(i,matrix);this.gaits[k].setXYZW(i,phase,blend,set,reach);this.outfits[k].setXYZW(i,tint?.[0]??1,tint?.[1]??1,tint?.[2]??1,tint?amount:0);this.lowers[k].setXYZW(i,lower?.[0]??0,lower?.[1]??0,lower?.[2]??0,(lower?1:0)+2*own);
 }
 finish(){this.meshes.forEach((m,k)=>{m.visible=m.count>0;if(m.visible){m.instanceMatrix.needsUpdate=true;const p=this.people[k];p.clearUpdateRanges();p.addUpdateRange(0,m.count*12);p.needsUpdate=true;}});}
}
const up=new T.Vector3(0,1,0);
export class Citizens{
 ready=false;readonly supported=typeof window!=='undefined'&&typeof DecompressionStream!=='undefined';private figures=new Map<number,Figure>();private bags:Figure[]=[];private cast:number[]=[];
 private matrix=new T.Matrix4();private point=new T.Vector3();private turn=new T.Quaternion();private scale=new T.Vector3();private hand=new T.Vector3();
 /** Whether the detailed people could be shown. */
 readonly loaded:Promise<boolean>;
 constructor(private group:T.Group,private capacity:number){this.loaded=this.supported?skyArrived.then(()=>this.load()).then(()=>true,e=>{console.warn('Detailed people unavailable; keeping the simple figures.',e);return false;}):Promise.resolve(false);}
 private async load(){
  const loader=new T.TextureLoader(),texture=async(name:string,colour=false)=>{const t=await loader.loadAsync(`./models/people/${name}.webp`);t.flipY=false;t.anisotropy=4;if(colour)t.colorSpace=T.SRGBColorSpace;return t;};
  const people=Object.keys(OUTFITS).map(Number);
  const [bodies,bagMap,bags]=await Promise.all([
   Promise.all(people.map(i=>Promise.all([loadClip('person'+i),texture('person'+i,true),texture(`person${i}-normal`),texture(`person${i}-cloth`)]))),
   texture('bags',true),
   Promise.all(people.flatMap(i=>BAGS[i].map(async b=>({b,clip:await loadClip(`bag${b}-${i}`)}))))]);
  bodies.forEach(([clip,map,normalMap,cloth],k)=>this.figures.set(people[k],new Figure(this.group,clip,animate(new T.MeshStandardMaterial({map,normalMap,roughnessMap:cloth,roughness:1}),clip,false,cloth,TROUSERS[people[k]]),this.capacity,'Citizens '+people[k])));
  for(const {b,clip} of bags)this.bags[b]=new Figure(this.group,clip,animate(new T.MeshStandardMaterial({map:bagMap,roughness:.8}),clip,false),this.capacity,'Citizen bags '+b);
  // The summer visitor stays home from November to March, when winter coats are most common.
  const month=Number(new URLSearchParams(location.search).get('month'))||seoulMonth(new Date());this.cast=month>=11||month<=3?[5,0,6,1,7,4,2,5,6,0,7,1]:month>=5&&month<=9?[3,0,1,4,2,3,0,1]:[0,6,1,4,2,7,0,1,3,6,5];
  await prepareLate(this.group,[...bodies.flatMap(([clip,...maps])=>[clip.frames,...maps]),bagMap,...bags.map(b=>b.clip.frames)]);
  this.ready=true;
  void this.loadTown(texture,month).catch(e=>console.warn('Extra townspeople unavailable.',e));
 }
 /** One person at a time, so neither the network nor the graphics card is flooded while driving. */
 private async loadTown(texture:(name:string,colour?:boolean)=>Promise<T.Texture>,month:number){
  const joined:number[]=[];
  for(const [key,{season}] of Object.entries(TOWN)){const i=Number(key);if(season==='warm'&&(month<5||month>9))continue;
   const [clip,map,normalMap,cloth]=await Promise.all([loadClip('person'+i),texture('person'+i,true),texture(`person${i}-normal`),texture(`person${i}-cloth`)]);
   // Hair ends in cut-out strands, seen from both sides.
   const material=new T.MeshStandardMaterial({map,normalMap,roughnessMap:cloth,roughness:1,alphaTest:.45,side:T.DoubleSide});
   const figure=new Figure(this.group,clip,animate(material,clip,false,cloth,TROUSERS[i]??1),this.capacity,'Citizens '+i);
   await prepareLate(this.group,[clip.frames,map,normalMap,cloth]);this.figures.set(i,figure);joined.push(i);}
  this.cast=[...this.cast,...joined,...joined];
 }
 /** Who a passer-by is. The choice is kept while they are near, so nobody changes as the wider cast arrives. */
 private chosen=new Map<number,number>();
 private who(seed:number,mix:number,distance2:number){let model=this.chosen.get(seed);if(model===undefined||distance2>45**2){model=this.cast[mix%this.cast.length];if(this.chosen.size>4000)this.chosen.clear();this.chosen.set(seed,model);}return model;}
 begin(){this.figures.forEach(f=>f.begin());for(const b of this.bags)b?.begin();}
 /** distance walked in metres at standing height 1; returns the raised hand when this person carries an umbrella. */
 add(x:number,y:number,z:number,yaw:number,size:number,seed:number,walked:number,blend:number,umbrella:boolean,distance2:number,player=false,reach?:number){
  if(!this.ready)return;const mix=Math.imul(seed^(seed>>>13),0x45d9f3b)>>>0;
  const model=player?0:umbrella||reach!==undefined?[0,1,5][mix%3]:this.who(seed,mix,distance2),figure=this.figures.get(model)!,{head}=figure.clip,wet=umbrella&&!!head.hand;
  const phase=(walked/head.stride+(seed%64)/64)%1,look=player?4:(mix>>>8)%5,town=TOWN[model],{amount,tints}=OUTFITS[model]??{amount:town.upper?.95:0,tints:town.dyes.map(d=>d.map(v=>v/town.upper))},far=distance2>NEAR,build=player?1:.96+((mix>>>16)&15)/150;
  // About a third keep the trousers they were scanned in.
  const pick=(mix>>>20)%9,lower=!player&&TROUSERS[model]&&pick<6?LOWER[pick]:undefined;
  this.matrix.compose(this.point.set(x,y,z),this.turn.setFromAxisAngle(up,yaw),this.scale.set(size*build,size,size*build));
  figure.add(this.matrix,far,phase,blend,wet?1:0,look&&tints.length?tints[look-1]:undefined,amount,reach??0,lower,player?0:1+(Math.imul(mix,0x9e3779b1)>>>22));
  const bags=BAGS[model]??[],choice=(mix>>>12)%(bags.length*2||1);if(player||choice<bags.length)this.bags[bags[player?0:choice]]?.add(this.matrix,far,phase,blend,0);
  if(!wet)return;
  const f=phase*16,a=Math.floor(f)&15,b=(a+1)&15,t=f-Math.floor(f),h=head.hand!,v=(k:number)=>h[16][k]+((h[a][k]+(h[b][k]-h[a][k])*t)-h[16][k])*blend;
  return this.hand.set(v(0),v(1),v(2)).applyMatrix4(this.matrix);
 }
 finish(){this.figures.forEach(f=>f.finish());for(const b of this.bags)b?.finish();}
}
