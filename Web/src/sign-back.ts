import type * as T from 'three';
/** Shown from behind, a sign sheet is bare metal; a panel printed on both sides reads the right way round. */
export function signBack<M extends T.Material>(m:M,printed=false):M{
 const before=m.onBeforeCompile;m.onBeforeCompile=(s,r)=>{before.call(m,s,r);s.fragmentShader=printed
  ?s.fragmentShader.replace('#include <map_fragment>','#ifdef USE_MAP\n diffuseColor*=texture2D(map,gl_FrontFacing?vMapUv:vec2(1.-vMapUv.x,vMapUv.y));\n#endif')
  :s.fragmentShader.replace('#include <map_fragment>','#include <map_fragment>\n if(!gl_FrontFacing)diffuseColor.rgb=vec3(.34,.35,.35);');};
 m.customProgramCacheKey=()=>'sign-back'+printed;return m;
}
