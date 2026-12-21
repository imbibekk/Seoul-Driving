import * as T from 'three';
import {Batch} from './city';
import type {kyoboEntrance} from './kyobo-entrance';
import {texture} from './materials';
import {worldStyle,styleMaterial} from './world-style';
import {foliageBare} from './vegetation';

type Entrance=NonNullable<ReturnType<typeof kyoboEntrance>>;

// A street-facing interpretation of the atrium in the building operator's gallery.
// Coordinates below run along the five bays and inward from the exterior glass.
export function buildKyoboLobby(batch:Batch,entry:Entrance){
 const {start,width,top,yaw,at}=entry,bay=width/5,depth=14.2,deck=7.1,glassLine=-entry.inset;
 const position=(u:number,d:number)=>at(start+u,glassLine-d);
 function box(u:number,y:number,d:number,w:number,h:number,thickness:number,m:T.Material){
  const p=position(u,d);batch.box(p.x,y,p.z,w,h,thickness,m,yaw);
 }
 function add(g:T.BufferGeometry,u:number,y:number,d:number,m:T.Material){
  const p=position(u,d);g.rotateY(yaw);g.translate(p.x,y,p.z);batch.add(g,m);
 }
 // Lights share their spacing with the visible ceiling fixtures. Evaluate the
 // nearest fixtures per row so this one interior costs no scene-wide lights.
 const front=position(0,0),axisPoint=position(1,0);
 const basis=new T.Vector2(axisPoint.x-front.x,axisPoint.z-front.z);
 function illuminate(m:T.MeshStandardMaterial,polished=false){
  m.onBeforeCompile=shader=>{
   shader.uniforms.lobbyOrigin={value:new T.Vector2(front.x,front.z)};shader.uniforms.lobbyAlong={value:basis};
   shader.vertexShader='varying vec3 vLobbyWorld;\n'+shader.vertexShader;
   shader.vertexShader=shader.vertexShader.replace('#include <project_vertex>','#include <project_vertex>\nvLobbyWorld=(modelMatrix*vec4(transformed,1.0)).xyz;');
   shader.fragmentShader=`varying vec3 vLobbyWorld;
    uniform vec2 lobbyOrigin,lobbyAlong;
    float lampRow(vec3 p,vec3 normal,float height,float depth){
     float pitch=${(bay*.50).toFixed(4)};
     float dx=(.5-fract(p.x/pitch))*pitch;
     vec3 delta=vec3(dx,height-p.y,depth-p.z);
     float sq=dot(delta,delta);
     return max(0.,dot(normal,delta))*inversesqrt(max(.01,sq))*15./(2.5+sq);
    }
    `+shader.fragmentShader;
   shader.fragmentShader=shader.fragmentShader.replace('#include <opaque_fragment>',`
    vec2 across=vec2(lobbyAlong.y,-lobbyAlong.x);
    vec2 offset=vLobbyWorld.xz-lobbyOrigin;
    vec3 lp=vec3(dot(offset,lobbyAlong),vLobbyWorld.y,dot(offset,across));
    vec3 wn=inverseTransformDirection(normal,viewMatrix);
    vec3 ln=vec3(dot(wn.xz,lobbyAlong),wn.y,dot(wn.xz,across));
    float upper=lampRow(lp,ln,${(top-.22).toFixed(3)},2.8)+lampRow(lp,ln,${(top-.22).toFixed(3)},7.7)+lampRow(lp,ln,${(top-.22).toFixed(3)},12.);
    float lower=lampRow(lp,ln,${(deck-.50).toFixed(3)},12.)*(1.-smoothstep(6.4,7.0,lp.y));
    float galleryCover=smoothstep(8.0,9.1,lp.z)*(1.-smoothstep(6.4,7.2,lp.y));
    float lighting=upper*(1.-galleryCover)+lower;
    // Warm grazing uplight on the stone panels, with breaks at column bays.
    float wallWash=smoothstep(12.0,14.15,lp.z)*exp(-.32*abs(lp.y-8.4))*(.35+.65*pow(abs(cos(lp.x*${(Math.PI/bay).toFixed(5)})),4.));
    outgoingLight+=diffuseColor.rgb*vec3(1.,.70,.42)*(lighting*2.3+wallWash);
    ${polished?`// The polished floor reflects the two rows of gallery downlights.
     vec3 fromEye=vLobbyWorld-cameraPosition;
     vec2 viewXZ=vec2(dot(fromEye.xz,lobbyAlong),dot(fromEye.xz,across));
     vec2 hit=lp.xz+viewXZ*((${(deck-.47).toFixed(3)}-lp.y)/max(.01,-fromEye.y));
     vec2 glint=vec2((fract(hit.x/${(bay*.50).toFixed(3)})-.5)*${(bay*.50).toFixed(3)},hit.y-12.);
     float strength=exp(-dot(glint,glint)*1.9)*step(0.,hit.x)*step(hit.x,${width.toFixed(3)})*step(lp.y,1.);
     outgoingLight+=vec3(.85,.57,.28)*strength;`:''}
    #include <opaque_fragment>`);
  };
  m.customProgramCacheKey=()=> 'kyobo-atrium-lights-'+polished;return m;
 }
 function finish(color:string,roughness:number,bounce:number,asset?:string){
  const map=asset&&typeof document!=='undefined'?texture(asset+'_diffuse',true):null;
  const m=new T.MeshStandardMaterial({color,map,roughness,emissive:new T.Color(color).multiply(new T.Color('#ffdeb1')),emissiveIntensity:bounce*.52,emissiveMap:map});
  m.userData.keepUv=!!map;return illuminate(m,asset==='marble_tiles');
 }
 const wall=finish('#a89983',.74,.34),stone=finish('#817569',.37,.23),bronze=finish('#68514b',.30,.20);
 const timber=finish('#c2a181',.49,.68,'oak_veneer_05'),floor=finish('#bbad9b',.24,.36,'marble_tiles');
 const satin=finish('#9da5a2',.28,.29),reveal=finish('#3a342e',.72,.14),soil=finish('#443829',.98,.12);
 const lamp=new T.MeshBasicMaterial({color:new T.Color(3.0,2.27,1.49)});
 function slab(y:number,d:number,w:number,length:number,m:T.Material,faceDown=false){
  const g=new T.PlaneGeometry(w,length),uv=g.getAttribute('uv');
  for(let i=0;i<uv.count;i++)uv.setXY(i,uv.getX(i)*w/2.4,uv.getY(i)*length/2.4);
  g.rotateX(faceDown?Math.PI/2:-Math.PI/2);add(g,width/2,y,d,m);
 }
 slab(.291,depth/2,width,depth,floor);
 slab(top-.17,depth/2,width,depth,timber,true);
 box(width/2,top/2,depth+.12,width,top,.24,wall);
 for(const u of [0,width])box(u,top/2,depth/2,.20,top,depth,wall);
 // A deep gallery surrounds the garden, leaving the space at the glass double height.
 const galleryDepth=5.2,edge=depth-galleryDepth;
 slab(deck+.16,depth-galleryDepth/2,width,galleryDepth,floor);
 slab(deck-.45,depth-galleryDepth/2,width,galleryDepth,timber,true);
 box(width/2,deck-.14,edge,width,.62,.19,bronze);
 box(width/2,deck+1.16,edge,width,.06,.07,satin);
 box(width/2,deck+.50,edge,width,.035,.055,satin);
 for(let u=.45;u<width;u+=1.75)box(u,deck+.64,edge,.045,1.03,.05,satin);
 const circle=(u:number,y:number,d:number,r:number,h:number,m:T.Material)=>{
  add(new T.CylinderGeometry(r,r,h,24),u,y,d,m);
 };
 for(let i=0;i<5;i++){
  const u=(i+.5)*bay;
  circle(u,.30+top/2,6.65,.43,top-.62,bronze);
  for(const h of [3.8,7.2,10.6,14.0])circle(u,h,6.65,.44,.04,reveal);
  for(const offset of [-.25,.25]){
   for(const d of [2.8,7.7,12.0]){
    const x=u+offset*bay;circle(x,top-.19,d,.16,.035,lamp);
    if(d>edge)circle(x,deck-.47,d,.12,.03,lamp);
   }
  }
  box(u,deck+.29,edge+.1,bay-.11,.13,.19,stone);
  for(const y of [2.7,5.35,8.85,12.4,15.95])box(u,y,depth-.018,bay,.024,.025,stone);
  box(u,top/2,depth-.025,.045,top,.035,stone);
  box(u+bay*.18,deck+1.45,depth-.05,2.38,2.59,.10,reveal);
  box(u+bay*.18,deck+1.38,depth-.12,2.17,2.44,.07,bronze);
  box(u+bay*.18,deck+1.38,depth-.16,.035,2.44,.04,satin);
  box(u-bay*.18,deck+.32,depth-.30,2.2,.37,.55,stone);
  box(u+bay*.20,2,depth-.04,1.52,3.42,.10,reveal);
  box(u+bay*.20,1.90,depth-.11,1.32,3.20,.06,bronze);
 }
 // Slender shafts of rail and mullion read against the garden at a shallow angle.
 const glass=new T.MeshPhysicalMaterial({color:'#93abb0',roughness:.10,metalness:.15,clearcoat:1,envMapIntensity:1.1,transparent:true,opacity:.18,depthWrite:false});
 glass.name='Kyobo street glazing';
 if(typeof document!=='undefined'){
  const season=foliageBare()?'winter':'static';
  const day=texture('kyobo_reflection_'+season+'-day',true),night=texture('kyobo_reflection_'+season+'-night',true);
  day.wrapS=night.wrapS=T.RepeatWrapping;day.wrapT=night.wrapT=T.ClampToEdgeWrapping;
  glass.onBeforeCompile=shader=>{
   Object.assign(shader.uniforms,{kyoboDay:{value:day},kyoboNight:{value:night},kyoboDusk:worldStyle.night});
   shader.fragmentShader='uniform sampler2D kyoboDay,kyoboNight;uniform float kyoboDusk;\n'+shader.fragmentShader;
   shader.fragmentShader=shader.fragmentShader.replace('#include <opaque_fragment>',`
    vec3 incident=-normalize(vViewPosition);
    vec3 reflected=inverseTransformDirection(reflect(incident,normal),viewMatrix);
    vec2 uv=vec2(atan(reflected.z,reflected.x)*0.15915494+.5,asin(clamp(reflected.y,-1.,1.))*0.31830989+.5);
    vec2 dx=dFdx(uv),dy=dFdy(uv);
    dx.x-=floor(dx.x+.5);dy.x-=floor(dy.x+.5);
    vec3 street=mix(textureGrad(kyoboDay,uv,dx,dy).rgb,textureGrad(kyoboNight,uv,dx,dy).rgb,kyoboDusk);
    float fresnel=pow(1.0-abs(dot(-incident,normal)),3.);
    diffuseColor.a=mix(.26,.14,kyoboDusk)+.54*fresnel;
    outgoingLight=street*vec3(.89,1.,.97)+.075*outgoingLight;
    #include <opaque_fragment>`);
  };
 }
 const skin=new Batch(),outside=at(0,1),origin=at(0,0),face=Math.atan2(outside.x-origin.x,outside.z-origin.z);
 function window(u:number,y:number,d:number,w:number,h:number){
  const p=position(u,d),g=new T.PlaneGeometry(w,h);g.rotateY(face);g.translate(p.x,y,p.z);skin.add(g,glass);
 }
 const vestibule=new Batch();
 const doorPane=new T.MeshPhysicalMaterial({color:'#9baead',roughness:.12,metalness:.18,transparent:true,opacity:.22,depthWrite:false,side:T.DoubleSide});
 const doorR=1.35,doorH=2.94;
 for(let i=0;i<5;i++){
  const u=bay*(i+.5),door=i===1||i===3;
  if(door){
   const wing=(bay-doorR*2)/2;
   for(const sign of [-1,1])window(u+sign*(bay/2-wing/2),doorH/2+.30,0,wing,doorH);
   window(u,(top+doorH+.30)/2,0,bay,top-doorH-.30);
   const centre=position(u,doorR+.12);
   for(const angle of [.32,Math.PI+.32]){
    const curved=new T.CylinderGeometry(doorR,doorR,doorH,18,1,true,angle,Math.PI*.62);
    curved.rotateY(yaw);curved.translate(centre.x,doorH/2+.30,centre.z);vestibule.add(curved,doorPane);
   }
   for(const angle of [0,Math.PI/2]){
    const wingPane=new T.PlaneGeometry(2*doorR-.12,doorH-.12);
    wingPane.rotateY(yaw+angle);wingPane.translate(centre.x,doorH/2+.30,centre.z);vestibule.add(wingPane,doorPane);
   }
   box(u,doorH+.48,.56,doorR*2+.4,.09,1.1,satin);
   circle(u,doorH+.30,doorR+.12,doorR+.10,.18,satin);
   circle(u,.34,doorR+.12,doorR,.08,bronze);
   circle(u,doorH/2+.30,doorR+.12,.065,doorH,satin);
   for(const side of [-1,1]){
    box(u+side*doorR,doorH/2+.30,0,.09,doorH,.12,satin);
    box(u+side*.68,1.34,doorR+.12,doorR,.055,.065,satin);
    box(u+side*1.30,doorH/2+.30,doorR+.12,.055,doorH,.055,satin);
    box(u,1.34,doorR+.12+side*.68,.065,.055,doorR,satin);
   }
  }else window(u,top/2+.13,0,bay,top-.26);
  for(let j=0;j<4;j++){
   const offset=-bay/2+j*bay/4,low=door&&Math.abs(offset)<doorR?doorH+.3:.30;
   box(u+offset,(top+low)/2,-.045,.07,top-low,.10,satin);
  }
 }
 for(const y of [doorH+.30,5.9,8.6,11.3,14,16.7])box(width/2,y,-.05,width,.07,.11,satin);
 // The low reception counter, planted islands and trees give three separate
 // depths behind the glass. The fittings and planters are approximate.
 box(width*.48,.94,11.4,6.6,1.28,1.2,bronze);
 box(width*.48,1.60,11.4,6.76,.09,1.32,stone);
 const leaves=new T.MeshStandardMaterial({vertexColors:true,side:T.DoubleSide,roughness:.91,emissive:'#3f4e23',emissiveIntensity:.18});
 illuminate(leaves);
 const coords:number[]=[],colors:number[]=[];
 let state=2749;const random=()=>((state=state*16807%2147483647)/2147483647);
 const greens=['#344523','#516735','#78914f','#627c40','#485c30'].map(c=>new T.Color(c));
 for(const [u,d,rx,rz] of [[bay*.48,4.2,3.1,1.6],[bay*2.50,4.5,3.4,1.72],[bay*4.48,4.15,3.2,1.60]]){
  for(const [y,h,scale,mat] of [[.51,.44,1,stone],[.74,.05,.95,soil]] as const){
   const bed=new T.CylinderGeometry(1,1,h,36);bed.scale(rx*scale,1,rz*scale);add(bed,u,y,d,mat);
  }
  for(let shrub=0;shrub<26;shrub++){
   const theta=random()*Math.PI*2,r=Math.sqrt(random())*.75;
   const x=u+rx*Math.cos(theta)*r,z=d+rz*Math.sin(theta)*r,h=shrub<12?.35+random()*.55:1.1+random()*1.67;
   if(shrub>=12)circle(x,.73+h/2,z,.03+h*.011,h,bronze);
   // Small pointed leaves sit in irregular masses on the upper part of each shrub.
   for(let j=0;j<125;j++){
    const az=random()*Math.PI*2,vertical=random()*2-1,rad=Math.sqrt(1-vertical*vertical)*(.72+.28*random());
    const p=position(x+Math.cos(az)*rad*h*.48,z+Math.sin(az)*rad*h*.43);
    const cy=.73+h+vertical*h*.35,a=random()*Math.PI*2,w=.075+.085*random(),l=w*1.9;
    const dx=Math.cos(a)*l,dz=Math.sin(a)*l,sx=-Math.sin(a)*w,sz=Math.cos(a)*w;
    const col=greens[Math.floor(random()*greens.length)];
    coords.push(p.x-dx,cy-.075,p.z-dz,p.x+sx,cy+.04,p.z+sz,p.x+dx,cy-.02,p.z+dz,
     p.x-dx,cy-.075,p.z-dz,p.x+dx,cy-.02,p.z+dz,p.x-sx,cy+.03,p.z-sz);
    for(let k=0;k<6;k++)colors.push(col.r,col.g,col.b);
   }
  }
 }
 // The tall bamboo at the ends of the glass wall rises above the garden.
 const stalk=finish('#718153',.62,.31);
 for(const [u,d] of [[1.75,3.65],[width-2.25,4.4]]){
  for(let cane=0;cane<21;cane++){
   const x=u+(random()-.5)*2.7,z=d+(random()-.5)*1.6,h=4.9+random()*6.2;
   const p=position(x,z),tip=position(x+(random()-.5)*1.0,z+(random()-.5)*.78);
   const base=new T.Vector3(p.x,.73,p.z),peak=new T.Vector3(tip.x,.73+h,tip.z);
   const axis=peak.clone().sub(base),g=new T.CylinderGeometry(.019,.037,axis.length(),6);
   g.applyQuaternion(new T.Quaternion().setFromUnitVectors(new T.Vector3(0,1,0),axis.normalize()));
   const mid=base.clone().lerp(peak,.5);g.translate(mid.x,mid.y,mid.z);batch.add(g,stalk);
   for(let spray=0;spray<19;spray++){
    const root=base.clone().lerp(peak,.36+.62*random()),a=random()*Math.PI*2;
    const reach=.24+.59*random(),dx=Math.cos(a),dz=Math.sin(a);
    for(let j=0;j<8;j++){
     const f=(j+1)/8,l=.14+.12*random(),sign=j%2?1:-1;
     const leafX=root.x+dx*reach*f,leafZ=root.z+dz*reach*f,leafY=root.y+.23*Math.sin(Math.PI*f);
     coords.push(leafX,leafY,leafZ,leafX+dx*.11-dz*.045*sign,leafY+.024,leafZ+dz*.11+dx*.045*sign,
      leafX+dx*l-dz*l*sign,leafY-.065,leafZ+dz*l+dx*l*sign);
     const c=greens[(cane+j)%greens.length];for(let k=0;k<3;k++)colors.push(c.r,c.g,c.b);
    }
   }
  }
 }
 const planting=new T.BufferGeometry();planting.setAttribute('position',new T.Float32BufferAttribute(coords,3));planting.setAttribute('color',new T.Float32BufferAttribute(colors,3));
 planting.computeVertexNormals();batch.add(planting,leaves);
 const windows=new T.Group();vestibule.flush(windows);skin.flush(windows);
 for(const child of windows.children){
  const mesh=child as T.Mesh;mesh.castShadow=false;mesh.renderOrder=mesh.material===glass?0:-1;
 }
 return windows;
}

/** Granite approach cut into the existing terrain-following walking mesh. */
export function kyoboForecourtMaterial(entry:Entrance){
 const m=styleMaterial(new T.MeshStandardMaterial({color:'#aaa69f',roughness:.80,map:texture('concrete_wall_006_diff',true),side:T.DoubleSide}),{surface:true,snowy:true});
 const original=m.onBeforeCompile,origin=entry.at(entry.start,-entry.inset),next=entry.at(entry.start+1,-entry.inset);
 m.onBeforeCompile=(shader,renderer)=>{
  original.call(m,shader,renderer);
  shader.uniforms.kOrigin={value:new T.Vector2(origin.x,origin.z)};
  shader.uniforms.kAlong={value:new T.Vector2(next.x-origin.x,next.z-origin.z)};
  shader.fragmentShader='uniform vec2 kOrigin,kAlong;\n'+shader.fragmentShader;
  shader.fragmentShader=shader.fragmentShader.replace('#include <map_fragment>',`
   vec2 delta=vSeoulWorld.xz-kOrigin;
   vec2 forecourt=vec2(dot(delta,kAlong),dot(delta,vec2(-kAlong.y,kAlong.x)));
   vec2 tile=forecourt/vec2(1.15,.72);tile.x+=mod(floor(tile.y),2.)*.5;
   vec2 edge=min(fract(tile),1.-fract(tile));vec2 footprint=max(fwidth(tile),vec2(.001));
   vec2 seam=1.-smoothstep(vec2(.002),vec2(.006)+footprint,edge);
   float joint=max(seam.x,seam.y),grain=dot(texture2D(map,forecourt*.91).rgb,vec3(.30,.55,.15));
   diffuseColor.rgb*=(.87+.28*grain+.08*seoulHash(floor(tile)))*(1.-.24*joint);`);
  shader.fragmentShader=shader.fragmentShader.replace('#include <opaque_fragment>',`
   float ends=smoothstep(-2.,2.,forecourt.x)*(1.-smoothstep(${(entry.width-2).toFixed(2)},${(entry.width+2).toFixed(2)},forecourt.x));
   float spill=ends*exp(-.24*max(0.,forecourt.y))*smoothstep(-.35,.20,forecourt.y);
   float mullion=1.-.46*exp(-8.*abs(sin(forecourt.x*${(Math.PI*5/entry.width).toFixed(4)})));
   outgoingLight+=diffuseColor.rgb*vec3(1.,.67,.37)*spill*mullion*uSeoulNight*1.4;
   #include <opaque_fragment>`);
 };
 m.customProgramCacheKey=()=> 'kyobo-granite-approach';
 return m;
}
