import * as T from 'three';
import {worldStyle} from './world-style';
import {lampGlow} from './street-light';
import type {Road} from './city';
import type {Point,Vehicle} from './simulation';
const MAX=640;
/** Mostly white and warm sign faces, with the odd red, yellow or blue one. */
const SHOP_TONES=[[.62,.60,.55],[.62,.52,.38],[.55,.58,.62],[.60,.40,.34],[.62,.55,.38],[.62,.58,.50]].map(c=>new T.Color(...c as [number,number,number]));
/** Tokyo-inspired shared light map: instanced light footprints, no per-lamp point lights. */
export class NightLighting {
 private scene=new T.Scene();private camera=new T.OrthographicCamera(-256,256,256,-256,.1,100);private target=new T.WebGLRenderTarget(768,768,{depthBuffer:false});private mesh:T.InstancedMesh;
 /** The same lamps with a wide falloff, summed, for walls, vehicles, trees and people. */
 private glowScene=new T.Scene();private glowTarget=new T.WebGLRenderTarget(256,256,{depthBuffer:false,type:T.HalfFloatType});private glow:T.InstancedMesh;
 /** Shopfronts whose signs and windows light the pavement. */
 shops:{x:number;z:number;yaw:number;w:number;tone:number}[]=[];
 private boulevard:Point[]=[];
 setBoulevard(lamps:Point[]){this.boulevard=lamps;this.revision=-1;}
 private lights:Point[]=[];private matrix=new T.Matrix4();private wide=new T.Vector3();private tint=new T.Color();private focus={x:Infinity,z:Infinity};private revision=-1;
 constructor(private renderer:T.WebGLRenderer){this.camera.position.set(0,0,10);this.camera.lookAt(0,0,0);const mat=new T.ShaderMaterial({transparent:true,depthTest:false,depthWrite:false,blending:T.CustomBlending,blendEquation:T.MaxEquation,blendSrc:T.OneFactor,blendDst:T.OneFactor,vertexShader:`varying vec2 vUv;varying vec3 vColor;void main(){vUv=uv;vColor=instanceColor;gl_Position=projectionMatrix*modelViewMatrix*instanceMatrix*vec4(position,1.0);}`,fragmentShader:`varying vec2 vUv;varying vec3 vColor;void main(){vec2 p=(vUv-.5)*2.0;float fall=pow(max(0.0,1.0-dot(p,p)),2.0);gl_FragColor=vec4(vColor*fall,1.0);}`});this.mesh=new T.InstancedMesh(new T.PlaneGeometry(1,1),mat,MAX);this.mesh.frustumCulled=false;for(let i=0;i<MAX;i++)this.mesh.setColorAt(i,new T.Color(1,.72,.42));this.scene.add(this.mesh);worldStyle.lamp.value=this.target.texture;
  const wide=mat.clone();wide.blendEquation=T.AddEquation;wide.fragmentShader='varying vec2 vUv;varying vec3 vColor;void main(){vec2 p=(vUv-.5)*2.0;float d=dot(p,p),edge=max(0.,1.-d);gl_FragColor=vec4(vColor*edge*edge/(1.+14.*d),1.);}';
  this.glow=new T.InstancedMesh(this.mesh.geometry,wide,MAX);this.glow.frustumCulled=false;for(let i=0;i<MAX;i++)this.glow.setColorAt(i,new T.Color(1,1,1));this.glowScene.add(this.glow);lampGlow.map.value=this.glowTarget.texture;}
 update(p:Point,roads:Road[],vehicles:Vehicle[],revision:number,night:boolean,ground=0){worldStyle.night.value=lampGlow.rect.value.w=night?1:0;lampGlow.ground.value=ground;if(!night)return;
 if(revision!==this.revision||Math.hypot(p.x-this.focus.x,p.z-this.focus.z)>60){this.focus={...p};this.revision=revision;this.lights=this.boulevard.filter(l=>Math.hypot(l.x-p.x,l.z-p.z)<=340);const seen=new Set<string>();for(const r of roads){if((r as Road&{bridge?:boolean}).bridge||r.width<7||['motorway','motorway_link'].includes(r.kind))continue;let walked=0;for(let i=1;i<r.points.length;i++){const a=r.points[i-1],b=r.points[i],dx=b[0]-a[0],dz=b[1]-a[1],len=Math.hypot(dx,dz);if(len<.1)continue;for(let d=(45-walked%45)%45;d<len;d+=45){const x=a[0]+dx*d/len,z=a[1]+dz*d/len;if(Math.hypot(x-p.x,z-p.z)>340)continue;
 if(this.boulevard.length&&r.name==='세종대로'&&Math.abs(x)<60&&z>=-115&&z<=410)continue;for(const side of [-1,1]){const lx=x+dz/len*r.width*.38*side,lz=z-dx/len*r.width*.38*side,key=`${Math.round(lx/12)}_${Math.round(lz/12)}`;if(!seen.has(key)){seen.add(key);this.lights.push({x:lx,z:lz});}}}walked+=len;}}this.lights.sort((a,b)=>Math.hypot(a.x-p.x,a.z-p.z)-Math.hypot(b.x-p.x,b.z-p.z));this.lights=this.lights.slice(0,260);}
 const x=Math.round(p.x/2)*2,z=Math.round(p.z/2)*2;worldStyle.rect.value.set(x,z,512,512);lampGlow.rect.value.set(x,z,512,1);let n=0;const place=(px:number,pz:number,w:number,h:number,angle:number,color:T.Color)=>{this.matrix.compose(new T.Vector3(px-x,pz-z,0),new T.Quaternion().setFromAxisAngle(new T.Vector3(0,0,1),angle),new T.Vector3(w,h,1));this.mesh.setMatrixAt(n,this.matrix);this.mesh.setColorAt(n,color);const beam=w===11,shop=w===9;this.matrix.scale(this.wide.set(beam?1.5:shop?2.1:64/w,beam?1.3:shop?1.25:64/h,1));this.glow.setMatrixAt(n,this.matrix);this.glow.setColorAt(n++,this.tint.copy(color).multiplyScalar(beam?.45:shop?1.6:1.25));};
 for(const l of this.lights)place(l.x,l.z,22,28,0,new T.Color(.8,.55,.3));for(const s of this.shops)if(n<MAX-26&&Math.abs(s.x-x)<240&&Math.abs(s.z-z)<240)place(s.x,s.z,9,s.w+7,s.yaw,SHOP_TONES[s.tone]);for(const v of vehicles.slice(0,25))place(v.x+Math.sin(v.yaw)*11,v.z-Math.cos(v.yaw)*11,11,26,v.yaw,new T.Color(.975,1,.878));this.mesh.count=n;this.mesh.instanceMatrix.needsUpdate=true;this.mesh.instanceColor!.needsUpdate=true;this.glow.count=n;this.glow.instanceMatrix.needsUpdate=true;this.glow.instanceColor!.needsUpdate=true;
 const target=this.renderer.getRenderTarget(),color=this.renderer.getClearColor(new T.Color()),alpha=this.renderer.getClearAlpha(),auto=this.renderer.autoClear;this.renderer.setRenderTarget(this.target);this.renderer.setClearColor(0,0);this.renderer.autoClear=true;this.renderer.render(this.scene,this.camera);this.renderer.setRenderTarget(this.glowTarget);this.renderer.render(this.glowScene,this.camera);this.renderer.setRenderTarget(target);this.renderer.setClearColor(color,alpha);this.renderer.autoClear=auto;
 }
}
