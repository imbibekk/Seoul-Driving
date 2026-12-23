import type * as T from 'three';
import {lyingSnowGLSL} from './lying-snow';
/**
 * Surface for landmark models whose stone, brick and render arrive as plain colours: granite grain, sawn paving slabs with dirty joints,
 * worn and stained ground, and rain streaks on walls. Expects vSeoulWorld from styleMaterial.
 */
export function dressStone<M extends T.MeshStandardMaterial>(material:M):M{
 const before=material.onBeforeCompile.bind(material),key=material.customProgramCacheKey.bind(material);
 material.onBeforeCompile=(s,r)=>{before(s,r);
  s.fragmentShader=(s.fragmentShader.includes('float lsHash(')?'':lyingSnowGLSL)+s.fragmentShader.replace('#include <normal_fragment_maps>',`#include <normal_fragment_maps>
  {
   vec3 dw=vSeoulWorld;float dUp=abs(dot(normalize(normal),normalize((viewMatrix*vec4(0.,1.,0.,0.)).xyz)));
   vec3 dn=abs(vec3(dot(viewMatrix[0].xyz,normal),dot(viewMatrix[1].xyz,normal),dot(viewMatrix[2].xyz,normal)));
   vec2 dp=dUp>.8?dw.xz:vec2(dn.x>dn.z?dw.z:dw.x,dw.y);
   float px=max(length(dFdx(vViewPosition)),length(dFdy(vViewPosition))),fine=1.-smoothstep(.003,.014,px),mid=1.-smoothstep(.03,.16,px),floorish=smoothstep(.93,.98,dUp);
   // Mica and feldspar: light and dark specks a few millimetres across.
   float speck=lsNoise(dp*150.)*.5+lsNoise(dp*83.+9.)*.5,cloudy=lsNoise(dp*.55)*.5+lsNoise(dp*1.9+4.)*.3+lsNoise(dp*6.3)*.2;
   vec3 stone=diffuseColor.rgb*mix(1.,.78+.44*speck,fine*.8)*(.86+.22*cloudy);
   // Paving: slabs 0.9 x 0.6 m in running bond, each cut from a slightly different block.
   vec2 slab=dw.xz/vec2(.9,.6);slab.x+=.5*mod(floor(slab.y),2.);vec2 cell=floor(slab),q=fract(slab),e=min(q,1.-q)*vec2(.9,.6);
   float joint=1.-smoothstep(.004+px*.3,.009+px*1.2,min(e.x,e.y)),tone=lsHash(cell+3.),grime=smoothstep(.42,.75,lsNoise(dw.xz*.16)*.55+lsNoise(dw.xz*.7+8.)*.3+lsNoise(dw.xz*3.1)*.15);
   vec3 paved=stone*(.70+.13*tone*mid)*(1.-.2*grime);paved=mix(paved,paved*vec3(1.03,1.,.95),grime);
   paved*=1.-.36*joint*mix(.25,1.,mid);
   // Old chewing gum and drips, the small dark spots of any busy square.
   vec2 gum=dw.xz*1.3,gi=floor(gum);float spot=step(.72,lsHash(gi+40.))*(1.-smoothstep(.018,.03,length(fract(gum)-.2-.6*vec2(lsHash(gi+1.),lsHash(gi+2.)))));paved*=1.-.3*spot*mid;
   // Walls: narrow streaks where rain runs down.
   float streak=smoothstep(.58,.9,lsNoise(vec2(dp.x*3.1,dp.y*.13))*.6+lsNoise(vec2(dp.x*11.,dp.y*.3))*.4)*mid;vec3 wall=stone*(1.-.16*streak*step(dUp,.5));
   // Walls painted brick red are brick: courses of 200 x 67 mm, every brick fired a little differently, in pale recessed mortar.
   vec3 dc=diffuseColor.rgb;float red=smoothstep(2.6,3.6,dc.r/max(dc.g,.004))*smoothstep(1.8,2.6,dc.r/max(dc.b,.004))*(1.-smoothstep(.42,.55,dc.r))*step(dUp,.5);
   if(red>.01){vec2 bk=dp/vec2(.2,.067);bk.x+=.5*mod(floor(bk.y),2.);vec2 bi=floor(bk),bq=fract(bk),be=min(bq,1.-bq)*vec2(.2,.067);float seen=1.-smoothstep(.02,.07,px),fired=lsHash(bi+11.);
    float mortar=1.-smoothstep(.003+px*.3,.007+px,min(be.x,be.y));vec3 brick=wall*(.72+.5*fired)*mix(vec3(1.),vec3(.8,.72,.78),step(.86,lsHash(bi+71.)));
    brick=mix(brick,vec3(.33,.29,.25)*(.8+.3*cloudy),mortar*.75);wall=mix(wall,mix(mix(wall*.93,vec3(.33,.29,.25),.13),brick,seen),red);}
   diffuseColor.rgb=mix(wall,paved,floorish);roughnessFactor=mix(roughnessFactor,.78+.14*speck-.1*tone,floorish*mid);
  }`);};
 material.customProgramCacheKey=()=>key()+'-dressed-stone';return material;}
