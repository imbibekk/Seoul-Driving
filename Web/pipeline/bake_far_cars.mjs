// Bakes public/models/fleet/*Far.glb from the full vehicles. Needs @gltf-transform/core, extensions and functions, meshoptimizer and sharp.
// Usage: node bake_far_cars.mjs ../public/models/fleet
import {NodeIO,Document} from '@gltf-transform/core';import {ALL_EXTENSIONS} from '@gltf-transform/extensions';import {dequantize,weld,simplify,flatten,clearNodeTransform} from '@gltf-transform/functions';import {MeshoptDecoder,MeshoptSimplifier} from 'meshoptimizer';import sharp from 'sharp';
await MeshoptDecoder.ready;await MeshoptSimplifier.ready;
const io=new NodeIO().registerExtensions(ALL_EXTENSIONS).registerDependencies({'meshopt.decoder':MeshoptDecoder}),dir=process.argv[2];
const K={CarPaintDrive:[1.506,-1.294,.774,.344],CarWhiteDrive:[1.474,-1.315,.785,.354],CarTaxiDrive:[1.423,-1.289,.764,.339],FleetCrossover:[1.411,-1.411,.799,.355],FleetHatch:[1.241,-1.241,.739,.303],FleetDelivery:[1.409,-1.409,.743,.304]};
const lin=v=>v<=.04045?v/12.92:((v+.055)/1.055)**2.4;
for(const [n,[f,r,track,rad]] of Object.entries(K)){
 const d=await io.read(`${dir}/${n}.glb`);await d.transform(dequantize(),flatten(),weld({}),simplify({simplifier:MeshoptSimplifier,ratio:.06,error:.012,lockBorder:false}));
 const P=[],N=[],C=[],Q=[],I=[];const push=(p,nn,c,q)=>{P.push(...p);N.push(...nn);C.push(...c.map(v=>Math.round(Math.max(0,Math.min(1,v))*255)),255);Q.push(...q.map(v=>Math.round(v*255)))};
 for(const node of d.getRoot().listNodes()){const mesh=node.getMesh();if(!mesh)continue;clearNodeTransform(node);
  for(const prim of node.getMesh().listPrimitives()){const m=prim.getMaterial(),name=m.getName(),pos=prim.getAttribute('POSITION'),nor=prim.getAttribute('NORMAL'),uv=prim.getAttribute('TEXCOORD_0'),tex=m.getBaseColorTexture();
   let img;if(tex&&uv){const o=await sharp(Buffer.from(tex.getImage())).resize(256,256,{fit:'fill'}).removeAlpha().raw().toBuffer();img=(u,v)=>{const x=Math.min(255,Math.floor((u-Math.floor(u))*256)),y=Math.min(255,Math.floor((v-Math.floor(v))*256)),i=(y*256+x)*3;return [0,1,2].map(k=>lin(o[i+k]/255));};}
   const coat=/Coat/.test(name),glass=/Glass|Smoke/.test(name),decal=/Plate|Lettering|Sign/.test(name),paint=coat||(!!img&&!decal),b=P.length/3,base=m.getBaseColorFactor().slice(0,3);
   const q=glass?[0,.05,0,0]:paint?[.35,.34,0,1]:[m.getMetallicFactor(),m.getRoughnessFactor(),/LED|Sign/.test(name)?1:0,0];
   for(let i=0;i<pos.getCount();i++){const c=coat?[1,1,1]:glass?[.004,.006,.008]:/Diode/.test(name)?[.25,.006,.004]:img?img(...uv.getElement(i,[])):base;push(pos.getElement(i,[]),nor.getElement(i,[]),c,q);}
   const idx=prim.getIndices();for(let i=0;i<idx.getCount();i++)I.push(b+idx.getScalar(i));}}
 // Twelve-sided wheels: tyre tread, sidewall and alloy face.
 for(const x of [f,r])for(const s of [-1,1]){const z=s*track,o=z+s*.105,seg=12,ring=(R,zz,nn,c,q)=>{const b=P.length/3;for(let k=0;k<seg;k++){const a=k/seg*Math.PI*2;push([x+Math.cos(a)*R,rad+Math.sin(a)*R,zz],nn||[Math.cos(a),Math.sin(a),0],c,q);}return b;};
  const T=[.01,.01,.011],A=[.38,.4,.42],tq=[0,.9,0,0],aq=[.7,.35,0,0],tri=(a,b,c)=>s>0?I.push(a,b,c):I.push(a,c,b);
  const a=ring(rad,o-s*.21,null,T,tq),b=ring(rad,o,null,T,tq),c=ring(rad,o,[0,0,s],T,tq),e=ring(rad*.66,o,[0,0,s],T,tq),g=ring(rad*.64,o-s*.01,[0,0,s],A,aq),h=P.length/3;push([x,rad,o-s*.03],[0,0,s],[.12,.13,.14],aq);
  for(let k=0;k<seg;k++){const j=(k+1)%seg;tri(a+k,b+j,b+k);tri(a+k,a+j,b+j);tri(c+k,c+j,e+j);tri(c+k,e+j,e+k);tri(g+k,g+j,h);}}
 const out=new Document(),buf=out.createBuffer(),acc=(t,arr,norm=false)=>out.createAccessor().setType(t).setArray(arr).setNormalized(norm).setBuffer(buf);
 const p=out.createPrimitive().setAttribute('POSITION',acc('VEC3',new Float32Array(P))).setAttribute('NORMAL',acc('VEC3',new Int8Array(N.map(v=>Math.round(v*127))),true)).setAttribute('COLOR_0',acc('VEC4',new Uint8Array(C),true)).setAttribute('_SURFACE',acc('VEC4',new Uint8Array(Q),true)).setIndices(acc('SCALAR',new Uint16Array(I)));
 // Three-byte normals are padded by the writer.
 out.createScene().addChild(out.createNode(n+'Far').setMesh(out.createMesh().addPrimitive(p)));await io.write(`${dir}/${n}Far.glb`,out);console.log(n,'tris',I.length/3,'verts',P.length/3);
}
