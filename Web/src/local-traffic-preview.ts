import {Box3, Group, Mesh, Vector3, type Object3D} from 'three';
import {GLTFLoader} from 'three/addons/loaders/GLTFLoader.js';
import type {Agent} from './traffic';

export async function loadLocalFleet(agents: Agent[], install: (id: number, model: Object3D) => void) {
 const loader = new GLTFLoader();
 const kinds = ['Buses', 'Taxis', 'Cars'] as const;
 await Promise.all(kinds.map(async kind => {
  const matches = agents.filter(agent => {
   if (agent.bus) return kind === 'Buses';
   return kind === 'Taxis' && agent.id % 4 === 2 || kind === 'Cars' && agent.id % 4 === 3;
  });
  if (!matches.length) return;
  try {
   const {scene} = await loader.loadAsync('/__local-fleet/SeoulTraffic_' + kind + '.glb');
   // The sampler faces +Z. The simulation faces -Z and positions vehicles at pavement level.
   scene.rotation.y = Math.PI;
   const bounds = new Box3().setFromObject(scene);
   const center = bounds.getCenter(new Vector3());
   // Keep the 11.175 m bus inside the simulated 10.3 m collision envelope.
   const scale = kind === 'Buses' ? Math.min(1, 10.3 / (bounds.max.z - bounds.min.z)) : 1;
   scene.scale.setScalar(scale);
   scene.position.set(-center.x * scale, -bounds.min.y * scale, -center.z * scale);
   scene.traverse(child => {
    if (child instanceof Mesh) child.castShadow = child.receiveShadow = true;
   });
   for (const agent of matches) {
    const pivot = new Group();
    pivot.add(scene.clone());
    install(agent.id, pivot);
   }
  } catch (error) {
   console.warn('Local traffic preview could not load ' + kind, error);
  }
 }));
}
