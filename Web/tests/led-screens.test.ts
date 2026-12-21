import {test} from 'node:test';
import assert from 'node:assert/strict';
import {ledWall,inLedArea} from '../src/architecture';
const ring=(x:number,z:number)=>[[x,z],[x+30,z],[x+30,z+15],[x,z+15]];
test('LED screens go on the longest wall of tall commercial blocks in Gangnam, Myeongdong, COEX and Hongdae only',()=>{
 const lengths=[30,15,30,15],gangnam={type:'commercial',ring:ring(4400,8400)};
 assert.ok(inLedArea(gangnam));assert.ok(ledWall(gangnam,40,lengths,0,1));assert.ok(!ledWall(gangnam,40,lengths,1,1),'short wall');
 assert.ok(!ledWall(gangnam,12,lengths,0,1),'too low');assert.ok(!ledWall({type:'apartments',ring:ring(4400,8400)},40,lengths,0,1),'homes');
 assert.ok(!ledWall({type:'commercial',ring:ring(-6000,1500)},40,lengths,0,1),'outside the screen districts');
});
