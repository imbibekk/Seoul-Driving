import * as T from 'three';
import {inflate} from './city-pack';
/** Undoes pipeline/pack_sky.ts: width, height, then the four RGBE planes as differences along each row. */
export function unpackSky(b:Uint8Array){
 const view=new DataView(b.buffer,b.byteOffset),width=view.getUint32(0,true),height=view.getUint32(4,true),rgbe=new Uint8Array(width*height*4);
 for(let c=0;c<4;c++)for(let y=0;y<height;y++){let v=0,at=8+(c*height+y)*width,to=y*width*4+c;for(let x=0;x<width;x++,to+=4)rgbe[to]=v=v+b[at++]&255;}
 return {width,height,rgbe};
}
/** The same half-float texture three's HDRLoader makes from the original file. */
export function skyTexture(b:Uint8Array):T.DataTexture{
 const {width,height,rgbe}=unpackSky(b),half=new Uint16Array(rgbe.length),one=T.DataUtils.toHalfFloat(1);
 for(let i=0;i<rgbe.length;i+=4){const scale=2**(rgbe[i+3]-128)/255;for(let k=0;k<3;k++)half[i+k]=T.DataUtils.toHalfFloat(Math.min(rgbe[i+k]*scale,65504));half[i+3]=one;}
 const t=new T.DataTexture(half,width,height,T.RGBAFormat,T.HalfFloatType);t.colorSpace=T.LinearSRGBColorSpace;t.minFilter=t.magFilter=T.LinearFilter;t.wrapS=t.wrapT=T.ClampToEdgeWrapping;t.anisotropy=1;t.generateMipmaps=false;t.flipY=true;t.needsUpdate=true;return t;
}
export async function loadSky(url:string):Promise<T.DataTexture>{const r=await fetch(url);if(!r.ok)throw Error(`${url}: ${r.status}`);return skyTexture(await inflate(new Uint8Array(await r.arrayBuffer())));}
