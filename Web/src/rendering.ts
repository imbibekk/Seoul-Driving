import * as T from 'three';
import {FilmShader} from './realism';
import {cityField} from './glazing';
import {worldStyle} from './world-style';
import {ShaderPass} from 'three/addons/postprocessing/ShaderPass.js';
import {UnrealBloomPass} from 'three/addons/postprocessing/UnrealBloomPass.js';
import {WetRoadReflection} from './wet-road';
import {QualityController,type Quality} from './quality';
import {EffectComposer} from 'three/addons/postprocessing/EffectComposer.js';
import {RenderPass} from 'three/addons/postprocessing/RenderPass.js';
import {GTAOPass} from 'three/addons/postprocessing/GTAOPass.js';
import {tidyInstances} from './instance-upkeep';
import {OutputPass} from 'three/addons/postprocessing/OutputPass.js';
/** Scene, contact shadows at reduced resolution, bloom, film response and tone mapping. */
export class CityRendering {
 readonly wetRoad=new WetRoadReflection();
 readonly film=new ShaderPass(FilmShader);readonly bloom=new UnrealBloomPass(new T.Vector2(innerWidth/2,innerHeight/2),.16,.55,1.15);
 composer:EffectComposer;ao:GTAOPass;quality=new QualityController((new URLSearchParams(location.search).get('quality') as Quality)||'auto',matchMedia('(pointer:coarse)').matches);
 constructor(private renderer:T.WebGLRenderer,private scene:T.Scene,private camera:T.PerspectiveCamera){const rt=new T.WebGLRenderTarget(innerWidth,innerHeight,{type:T.HalfFloatType});this.composer=new EffectComposer(renderer,rt);
 // Only the scene target is multisampled. It also keeps its depth, which ambient occlusion reads instead of drawing the city again.
 const sceneTarget=this.composer.renderTarget2;sceneTarget.samples=4;sceneTarget.depthTexture=new T.DepthTexture(sceneTarget.width,sceneTarget.height,T.UnsignedIntType);this.composer.addPass(new RenderPass(scene,camera));this.ao=new GTAOPass(scene,camera);this.ao.setGBuffer(sceneTarget.depthTexture,undefined);this.ao.updateGtaoMaterial({radius:1.8,thickness:.8,distanceExponent:1.5,distanceFallOff:1,scale:1,samples:8,screenSpaceRadius:false});this.ao.updatePdMaterial({radius:4,samples:8});this.ao.blendIntensity=.65;
 this.composer.addPass(this.ao);this.composer.addPass(this.bloom);this.composer.addPass(this.film);this.composer.addPass(new OutputPass());this.resize();renderer.info.autoReset=false;}
 setQuality(mode:Quality){this.quality=new QualityController(mode,matchMedia('(pointer:coarse)').matches);this.resize();}
 resize(){cityField.allowed=this.quality.detailed;if(!cityField.allowed)cityField.on.value=0;else if(cityField.rect.value.x||cityField.rect.value.y)cityField.on.value=1;
 this.renderer.setPixelRatio(this.quality.ratioFor(devicePixelRatio));const target=this.composer.renderTarget2,samples=this.quality.detailed?4:2;if(target.samples!==samples){target.samples=samples;target.dispose();}this.composer.setPixelRatio(this.renderer.getPixelRatio());this.composer.setSize(innerWidth,innerHeight);const r=this.renderer.getPixelRatio(),soft=Math.min(1,r);this.ao.setSize(Math.round(innerWidth*.65*soft),Math.round(innerHeight*.65*soft));this.bloom.setSize(Math.round(innerWidth*.6*soft),Math.round(innerHeight*.6*soft));this.film.uniforms.texel.value.set(1/(innerWidth*r),1/(innerHeight*r));}
 render(overview:boolean,film:number,weather:T.Object3D){this.renderer.info.reset();tidyInstances(this.scene);
 this.wetRoad.update(this.renderer,this.scene,this.camera,overview,this.quality.detailed,film,weather);this.ao.enabled=!overview&&this.quality.detailed;this.bloom.enabled=!overview&&this.quality.detailed;const night=worldStyle.night.value;this.bloom.threshold=T.MathUtils.lerp(1.15,.6,night);this.bloom.strength=T.MathUtils.lerp(.16,.34,night);this.film.uniforms.strength.value=overview?.35:1;this.composer.readBuffer=this.composer.renderTarget2;this.composer.writeBuffer=this.composer.renderTarget1;this.composer.render();}
}
