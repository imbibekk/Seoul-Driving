import {test} from 'node:test';
import assert from 'node:assert/strict';
import * as T from 'three';
import {routeReflection} from '../src/car-reflections';

test('adjacent street panoramas meet at the same sample, and leave the rest of Seoul in its own lighting',()=>{
 const out=new T.Vector3(),at=(x:number,z:number,day=1)=>routeReflection(x,z,day,out).clone();
 assert.deepEqual(at(22,475).toArray(),[0,0,1]);
 assert.ok(Math.abs(at(23,418.5).y-.5)<.00001);
 const south=at(24,362.01),north=at(24,361.99);
 assert.ok(Math.abs((south.x+south.y)-(north.x+north.y))<.001);
 assert.deepEqual(at(11,-70).toArray(),[3,1,1]);
 assert.equal(at(11,-145).z,0);assert.equal(at(100,230).z,0);
 assert.equal(at(15,230,0).z,0);
});
