import * as T from 'three';
import {styleMaterial} from './world-style';
/**
 * Top of a railway: ballast with concrete sleepers under each track, and a cast walkway on viaducts.
 * uv is in metres, across and along the line. Sleepers and stones dissolve into their average before they are finer than a pixel.
 */
export function trackBed(viaduct:boolean){
 const material=styleMaterial(new T.MeshStandardMaterial({color:'#ffffff',roughness:.96,side:T.DoubleSide})),before=material.onBeforeCompile,key=material.customProgramCacheKey();
 material.onBeforeCompile=(shader,renderer)=>{before.call(material,shader,renderer);
  shader.vertexShader='attribute vec2 uv1;varying vec2 vTrack;\n'+shader.vertexShader.replace('#include <begin_vertex>','#include <begin_vertex>\n vTrack=uv1;');
  shader.fragmentShader=`varying vec2 vTrack;
float trackHash(vec2 p){vec3 q=fract(vec3(p.xyx)*vec3(.1031,.1030,.0973));q+=dot(q,q.yzx+33.33);return fract((q.x+q.y)*q.z);}
`+shader.fragmentShader.replace('#include <color_fragment>',`#include <color_fragment>
{
 vec2 at=vTrack;vec2 fw=fwidth(at);float px=max(fw.x,fw.y);
 float side=${viaduct?'abs(abs(at.x)-1.9)':'abs(at.x)'},aa=fw.x+.02;
 // Broken granite: two sizes of stone, browner near the rails where brake dust settles.
 float stone=mix(trackHash(floor(at*vec2(17.,15.)+trackHash(floor(at*6.))*2.)),trackHash(floor(at*31.)),.4);
 stone=mix(stone,.5,smoothstep(.03,.12,px));
 float drift=trackHash(floor(at*vec2(.7,.13)));
 vec3 ballast=vec3(.155,.145,.132)*(.55+.9*stone)*(.9+.2*drift);
 ballast=mix(ballast,vec3(.13,.09,.062)*(.6+.8*stone),.5*(1.-smoothstep(.0,.5,abs(side-.75))));
 // Prestressed sleepers every 62 cm, 2.4 m long.
 float along=abs(fract(at.y/.62)-.5)*.62,blur=fw.y+.012;
 float tie=(1.-smoothstep(.12-blur*.5,.12+blur*.5,along))*(1.-smoothstep(1.2-aa,1.2+aa,side));
 tie=mix(tie,.39*(1.-smoothstep(1.2-aa,1.2+aa,side)),smoothstep(.12,.4,fw.y));
 vec3 sleeper=vec3(.30,.285,.262)*(.82+.3*trackHash(vec2(floor(at.y/.62),3.)));
 vec3 bed=mix(ballast,sleeper,tie*.92);
${viaduct?` // Cast walkway and cable trough outside the ballast.
 float walkway=smoothstep(3.3-aa,3.3+aa,abs(at.x));
 float joint=1.-.35*(1.-smoothstep(.01,.03+fw.y,abs(fract(at.y/6.)-.5)*6.))*(1.-smoothstep(.1,.5,fw.y));
 bed=mix(bed,vec3(.37,.355,.325)*joint*(.92+.12*drift),walkway);`:''}
 diffuseColor.rgb=bed;
}`);};
 material.customProgramCacheKey=()=>key+'-track-'+viaduct;return material;}
