import * as T from 'three';
import type {Ring} from './city';
let material:T.MeshStandardMaterial|undefined;
export function makePaving(ring:Ring,y=.305){
 if(!material){const loader=new T.TextureLoader();const map=(kind:string)=>{const t=loader.load('./materials/concrete_pavement_'+kind+'.jpg');t.wrapS=t.wrapT=T.RepeatWrapping;t.anisotropy=16;if(kind==='diff')t.colorSpace=T.SRGBColorSpace;return t;};material=new T.MeshStandardMaterial({map:map('diff'),normalMap:map('normal'),roughnessMap:map('rough'),normalScale:new T.Vector2(.55,.55),roughness:.9,color:'#eeeae2'});}
 const shape=new T.Shape(ring.map(p=>new T.Vector2(p[0],-p[1]))),g=new T.ShapeGeometry(shape);g.rotateX(-Math.PI/2);g.translate(0,y,0);const p=g.getAttribute('position'),uv=g.getAttribute('uv');for(let i=0;i<p.count;i++)uv.setXY(i,p.getX(i)/4,p.getZ(i)/4);const mesh=new T.Mesh(g,material);mesh.receiveShadow=true;return mesh;
}

/** Staggered, light granite setts in the street-level Jongno photograph.
 * The streetscape maps one repeat to two metres on either horizontal axis. */
export function jongnoPavers(){
 const n=512,data=new Uint8Array(n*n*4);
 let seed=6709;
 const rnd=()=>{seed=seed*16807%2147483647;return seed/2147483647;};
 const blocks=Array.from({length:128},()=>Math.round(179+rnd()*27));
 for(let y=0;y<n;y++)for(let x=0;x<n;x++){
  const row=y>>5,colX=(x+(row%2)*32)%n;
  const grout=Math.min(colX%64,63-colX%64,y%32,31-y%32);
  const shade=blocks[row*8+(colX>>6)],grain=(rnd()-.5)*19;
  const value=grout===0?shade*.66+grain:grout===1?shade*.88+grain:shade+grain;
  const i=(y*n+x)*4;
  data[i]=value+2;data[i+1]=value+1;data[i+2]=value;data[i+3]=255;
 }
 const map=new T.DataTexture(data,n,n);map.wrapS=map.wrapT=T.RepeatWrapping;map.colorSpace=T.SRGBColorSpace;
 map.magFilter=T.LinearFilter;map.minFilter=T.LinearMipmapLinearFilter;map.generateMipmaps=true;map.anisotropy=8;map.needsUpdate=true;
 return new T.MeshStandardMaterial({map,roughness:.88});
}
