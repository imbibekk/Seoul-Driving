import type {Trip} from './pilot';
/**
 * Compact route files. "SDT1", u32 header length, JSON header, then one column per field: whole thousandths, coded as varints of the
 * change from the previous change (positions, distance) or from the previous value (the rest). Unpacking returns the same numbers (a negative zero becomes zero).
 */
const DOUBLE=[true,true,true,false,true,false];
export function packTrip(trip:Trip):Uint8Array{
 const {points,...rest}=trip,out:number[]=[],width=points[0].length;
 const put=(v:number)=>{let u=v<0?-v*2-1:v*2;while(u>=128){out.push(u%128+128);u=Math.floor(u/128);}out.push(u);};
 for(let c=0;c<width;c++){let last=0,step=0;for(const p of points){if(p.length!==width)throw Error('Uneven route points');const k=Math.round(p[c]*1000);if(k/1000!==p[c])throw Error('Route value finer than a millimetre: '+p[c]);const d=k-last;put(DOUBLE[c]?d-step:d);step=d;last=k;}}
 const head=new TextEncoder().encode(JSON.stringify({v:1,rows:points.length,width,trip:rest})),bytes=new Uint8Array(8+head.length+out.length);
 bytes.set([83,68,84,49]);new DataView(bytes.buffer).setUint32(4,head.length,true);bytes.set(head,8);bytes.set(out,8+head.length);return bytes;
}
export function unpackTrip(bytes:Uint8Array):Trip{
 if(bytes[0]!==83||bytes[1]!==68||bytes[2]!==84||bytes[3]!==49)throw Error('Not a route file');
 const n=new DataView(bytes.buffer,bytes.byteOffset).getUint32(4,true),{v,rows,width,trip}=JSON.parse(new TextDecoder().decode(bytes.subarray(8,8+n)));if(v!==1)throw Error('Unknown route version '+v);
 let at=8+n;const get=()=>{let u=0,m=1,b;do{b=bytes[at++];if(b===undefined)throw Error('Route file is cut short');u+=(b&127)*m;m*=128;}while(b>127);return u%2?-(u+1)/2:u/2;};
 const points:number[][]=Array.from({length:rows},()=>new Array(width));
 for(let c=0;c<width;c++){let last=0,step=0;for(let i=0;i<rows;i++){step=DOUBLE[c]?step+get():get();last+=step;points[i][c]=last/1000;}}
 return {...trip,points};
}
