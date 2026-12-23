// Packs the native driver's cabin into public/models/cockpit.glb.
// Usage: node bake_cockpit.mjs <folder with SM_Cockpit, SM_CarSteering, SM_CarBonnet, SM_WindscreenArm .glb> <output .glb>
// Needs @gltf-transform/{core,extensions,functions} and meshoptimizer.
import {NodeIO} from '@gltf-transform/core';import {ALL_EXTENSIONS} from '@gltf-transform/extensions';
import {mergeDocuments,meshopt,prune,unpartition,weld} from '@gltf-transform/functions';import {MeshoptEncoder} from 'meshoptimizer';
const [,,input,output]=process.argv;await MeshoptEncoder.ready;
const io=new NodeIO().registerExtensions(ALL_EXTENSIONS).registerDependencies({'meshopt.encoder':MeshoptEncoder});
let doc;for(const part of ['Cockpit','CarSteering','CarBonnet','WindscreenArm']){
 const d=await io.read(`${input}/SM_${part}.glb`);for(const n of d.getRoot().listNodes())n.setName(part);for(const m of d.getRoot().listMeshes())m.setName(part);
 // Screens are drawn live and plain materials carry their own colour, so no baked image is needed.
 for(const m of d.getRoot().listMaterials()){if(/Leather/.test(m.getName()))m.setBaseColorFactor([.0222,.0212,.0242,1]);m.setBaseColorTexture(null).setNormalTexture(null).setMetallicRoughnessTexture(null).setEmissiveTexture(null);}
 if(doc)mergeDocuments(doc,d);else doc=d;}
const [scene,...rest]=doc.getRoot().listScenes();for(const s of rest){for(const n of s.listChildren())scene.addChild(n);s.dispose();}
await doc.transform(unpartition(),weld(),prune({keepAttributes:true}),meshopt({encoder:MeshoptEncoder,level:'medium',quantizePosition:16}));
await io.write(output,doc);
