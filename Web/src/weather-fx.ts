import * as T from 'three';
import type {Precipitation} from './live-seoul';
const COUNT=7000,BOX=90,HEIGHT=45;
/** Camera-following rain streaks or snowflakes; a single draw call, wrapped inside a box around the viewer. */
export class WeatherFX{
 readonly object=new T.Group();
 private seeds=new Float32Array(COUNT*3);
 private rain:T.LineSegments;private snow:T.Points;
 private kind:Precipitation='none';private rate=0;private clock=0;
 constructor(){
  let s=9127;const rand=()=>{s=(s*16807)%2147483647;return s/2147483647;};
  for(let i=0;i<COUNT;i++){this.seeds[i*3]=rand()*BOX*2-BOX;this.seeds[i*3+1]=rand()*HEIGHT;this.seeds[i*3+2]=rand()*BOX*2-BOX;}
  const rg=new T.BufferGeometry();rg.setAttribute('position',new T.BufferAttribute(new Float32Array(COUNT*6),3));
  this.rain=new T.LineSegments(rg,new T.LineBasicMaterial({color:'#c6d2dd',transparent:true,opacity:.5,depthWrite:false,fog:true}));
  const sg=new T.BufferGeometry();sg.setAttribute('position',new T.BufferAttribute(new Float32Array(COUNT*3),3));
  const flake=new T.PointsMaterial({color:'#f6f8fb',size:.16,transparent:true,opacity:.95,depthWrite:false,sizeAttenuation:true});
  // Round, soft-edged clumps of many sizes. Flakes thinner than a pixel fade instead of flickering, and ones at the lens vanish.
  flake.onBeforeCompile=s=>{s.vertexShader='varying float vFlake;\n'+s.vertexShader.replace('#include <fog_vertex>',`#include <fog_vertex>
   gl_PointSize*=.45+1.1*fract(float(gl_VertexID)*.6180340);vFlake=min(1.,gl_PointSize/1.3)*(1.-smoothstep(7.,18.,gl_PointSize));gl_PointSize=clamp(gl_PointSize,2.4,18.);`);
   s.fragmentShader='varying float vFlake;\n'+s.fragmentShader.replace('#include <opaque_fragment>','diffuseColor.a*=vFlake*smoothstep(.5,.2,length(gl_PointCoord-.5));\n#include <opaque_fragment>');};
  this.snow=new T.Points(sg,flake);
  for(const o of [this.rain,this.snow]){o.frustumCulled=false;o.visible=false;o.renderOrder=5;this.object.add(o);}
 }
 set(kind:Precipitation,rate:number){this.kind=kind;this.rate=Math.max(0,Math.min(1,rate));this.rain.visible=kind==='rain';this.snow.visible=kind==='snow';}
 get active(){return this.kind!=='none';}
 update(dt:number,center:T.Vector3,wind=0){if(this.kind==='none')return;this.clock+=dt;
  const n=Math.floor(COUNT*(.25+.75*this.rate)),snow=this.kind==='snow',speed=snow?1.3:17,t=this.clock;
  const target=snow?this.snow:this.rain,pos=target.geometry.getAttribute('position') as T.BufferAttribute,a=pos.array as Float32Array;
  const wrap=(v:number,span:number)=>((v%span)+span)%span;
  for(let i=0;i<COUNT;i++){
   const sx=this.seeds[i*3],sy=this.seeds[i*3+1],sz=this.seeds[i*3+2];
   const y=wrap(sy-t*speed*(.8+.4*((i*.618)%1)),HEIGHT);
   const drift=snow?Math.sin(t*.7+i)*.9+wind*(HEIGHT-y)*.08:wind*(HEIGHT-y)*.02;
   const x=center.x+wrap(sx-center.x+drift+BOX,BOX*2)-BOX,z=center.z+wrap(sz-center.z+BOX,BOX*2)-BOX,yy=center.y-12+y;
   const hidden=i>=n||(!snow&&(x-center.x)**2+(z-center.z)**2<20)?-1e5:0;
   if(snow){a[i*3]=x;a[i*3+1]=yy+hidden;a[i*3+2]=z;}
   else{a[i*6]=x;a[i*6+1]=yy+hidden;a[i*6+2]=z;a[i*6+3]=x+wind*.02;a[i*6+4]=yy+1.15+hidden;a[i*6+5]=z;}
  }
  pos.needsUpdate=true;}
}
