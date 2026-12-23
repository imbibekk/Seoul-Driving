import * as T from 'three';
/** Cuts one wide mesh into squares that share its vertices, so the squares behind the camera are skipped. */
export function splitMesh(mesh:T.Mesh,size:number){
 const source=mesh.geometry,position=source.getAttribute('position'),index=source.index,count=index?index.count:position.count,cells=new Map<string,number[]>();
 for(let i=0;i<count;i+=3){const v=[0,1,2].map(k=>index?index.getX(i+k):i+k),x=(position.getX(v[0])+position.getX(v[1])+position.getX(v[2]))/3,z=(position.getZ(v[0])+position.getZ(v[1])+position.getZ(v[2]))/3,k=Math.floor(x/size)+'_'+Math.floor(z/size);let list=cells.get(k);if(!list)cells.set(k,list=[]);list.push(...v);}
 const group=new T.Group();group.name=mesh.name;group.position.copy(mesh.position);group.quaternion.copy(mesh.quaternion);group.scale.copy(mesh.scale);group.renderOrder=mesh.renderOrder;group.userData=mesh.userData;
 const point=new T.Vector3(),box=new T.Box3();
 for(const list of cells.values()){const g=new T.BufferGeometry();for(const [name,a] of Object.entries(source.attributes))g.setAttribute(name,a);g.setIndex(new T.BufferAttribute(position.count<65536?new Uint16Array(list):new Uint32Array(list),1));
  box.makeEmpty();for(const v of list)box.expandByPoint(point.fromBufferAttribute(position as T.BufferAttribute,v));g.boundingBox=box.clone();g.boundingSphere=box.getBoundingSphere(new T.Sphere());
  const part=new T.Mesh(g,mesh.material);part.name=mesh.name;part.castShadow=mesh.castShadow;part.receiveShadow=mesh.receiveShadow;part.renderOrder=mesh.renderOrder;part.userData=mesh.userData;group.add(part);}
 return group;
}
