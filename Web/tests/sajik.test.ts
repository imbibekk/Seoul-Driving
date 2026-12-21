import {test} from 'node:test';
import assert from 'node:assert/strict';
import {appendSajikRoad,onSajikRoad,palaceStopCentre,sajikStopZ,sajikSurface} from '../src/sajik-junction';
import {terracePoint,terraceRails,terraceRise,terraceVehicleBarrier,woldaeLength,woldaeWidth} from '../src/woldae';
import {blocked} from '../src/simulation';

test('the Sajik-ro surface is draped, faces upward, and ends at the forecourt',()=>{
 const out={asphalt:[] as number[],white:[] as number[],yellow:[] as number[],blue:[] as number[]};
 const terrain=(x:number,z:number)=>.03*x+.01*z;
 appendSajikRoad(out,terrain);
 for(const [buffer,lift] of [[out.asphalt,sajikSurface],[out.white,.247],[out.yellow,.247]] as const){
  assert.ok(buffer.length>0);
  for(let i=0;i<buffer.length;i+=9){
   const [x,y,z,bx,,bz,cx,,cz]=buffer.slice(i,i+9);
   assert.ok(Math.abs(y-terrain(x,z)-lift)<1e-7);
   assert.ok((bz-z)*(cx-x)-(bx-x)*(cz-z)>0);
  }
 }
 assert.ok(onSajikRoad(18,palaceStopCentre));assert.ok(onSajikRoad(-17,-130));assert.ok(!onSajikRoad(-17,-154));
 assert.ok(palaceStopCentre-2.65>sajikStopZ(18));
});

test('walkers can climb the four treads and reach the gate along the seven-metre royal path',()=>{
 const height=(u:number,s:number)=>{const p=terracePoint(u,s);return terraceRise(p.x,p.z);};
 assert.equal(height(0,woldaeLength+.2),0);
 for(const [i,rise] of [.175,.35,.525,.7].entries())assert.ok(Math.abs(height(5,woldaeLength-.2-.45*i)-rise)<1e-8);
 assert.ok(Math.abs(height(0,20)-height(4,20)-.07)<1e-8);
 assert.equal(height(woldaeWidth/2+.01,20),0);
 assert.ok(blocked(terracePoint(0,25),1.7,[terraceVehicleBarrier]));
 assert.ok(blocked(terracePoint(woldaeWidth/2-.35,19),.45,terraceRails));
 for(let s=0;s<51;s+=.5)assert.ok(!blocked(terracePoint(0,s),.5,terraceRails));
});
