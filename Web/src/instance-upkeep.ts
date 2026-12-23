import * as T from 'three';
type Kept=T.InstancedMesh&{keptMask?:number;sentCount?:number};
type Sent=T.InstancedBufferAttribute&{sentVersion?:number};
/**
 * Crowds and traffic refill their instance lists every frame. The video card is sent only the places in use, and meshes without
 * a single instance are left out altogether, with their buffers. Call once per frame before drawing.
 */
export function tidyInstances(root:T.Object3D){root.traverseVisible(o=>{
 const m=o as Kept;if(!m.isInstancedMesh)return;
 if(!m.count){if(m.keptMask===undefined){m.keptMask=m.layers.mask;m.layers.mask=0;}return;}
 if(m.keptMask!==undefined){m.layers.mask=m.keptMask;m.keptMask=undefined;}
 const grown=m.count>(m.sentCount??0);
 for(const a of [m.instanceMatrix,m.instanceColor] as (Sent|null)[]){if(!a)continue;
  // Places that were filled earlier but not in use when last sent.
  if(grown&&a.sentVersion===a.version)a.needsUpdate=true;
  if(a.sentVersion!==a.version){a.clearUpdateRanges();a.addUpdateRange(0,m.count*a.itemSize);a.sentVersion=a.version;}}
 m.sentCount=m.count;
});}
