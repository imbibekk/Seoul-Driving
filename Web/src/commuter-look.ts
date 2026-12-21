import * as T from 'three';
import {worldStyle} from './world-style';

const jackets=['#454d51','#4b5348','#585059','#615449','#394a5c','#655e55'];
const shirts=['#584047','#5d6977','#62655d','#53455a','#6c6054','#495866'];
const denim=['#4e6479','#4a5156','#354657','#646165'];
const shoes=['#deddd6','#afa79a','#8d9197','#72767a'];
const looks=[jackets,shirts].map(colors=>colors.flatMap((top,i)=>denim.map((trouser,j)=>({
 top,trouser,shoe:shoes[(i+j)%shoes.length],
 topTint:new T.Color(top),legTint:new T.Color(trouser),shoeTint:new T.Color(shoes[(i+j)%shoes.length])
}))));
export const outfitIndex=(seed:number)=>Math.floor(seed/13)%2;
export function commuterLook(seed:number){
 const index=Math.imul(seed^(seed>>>16),0x45d9f3b)>>>0;
 const palette=looks[outfitIndex(seed)];
 return palette[((index^(index>>>12))>>>0)%palette.length];
}
export function commuterFace(seed:number){return (Math.imul(seed^(seed>>>8),0x27d4eb2d)>>>28)%4;}

// The atlas keeps shoes and skin in separate rectangles. Only blue denim
// occupies the blue-dominant texels in the clothes rectangle.
export function outfitMaterial(template:T.MeshStandardMaterial,variant:number){
 const material=template.clone();
 const cabin={value:0};
 const top={value:new T.Color()},leg={value:new T.Color()},shoe={value:new T.Color()};
 material.onBeforeCompile=shader=>{
  Object.assign(shader.uniforms,{commuterTop:top,commuterLeg:leg,commuterShoe:shoe,commuterCabin:cabin,busNight:worldStyle.night});
  shader.fragmentShader=shader.fragmentShader.replace('#include <common>',`#include <common>
   uniform float commuterCabin, busNight;
   uniform vec3 commuterTop, commuterLeg, commuterShoe;`).replace('#include <map_fragment>',`#include <map_fragment>
   if(vMapUv.y<.6666){
    vec3 cloth=diffuseColor.rgb;
    float jeans=smoothstep(.004,.024,cloth.b-max(cloth.r,cloth.g*.82));
    float light=dot(cloth,vec3(.2126,.7152,.0722));
    diffuseColor.rgb=mix(cloth,light*mix(commuterTop/${variant===0?'0.040':'0.026'},commuterLeg/.12,jeans),.86);
   }else if(vMapUv.x>.5){diffuseColor.rgb*=commuterShoe;}`).replace('#include <emissivemap_fragment>',`#include <emissivemap_fragment>
    totalEmissiveRadiance+=diffuseColor.rgb*commuterCabin*busNight*vec3(.49,.54,.57);`);
 };
 material.customProgramCacheKey=()=>'commuter-clothes-'+variant;
 return {material,cabin,apply(seed:number){
  const look=commuterLook(seed);top.value.copy(look.topTint);leg.value.copy(look.legTint);shoe.value.copy(look.shoeTint);
 }};
}
