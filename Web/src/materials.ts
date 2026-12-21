import * as T from 'three';
import {styleMaterial} from './world-style';
import {NATURAL_GROUND_HEAD,naturalGroundBody,addSeasonUniforms,finishNaturalGround} from './natural-ground';
const cache=new Map<string,T.Texture>();
export function texture(name:string,color=false){let t=cache.get(name);if(!t){t=new T.TextureLoader().load(`./materials/${name}.jpg`);t.wrapS=t.wrapT=T.RepeatWrapping;t.anisotropy=16;if(color)t.colorSpace=T.SRGBColorSpace;cache.set(name,t);}return t;}
/** Scanned surface detail in metres, shared by the court and palace forecourt. */
export function heritageGround(asset:'grass_ground'|'coast_sand_05',color:T.ColorRepresentation,lampGain=1){
 const map=texture(asset+'_detail');
 const m=styleMaterial(new T.MeshStandardMaterial({map,color,roughness:.97}),{surface:true,snowy:true,lampGain});
 const original=m.onBeforeCompile;
 m.onBeforeCompile=(shader,renderer)=>{
  original.call(m,shader,renderer);
  shader.fragmentShader=shader.fragmentShader.replace('#include <map_fragment>',`
   vec2 groundUv=vSeoulWorld.xz*.47;
   float detail=texture2D(map,groundUv).r;
   float broadTone=texture2D(map,mat2(.86,-.51,.51,.86)*groundUv*.19).r;
   diffuseColor.rgb*=clamp(.2+.84*(detail-.3)+.54*broadTone,.35,1.18);`);
 };
 m.customProgramCacheKey=()=> 'heritage-ground-v2-'+lampGain;
 return m;
}
/** World-space mapping keeps stone and brick at human scale on differently sized instanced panels. */
export function masonry(asset:string,color:string,scale=3){
 const m=new T.MeshStandardMaterial({map:texture(asset+'_diff',true),color,roughness:.9});
 m.onBeforeCompile=s=>{s.uniforms.stoneNormal={value:texture(asset+'_normal')};s.vertexShader='varying vec3 masonryPosition;\nvarying vec3 masonryNormal;\n'+s.vertexShader;s.vertexShader=s.vertexShader.replace('#include <defaultnormal_vertex>','#include <defaultnormal_vertex>\nmasonryNormal = inverseTransformDirection(transformedNormal, viewMatrix);');s.vertexShader=s.vertexShader.replace('#include <project_vertex>',`#include <project_vertex>
 vec4 mp=vec4(transformed,1.0);
 #ifdef USE_INSTANCING
 mp=instanceMatrix*mp;
 #endif
 masonryPosition=(modelMatrix*mp).xyz;`);
 s.fragmentShader='uniform sampler2D stoneNormal;\nvarying vec3 masonryPosition;\nvarying vec3 masonryNormal;\n'+s.fragmentShader;s.fragmentShader=s.fragmentShader.replace('#include <map_fragment>',`vec3 w=pow(abs(normalize(masonryNormal)),vec3(8.));w/=max(w.x+w.y+w.z,.001);vec3 p=masonryPosition/${scale.toFixed(2)};vec4 stone=texture2D(map,p.zy)*w.x+texture2D(map,p.xz)*w.y+texture2D(map,p.xy)*w.z;${asset==='concrete_wall_006'?'float stoneLuma=dot(stone.rgb,vec3(.2126,.7152,.0722));stone.rgb=vec3(.38+stoneLuma*.85);':''}diffuseColor*=stone;`);s.fragmentShader=s.fragmentShader.replace('#include <normal_fragment_maps>',`#include <normal_fragment_maps>
 vec3 snx=texture2D(stoneNormal,p.zy).xyz*2.-1.,sny=texture2D(stoneNormal,p.xz).xyz*2.-1.,snz=texture2D(stoneNormal,p.xy).xyz*2.-1.;
 vec3 delta=vec3(0.,snx.y,snx.x)*w.x+vec3(sny.x,0.,sny.y)*w.y+vec3(snz.x,snz.y,0.)*w.z;
 normal=normalize(mat3(viewMatrix)*normalize(masonryNormal+delta*.35));`);};m.customProgramCacheKey=()=>`masonry-${asset}-${scale}`;return m;
}
export function pavementMaterial(){return new T.MeshStandardMaterial({map:texture('pavement_03_diff',true),normalMap:texture('pavement_03_normal'),normalScale:new T.Vector2(.45,.45),roughnessMap:texture('pavement_03_rough'),color:'#c6c8c7',roughness:1});}

/** Add metre-scale paving to neutral urban ground while retaining mapped water, parks and roads. */
export function urbanGround(map:T.Texture){
 const m=new T.MeshStandardMaterial({map,roughness:1});
 m.onBeforeCompile=s=>{s.uniforms.pavingDetail={value:texture('concrete_pavement_diff',true)};s.vertexShader='varying vec3 urbanWorld;\n'+s.vertexShader;s.vertexShader=s.vertexShader.replace('#include <project_vertex>','#include <project_vertex>\n urbanWorld=(modelMatrix*vec4(transformed,1.)).xyz;');s.fragmentShader='uniform sampler2D pavingDetail;\nvarying vec3 urbanWorld;\n'+s.fragmentShader;s.fragmentShader=s.fragmentShader.replace('#include <map_fragment>',T.ShaderChunk.map_fragment+`\nfloat neutral=smoothstep(.38,.55,dot(sampledDiffuseColor.rgb,vec3(.333)))*(1.-smoothstep(.14,.22,sampledDiffuseColor.g-sampledDiffuseColor.b));vec3 detail=texture2D(pavingDetail,urbanWorld.xz/3.).rgb;diffuseColor.rgb=mix(diffuseColor.rgb,diffuseColor.rgb*(.45+detail*.85),neutral);
// Aerial photos bake in the shadows of towers (dark blue-grey pools across complexes and streets); the engine casts its own,
// so lift baked shadow to the surrounding ground level and pull out their blue cast.
// Painted river (teal, same test as the natural-ground water mask) is left alone so the water shader still recognises it.
float ugWater=smoothstep(.12,.2,diffuseColor.b-diffuseColor.r)*step(diffuseColor.g,diffuseColor.b*1.15);
float ugGreen=smoothstep(1.12,1.3,diffuseColor.g/max(max(diffuseColor.r,diffuseColor.b),.001));
float gl=dot(diffuseColor.rgb,vec3(.299,.587,.114)),baked=(1.-smoothstep(.1,.28,gl))*(1.-ugWater)*(1.-ugGreen);
diffuseColor.rgb=mix(diffuseColor.rgb,mix(diffuseColor.rgb/max(gl,.04)*.3,vec3(.3),.45),baked*.75);
gl=dot(diffuseColor.rgb,vec3(.299,.587,.114));float blueCast=smoothstep(.0,.07,diffuseColor.b-diffuseColor.r)*(1.-smoothstep(.32,.48,gl))*(1.-ugWater);
diffuseColor.rgb=mix(diffuseColor.rgb,vec3(gl)*vec3(1.03,1.0,.93),blueCast*.85);
// Dark green-teal pools in the photo are shrub beds and lawn under the trees of apartment complexes (clipped boxwood and azalea,
// 회양목·철쭉): shade them as dense low evergreen planting with leafy breakup instead of a blurred stain.
float bedL=dot(diffuseColor.rgb,vec3(.333)),bed=(1.-ugWater)*smoothstep(-.005,.025,diffuseColor.g-diffuseColor.r)*(1.-smoothstep(.17,.27,bedL))*smoothstep(.015,.04,bedL);
float leafN=fract(sin(dot(floor(urbanWorld.xz*7.),vec2(12.9898,78.233)))*43758.5453),leafM=fract(sin(dot(floor(urbanWorld.xz*1.3),vec2(39.3,11.7)))*9631.17);
diffuseColor.rgb=mix(diffuseColor.rgb,mix(vec3(.05,.075,.04),vec3(.11,.14,.07),leafN*.6+leafM*.4),bed*.85);
// Seoul's sidewalks, complex walkways and plazas are laid in concrete blocks (보도블럭): a 30 cm grid of joints with slightly
// different block tones breaks up the soft 0.5 m/px photo near the camera and fades out before it can shimmer.
float pv=(1.-ugWater)*(1.-ugGreen)*(1.-smoothstep(.06,.14,diffuseColor.g-max(diffuseColor.r,diffuseColor.b)))*smoothstep(.16,.3,dot(diffuseColor.rgb,vec3(.333)));
vec2 bq=urbanWorld.xz/.3+vec2(step(1.,mod(floor(urbanWorld.z/.3),2.))*.5,0.),bf=fract(bq),bw=fwidth(bq);
float joint=1.-min(smoothstep(0.,bw.x*1.5+.05,min(bf.x,1.-bf.x)),smoothstep(0.,bw.y*1.5+.05,min(bf.y,1.-bf.y))),blk=fract(sin(dot(floor(bq),vec2(12.9898,78.233)))*43758.5453);
diffuseColor.rgb=mix(diffuseColor.rgb,diffuseColor.rgb*(.92+.16*blk)*(1.-.3*joint),pv*(1.-smoothstep(.2,.55,max(bw.x,bw.y))));`);addSeasonUniforms(s);s.fragmentShader=NATURAL_GROUND_HEAD+'\n'+s.fragmentShader.replace('#include <normal_fragment_maps>','#include <normal_fragment_maps>\n'+naturalGroundBody('urbanWorld'));s.fragmentShader=finishNaturalGround(s.fragmentShader);};m.customProgramCacheKey=()=>'urban-ground-natural';return m;
}
