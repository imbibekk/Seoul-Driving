import {windowLightingGLSL} from './window-lighting';
import {cityField,glazingGLSL} from './glazing';
import {lyingSnowGLSL} from './lying-snow';
import * as T from 'three';
export const worldStyle={snow:{value:0},night:{value:0},time:{value:0},map:{value:0},lamp:{value:new T.DataTexture(new Uint8Array(4),1,1) as T.Texture},rect:{value:new T.Vector4(0,0,1,1)}};
worldStyle.lamp.value.needsUpdate=true;
/** Explicit per-material hooks keep Three's global shader library untouched. */
export function styleMaterial(material:T.MeshStandardMaterial,{surface=false,facade=false,glass=false,landmark=false,facadeStyle=0,snowy=false,lampGain=1}={}){
 const before=material.onBeforeCompile.bind(material),key=material.customProgramCacheKey();
 material.onBeforeCompile=(shader,renderer)=>{before(shader,renderer);Object.assign(shader.uniforms,{uSeoulSnow:worldStyle.snow,uSeoulNight:worldStyle.night,uSeoulTime:worldStyle.time,uSeoulMap:worldStyle.map,uSeoulLamp:worldStyle.lamp,uSeoulRect:worldStyle.rect,uCityField:cityField.map,uCityRect:cityField.rect,uCityOn:cityField.on});
 shader.vertexShader=shader.vertexShader.replace('#include <common>','#include <common>\nvarying vec3 vSeoulWorld;').replace('#include <project_vertex>',`#include <project_vertex>\nvec4 seoulWorld=vec4(transformed,1.0);\n#ifdef USE_INSTANCING\nseoulWorld=instanceMatrix*seoulWorld;\n#endif\nvSeoulWorld=(modelMatrix*seoulWorld).xyz;`);
 shader.fragmentShader=shader.fragmentShader.replace('#include <common>',`${surface?'#define SEOUL_LAMP_SURFACE\n':''}#include <common>
 varying vec3 vSeoulWorld;uniform float uSeoulSnow,uSeoulNight,uSeoulTime,uSeoulMap;uniform sampler2D uSeoulLamp;uniform vec4 uSeoulRect;
 float seoulHash(vec2 p){return fract(sin(dot(p,vec2(127.1,311.7)))*43758.5453);}`);
 if(facade||glass){
  shader.vertexShader='attribute vec3 windowPlan;varying vec3 vWindowPlan;\n'+shader.vertexShader.replace('#include <begin_vertex>','#include <begin_vertex>\n vWindowPlan=windowPlan;');
  shader.fragmentShader='varying vec3 vWindowPlan;\n'+windowLightingGLSL+glazingGLSL+shader.fragmentShader;
 }
 // Pavements gather patchy, trodden snow on level surfaces.
 if(snowy)shader.fragmentShader=lyingSnowGLSL+shader.fragmentShader.replace('#include <normal_fragment_maps>',`#include <normal_fragment_maps>
 vec3 snUp=normalize((viewMatrix*vec4(0.,1.,0.,0.)).xyz);
 if(uSeoulSnow>.001){vec4 sn4=snowOver(vSeoulWorld.xz,1.,uSeoulSnow);float snA=uSeoulSnow*sn4.a*smoothstep(.85,.97,dot(normalize(normal),snUp));
  diffuseColor.rgb=mix(diffuseColor.rgb*(1.-.35*uSeoulSnow),sn4.rgb,snA);roughnessFactor=mix(roughnessFactor,.9,snA);}`);
 if(facade||glass)shader.fragmentShader=shader.fragmentShader.replace('#include <lights_physical_fragment>',`#include <lights_physical_fragment>
 // Coated architectural glass reflects far more head-on than bare glass.
 material.specularColor=mix(material.specularColor,vec3(${glass||facadeStyle===4?'.24':'.13'}),paneSoft);`).replace('#include <lights_fragment_maps>',`#include <lights_fragment_maps>
 #if defined(USE_ENVMAP)&&defined(RE_IndirectSpecular)&&NUM_DIR_LIGHTS>0
 if(paneSoft>.05){
  vec3 sunWorld=(vec4(directionalLights[0].direction,0.)*viewMatrix).xyz;
  vec4 mirror=mirroredCity(vSeoulWorld,sn,reflect(-viewRay,paneNormal),directionalLights[0].color,sunWorld,uSeoulNight);
  radiance=mix(radiance,mirror.rgb*mix(1.,.55,uSeoulNight),mirror.a*paneSoft);
 }
 #endif`);
 // World-space facade coordinates keep the pattern stable between nearby and distant meshes.
 if(facade||glass)shader.fragmentShader=shader.fragmentShader.replace('#include <emissivemap_fragment>',`#include <emissivemap_fragment>
 vec3 sn=normalize(vec3(dot(viewMatrix[0].xyz,normal),dot(viewMatrix[1].xyz,normal),dot(viewMatrix[2].xyz,normal)));
 float along=abs(sn.x)>abs(sn.z)?vSeoulWorld.z:vSeoulWorld.x;
 vec2 cell=${facade?'vMapUv':'vec2(along/3.5,vSeoulWorld.y/3.6)'},room=floor(cell),uv=fract(cell);
 float pane=${glass?'1.0':facadeStyle===1?'step(.05,uv.x)*step(uv.x,.95)*step(.3,uv.y)*step(uv.y,.84)':facadeStyle===4?'step(.03125,fract(uv.x*4.0))*step(fract(uv.x*4.0),.97)*step(.17,uv.y)*step(uv.y,.99)':'((step(.109,uv.x)*step(uv.x,.422))+(step(.566,uv.x)*step(uv.x,.879)))*step(.273,uv.y)*step(uv.y,.852)'};

 float seed=seoulHash(room+floor(vSeoulWorld.xz/60.0));
 vec3 viewRay=normalize(cameraPosition-vSeoulWorld);
 float paneSoft=${facade?`mix(pane,${facadeStyle===4?'.77':facadeStyle===1?'.48':'.37'},smoothstep(.35,1.3,max(fwidth(cell.x),fwidth(cell.y))))*step(.00001,abs(cell.x)+fwidth(cell.x))`:'pane'}*step(abs(sn.y),.65);
 float homeRoom=step(vWindowPlan.x,0.);
 // Seoul curtain walls come in a few glass families (blue-grey, green, silver, bronze) chosen per block; each pane
 // reflects slightly differently. Panes are glossy dielectric glass: dark head-on, reflective at grazing angles.
 float glassFamily=seoulHash(floor(vSeoulWorld.xz/45.0)+3.1);
 vec3 glassTint=glassFamily<.35?vec3(.075,.11,.14):glassFamily<.6?vec3(.065,.11,.10):glassFamily<.82?vec3(.13,.14,.15):vec3(.12,.095,.07);
 vec3 glassGain=mix(vec3(.80,.93,.96),vec3(.98,.93,.88),glassFamily)*(.86+.24*seoulHash(room*1.7+.3));
 ${glass||facadeStyle===4?'vec3 paneTint=glassTint*.22;':'vec3 paneTint=vec3(.012,.016,.019);'}
 diffuseColor.rgb=mix(diffuseColor.rgb,paneTint,paneSoft*${facadeStyle===1?'.72':'.95'});// apartment frames and railings stay visible
 roughnessFactor=mix(roughnessFactor,.055,paneSoft);metalnessFactor=mix(metalnessFactor,0.0,paneSoft);
 float day=1.-uSeoulNight;
 if(paneSoft>.01&&day>.01)totalEmissiveRadiance+=daylitRoom(vSeoulWorld,sn,vWindowPlan,viewRay,homeRoom)*glassGain*paneSoft*day*${glass||facadeStyle===4?'.62':facadeStyle===1?'.75':'.9'};
 // Panes are never perfectly coplanar. A slight tilt per sheet breaks reflections up the way real curtain walls do.
 vec2 sheet=floor(vec2(dot(vSeoulWorld.xz,windowTangent(sn))/1.6,(vSeoulWorld.y-vWindowPlan.y)*vWindowPlan.z));
 vec3 tilt=vec3((windowHash(sheet+vWindowPlan.x)-.5)*.022,(windowHash(sheet.yx+vWindowPlan.x+4.)-.5)*.014,0.);
 vec3 paneNormal=normalize(sn+vec3(windowTangent(sn).x,0.,windowTangent(sn).y)*tilt.x+vec3(0.,tilt.y,0.));
 normal=normalize(mix(normal,(viewMatrix*vec4(paneNormal,0.)).xyz,paneSoft));
 ${!glass&&facadeStyle!==4?`// Stone and tile cladding: panel-to-panel tone variation, and soot streaks washed down below each sill.
 float panel=seoulHash(floor(vec2(along/1.2,vSeoulWorld.y/.9))+room*.13);
 float streak=smoothstep(.62,1.0,seoulHash(vec2(floor(along*5.0),room.y)))*(1.0-smoothstep(0.0,.27,uv.y));
 diffuseColor.rgb*=mix(1.0,(.94+.08*panel)*(1.0-.16*streak),1.0-pane);`:''}
 // At night walls are lit only by city glow; keep them dark so the lit windows carry the façade, as in night photographs.
 diffuseColor.rgb*=mix(1.0,.42,uSeoulNight);
 if(uSeoulNight>.001&&abs(sn.y)<.65){
  float lightPane=paneSoft;
  totalEmissiveRadiance+=nightWindow(vSeoulWorld,sn,vWindowPlan,viewRay)*lightPane*uSeoulNight*(1.-uSeoulMap*.15);
 }
 `);
 shader.fragmentShader=shader.fragmentShader.replace('#include <opaque_fragment>',`${surface?`vec2 lampUv=(vSeoulWorld.xz-uSeoulRect.xy)/uSeoulRect.zw+.5;float inMap=step(0.0,lampUv.x)*step(lampUv.x,1.0)*step(0.0,lampUv.y)*step(lampUv.y,1.0);outgoingLight+=texture2D(uSeoulLamp,lampUv).rgb*${(2.05*lampGain).toFixed(3)}*diffuseColor.rgb*uSeoulNight*inMap*(1.0-uSeoulMap*.35);`:''}
 ${!landmark?`outgoingLight=mix(outgoingLight,(vec3(.32)+vec3(dot(outgoingLight,vec3(.2126,.7152,.0722)))*.35)*vec3(.86,.96,1.02),uSeoulMap*.78);`:''}
 #include <opaque_fragment>`);
 };material.customProgramCacheKey=()=>key+`-seoul-style-${surface}-${facade}-${glass}-${landmark}-${facadeStyle}-${snowy}-${lampGain}`;return material;
}
