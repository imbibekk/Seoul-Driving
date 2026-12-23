// Packs the sky photograph without losing a bit: each colour plane as differences along the row, then gzip. Usage: node --import tsx pipeline/pack_sky.ts
import {readFileSync,writeFileSync} from 'node:fs';
import {gzipSync,gunzipSync} from 'node:zlib';
import {unpackSky} from '../src/sky-pack.ts';
const file=readFileSync('public/materials/sky.hdr');
let p=file.indexOf('\n\n')+2;const end=file.indexOf('\n',p),size=/-Y (\d+) \+X (\d+)/.exec(file.toString('latin1',p,end))!,height=+size[1],width=+size[2];p=end+1;
const out=Buffer.alloc(8+width*height*4),pixels=Buffer.alloc(width*height*4);out.writeUInt32LE(width,0);out.writeUInt32LE(height,4);
for(let y=0;y<height;y++){
 if(file[p]!==2||file[p+1]!==2)throw Error('Expected a run-length encoded row');p+=4;
 for(let c=0;c<4;c++){let before=0;
  for(let x=0;x<width;){let n=file[p++];const run=n>128;if(run)n-=128;
   for(let k=0;k<n;k++,x++){const v=run?file[p]:file[p+k];out[8+(c*height+y)*width+x]=(v-before)&255;before=v;pixels[(y*width+x)*4+c]=v;}
   p+=run?1:n;}
 }
}
if(p!==file.length)throw Error('Unread bytes in sky.hdr');
const packed=gzipSync(out,{level:9}),back=unpackSky(new Uint8Array(gunzipSync(packed)));
if(back.width!==width||back.height!==height||!pixels.equals(Buffer.from(back.rgbe)))throw Error('The packed sky differs from its source');
writeFileSync('public/materials/sky.bin',packed);console.log(`${file.length} -> ${packed.length} bytes, every pixel equal`);
