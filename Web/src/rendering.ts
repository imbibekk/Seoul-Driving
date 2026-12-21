import * as T from 'three';
import {WetRoadReflection} from './wet-road';
import {QualityController,type Quality} from './quality';
import {EffectComposer} from 'three/addons/postprocessing/EffectComposer.js';
import {RenderPass} from 'three/addons/postprocessing/RenderPass.js';
import {GTAOPass} from 'three/addons/postprocessing/GTAOPass.js';
import {OutputPass} from 'three/addons/postprocessing/OutputPass.js';
/** Contact shadows at reduced resolution; opaque foliage cards are excluded from the AO depth pass. */
export class CityRendering {
 readonly wetRoad=new WetRoadReflection();
 composer:EffectComposer;ao:GTAOPass;quality=new QualityController((new URLSearchParams(location.search).get('quality') as Quality)||'auto',matchMedia('(pointer:coarse)').matches);
 constructor(private renderer:T.WebGLRenderer,private scene:T.Scene,private camera:T.PerspectiveCamera){const rt=new T.WebGLRenderTarget(innerWidth,innerHeight,{type:T.HalfFloatType});rt.samples=4;this.composer=new EffectComposer(renderer,rt);this.composer.addPass(new RenderPass(scene,camera));this.ao=new GTAOPass(scene,camera);this.ao.updateGtaoMaterial({radius:1.8,thickness:.8,distanceExponent:1.5,distanceFallOff:1,scale:1,samples:8,screenSpaceRadius:false});this.ao.updatePdMaterial({radius:4,samples:8});this.ao.blendIntensity=.65;
 const render=this.ao.render.bind(this.ao);this.ao.render=(...args)=>{const hidden:T.Object3D[]=[];scene.traverse(o=>{if(o instanceof T.Mesh&&o.visible&&((o.material as T.Material).userData?.sharedFoliage)){hidden.push(o);o.visible=false;}});render(...args);hidden.forEach(o=>o.visible=true);};
 this.composer.addPass(this.ao);this.composer.addPass(new OutputPass());this.resize();renderer.info.autoReset=false;}
 setQuality(mode:Quality){this.quality=new QualityController(mode,matchMedia('(pointer:coarse)').matches);this.resize();}
 resize(){this.renderer.setPixelRatio(Math.min(devicePixelRatio,this.quality.detailed?1.7:1));this.composer.setPixelRatio(this.renderer.getPixelRatio());this.composer.setSize(innerWidth,innerHeight);this.ao.setSize(Math.round(innerWidth*.65),Math.round(innerHeight*.65));}
 render(overview:boolean,film:number,weather:T.Object3D){this.renderer.info.reset();
 this.wetRoad.update(this.renderer,this.scene,this.camera,overview,this.quality.detailed,film,weather);this.ao.enabled=!overview&&this.quality.detailed;this.composer.render();}
}
