import {windowLightingGLSL} from './window-lighting';
import * as T from 'three';
export const worldStyle={snow:{value:0},night:{value:0},time:{value:0},map:{value:0},lamp:{value:new T.DataTexture(new Uint8Array(4),1,1) as T.Texture},rect:{value:new T.Vector4(0,0,1,1)}};
worldStyle.lamp.value.needsUpdate=true;
/** Explicit per-material hooks keep Three's global shader library untouched. */
export function styleMaterial(material:T.MeshStandardMaterial,{surface=false,facade=false,glass=false,landmark=false,facadeStyle=0,snowy=false,lampGain=1}={}){
 const before=material.onBeforeCompile.bind(material),key=material.customProgramCacheKey();
 material.onBeforeCompile=(shader,renderer)=>{before(shader,renderer);Object.assign(shader.uniforms,{uSeoulSnow:worldStyle.snow,uSeoulNight:worldStyle.night,uSeoulTime:worldStyle.time,uSeoulMap:worldStyle.map,uSeoulLamp:worldStyle.lamp,uSeoulRect:worldStyle.rect});
 shader.vertexShader=shader.vertexShader.replace('#include <common>','#include <common>\nvarying vec3 vSeoulWorld;').replace('#include <project_vertex>',`#include <project_vertex>\nvec4 seoulWorld=vec4(transformed,1.0);\n#ifdef USE_INSTANCING\nseoulWorld=instanceMatrix*seoulWorld;\n#endif\nvSeoulWorld=(modelMatrix*seoulWorld).xyz;`);
 shader.fragmentShader=shader.fragmentShader.replace('#include <common>',`#include <common>
 varying vec3 vSeoulWorld;uniform float uSeoulSnow,uSeoulNight,uSeoulTime,uSeoulMap;uniform sampler2D uSeoulLamp;uniform vec4 uSeoulRect;
 float seoulHash(vec2 p){return fract(sin(dot(p,vec2(127.1,311.7)))*43758.5453);}`);
 if(facade||glass){
  shader.vertexShader='attribute vec3 windowPlan;varying vec3 vWindowPlan;\n'+shader.vertexShader.replace('#include <begin_vertex>','#include <begin_vertex>\n vWindowPlan=windowPlan;');
  shader.fragmentShader='varying vec3 vWindowPlan;\n'+windowLightingGLSL+shader.fragmentShader;
 }
 // Pavements gather patchy, trodden snow on level surfaces.
 if(snowy)shader.fragmentShader=shader.fragmentShader.replace('#include <normal_fragment_maps>',`#include <normal_fragment_maps>
 vec3 snUp=normalize((viewMatrix*vec4(0.,1.,0.,0.)).xyz);vec2 snC=vSeoulWorld.xz*.7;vec2 snI=floor(snC),snF=fract(snC);snF=snF*snF*(3.-2.*snF);
 float snN=mix(mix(seoulHash(snI),seoulHash(snI+vec2(1,0)),snF.x),mix(seoulHash(snI+vec2(0,1)),seoulHash(snI+vec2(1,1)),snF.x),snF.y);
 diffuseColor.rgb=mix(diffuseColor.rgb,vec3(.86,.88,.92),uSeoulSnow*smoothstep(.85,.97,dot(normalize(normal),snUp))*smoothstep(.25,.6,snN*.6+uSeoulSnow*.45));`);
 // World-space facade coordinates keep the pattern stable between nearby and distant meshes.
 if(facade||glass)shader.fragmentShader=shader.fragmentShader.replace('#include <emissivemap_fragment>',`#include <emissivemap_fragment>
 vec3 sn=normalize(vec3(dot(viewMatrix[0].xyz,normal),dot(viewMatrix[1].xyz,normal),dot(viewMatrix[2].xyz,normal)));
 float along=abs(sn.x)>abs(sn.z)?vSeoulWorld.z:vSeoulWorld.x;
 vec2 cell=${facade?'vMapUv':'vec2(along/3.5,vSeoulWorld.y/3.6)'},room=floor(cell),uv=fract(cell);
 float pane=${glass?'1.0':facadeStyle===1?'step(.05,uv.x)*step(uv.x,.95)*step(.3,uv.y)*step(uv.y,.84)':facadeStyle===4?'step(.03125,fract(uv.x*4.0))*step(fract(uv.x*4.0),.97)*step(.17,uv.y)*step(uv.y,.99)':'((step(.109,uv.x)*step(uv.x,.422))+(step(.566,uv.x)*step(uv.x,.879)))*step(.273,uv.y)*step(uv.y,.852)'};

 float seed=seoulHash(room+floor(vSeoulWorld.xz/60.0));
 vec3 viewRay=normalize(cameraPosition-vSeoulWorld);vec2 parallax=uv+vec2(abs(sn.x)>.5?viewRay.z:viewRay.x,viewRay.y)*.18;
 float wall=step(.12,parallax.x)*step(parallax.x,.88),ceiling=smoothstep(.65,.94,parallax.y);
 float blind=step(.82,seed)*step(.6,uv.y);
 vec3 roomColor=mix(vec3(.025,.047,.060),vec3(.18,.22,.24),ceiling)*mix(.5,1.0,wall);
 roomColor=mix(roomColor,vec3(.23,.24,.22),blind);
 // Seoul curtain walls come in a few glass families (blue-grey, green, silver, bronze) chosen per block; each pane
 // reflects slightly differently. Panes are glossy dielectric glass: dark head-on, reflective at grazing angles.
 float glassFamily=seoulHash(floor(vSeoulWorld.xz/45.0)+3.1);
 vec3 glassTint=glassFamily<.35?vec3(.075,.11,.14):glassFamily<.6?vec3(.065,.11,.10):glassFamily<.82?vec3(.13,.14,.15):vec3(.12,.095,.07);
 ${glass||facadeStyle===4?'roomColor=mix(glassTint,roomColor,.3)*(.8+.4*seoulHash(room*1.7+.3));':''}
 diffuseColor.rgb=mix(diffuseColor.rgb,roomColor,pane*${facadeStyle===1?'.4':'.83'});// apartment frames and railings stay visible
 roughnessFactor=mix(roughnessFactor,.07,pane);metalnessFactor=mix(metalnessFactor,0.0,pane);
 ${!glass&&facadeStyle!==4?`// Stone and tile cladding: panel-to-panel tone variation, and soot streaks washed down below each sill.
 float panel=seoulHash(floor(vec2(along/1.2,vSeoulWorld.y/.9))+room*.13);
 float streak=smoothstep(.62,1.0,seoulHash(vec2(floor(along*5.0),room.y)))*(1.0-smoothstep(0.0,.27,uv.y));
 diffuseColor.rgb*=mix(1.0,(.94+.08*panel)*(1.0-.16*streak),1.0-pane);`:''}
 // At night walls are lit only by city glow; keep them dark so the lit windows carry the façade, as in night photographs.
 diffuseColor.rgb*=mix(1.0,.42,uSeoulNight);
 if(uSeoulNight>.001&&abs(sn.y)<.65){
  float lightPane=pane;
  ${facade?`float apertureAverage=${facadeStyle===4?'.77':facadeStyle===1?'.48':'.37'};
  lightPane=mix(pane,apertureAverage,smoothstep(.35,1.3,max(fwidth(cell.x),fwidth(cell.y))))*step(.00001,abs(cell.x)+fwidth(cell.x));`:''}
  totalEmissiveRadiance+=nightWindow(vSeoulWorld,sn,vWindowPlan,viewRay)*lightPane*uSeoulNight*(1.-uSeoulMap*.15);
 }
 `);
 shader.fragmentShader=shader.fragmentShader.replace('#include <opaque_fragment>',`${surface?`vec2 lampUv=(vSeoulWorld.xz-uSeoulRect.xy)/uSeoulRect.zw+.5;float inMap=step(0.0,lampUv.x)*step(lampUv.x,1.0)*step(0.0,lampUv.y)*step(lampUv.y,1.0);outgoingLight+=texture2D(uSeoulLamp,lampUv).rgb*${(2.05*lampGain).toFixed(3)}*diffuseColor.rgb*uSeoulNight*inMap*(1.0-uSeoulMap*.35);`:''}
 ${!landmark?`outgoingLight=mix(outgoingLight,(vec3(.32)+vec3(dot(outgoingLight,vec3(.2126,.7152,.0722)))*.35)*vec3(.86,.96,1.02),uSeoulMap*.78);`:''}
 #include <opaque_fragment>`);
 };material.customProgramCacheKey=()=>key+`-seoul-style-${surface}-${facade}-${glass}-${landmark}-${facadeStyle}-${snowy}-${lampGain}`;return material;
}
