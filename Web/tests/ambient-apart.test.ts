import test from 'node:test';
import assert from 'node:assert/strict';
import {BridgeDecks} from '../src/bridges.ts';
test('a car up a steep street is on the same level as the player; one on a flyover or in a bore is not',()=>{
 const slope=(x:number,z:number)=>x*.35,b=new BridgeDecks(slope),road={id:1,name:'',kind:'primary',width:10,points:[[0,0],[40,0]],bridge:false,layer:0} as any,me={x:0,z:0};
 assert.equal(b.apart({x:12,z:0},road,0,undefined,me),false);
 assert.equal(b.apart({x:12,z:0},road,-6,undefined,me),true); // The player is in a tunnel below.
 assert.equal(b.apart({x:12,z:0},road,0,-7,me),true); // The other car is.
});
test('a car that touches the tail does not hold the player; one ahead does',async()=>{
 const {inTheWay}=await import('../src/traffic.ts');const me={x:0,z:0,yaw:0,speed:5},behind={x:0,z:3,radius:1},ahead={x:0,z:-3,radius:1};
 assert.deepEqual(inTheWay(me,[behind,ahead]),[ahead]);assert.deepEqual(inTheWay({...me,speed:-2},[behind,ahead]),[behind]);
});
