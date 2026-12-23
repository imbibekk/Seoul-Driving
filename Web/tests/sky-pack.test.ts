import test from 'node:test';import assert from 'node:assert/strict';
import {readFileSync} from 'node:fs';import {gunzipSync} from 'node:zlib';
import {HDRLoader} from 'three/examples/jsm/loaders/HDRLoader.js';
import {skyTexture} from '../src/sky-pack.ts';
test('the packed sky is the same picture as the original file',()=>{
 const raw=readFileSync('public/materials/sky.hdr'),loader=new HDRLoader(),want=loader.parse(raw.buffer.slice(raw.byteOffset,raw.byteOffset+raw.length) as ArrayBuffer) as unknown as {width:number;height:number;data:Uint16Array};
 const got=skyTexture(new Uint8Array(gunzipSync(readFileSync('public/materials/sky.bin'))));
 assert.equal(got.image.width,want.width);assert.equal(got.image.height,want.height);
 assert.ok(Buffer.from((got.image.data as unknown as Uint16Array).buffer).equals(Buffer.from(want.data.buffer,want.data.byteOffset,want.data.byteLength)));
});
