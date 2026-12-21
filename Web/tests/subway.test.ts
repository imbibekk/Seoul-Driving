import {test} from 'node:test';
import assert from 'node:assert/strict';
import {readFileSync} from 'node:fs';
import {neighbours,placement,normStation} from '../src/subway-live';
const net=JSON.parse(readFileSync(new URL('../public/data/seoul-subway.json',import.meta.url),'utf8'));
test('subway network: Lines 1-9 with stations, station-to-station track and above-ground viaducts',()=>{
 for(const ref of ['1','2','3','4','5','6','7','8','9']){const L=net.lines[ref];assert.ok(Object.keys(L.stations).length>20,`line ${ref} stations`);assert.ok(Object.keys(L.links).length>30,`line ${ref} links`);}
 const L2=net.lines['2'];for(const s of ['강남','잠실','홍대입구','시청','신도림','뚝섬유원지'].slice(0,5))assert.ok(L2.stations[s],s);
 assert.ok(net.lines['7'].stations['뚝섬유원지'],'renamed station keeps the live feed name');
 // Line 2 crosses the Han on 잠실철교 and runs on viaduct through 성수: those links are elevated, 강남-역삼 is in tunnel.
 assert.ok(L2.links['강변|잠실나루'].some((p:number[])=>p[2]===2&&p[3]>=8),'잠실철교 is a bridge');
 assert.ok(L2.links['강남|역삼'].every((p:number[])=>p[2]===1),'강남-역삼 underground');
 assert.ok(net.tracks.some((t:{kind:number})=>t.kind===2)&&net.tracks.every((t:{kind:number})=>t.kind!==1),'only above-ground track is drawn');
});
test('live positions: direction from terminal and inner/outer circle, status to place on the right link',()=>{
 const L2=net.lines['2'];
 assert.equal(normStation('성수종착'),'성수');assert.equal(normStation('대림(구로구청)'),'대림');
 // Outer circle (외선, updnLine 1) runs 시청 -> 충정로; inner (내선, 0) runs 시청 -> 을지로입구.
 assert.deepEqual(neighbours(L2,'2','시청','성수','1'),{prev:'을지로입구',next:'충정로'});
 assert.deepEqual(neighbours(L2,'2','시청','성수','0'),{prev:'충정로',next:'을지로입구'});
 const L3=net.lines['3'],toOgeum=neighbours(L3,'3','교대','오금','1'),toDaehwa=neighbours(L3,'3','교대','대화','0');
 assert.ok(toOgeum.next&&toOgeum.next===toDaehwa.prev,'opposite directions mirror each other');
 assert.deepEqual(placement('1','A','B','C'),{from:'A',to:'B',f:1});assert.deepEqual(placement('2','A','B','C'),{from:'B',to:'C',f:.12});
 assert.deepEqual(placement('0','A','B','C'),{from:'A',to:'B',f:.8});assert.equal(placement('1',undefined,'B',undefined),undefined);
});
