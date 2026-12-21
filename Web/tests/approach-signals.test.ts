import test from 'node:test';
import assert from 'node:assert/strict';
import {readFileSync} from 'node:fs';
import {Color,Matrix4,Raycaster,Vector3} from 'three';
import {ApproachSignals,signalMasts} from '../src/approach-signals';
import {RoadIndex,projectToRoad} from '../src/road-index';
import {signalState} from '../src/traffic';
import {jongnoStops,jongnoCrossings,overlapsJongno} from '../src/jongno-junction';
import {sajikCrossingEnds,onSajikRoad} from '../src/sajik-junction';
import {worldColliders} from '../src/world';
import {blocked,distanceSegment} from '../src/simulation';

const data=JSON.parse(readFileSync(new URL('../public/data/gwanghwamun.json',import.meta.url),'utf8'));
const index=new RoadIndex(data.roads,12,148,470),obstacles=worldColliders(data);
const masts=signalMasts(index,obstacles),signals=new ApproachSignals(masts,()=>0);

test('all seven approaches have a mast outside roads, crossings and building footprints',()=>{
 assert.equal(masts.length,7);
 for(const {support:p,centre,spread} of masts){
  assert.ok(Math.hypot(p.x-centre.x,p.z-centre.z)+spread+.75<=18.01);
  assert.ok(!overlapsJongno(p.x,p.z,.42)&&!onSajikRoad(p.x,p.z,.42)&&!blocked(p,.48,obstacles));
  for(const s of index.near(p.x,p.z))assert.ok(projectToRoad(p.x,p.z,s).distance>s.road.width/2+.55);
  for(const c of [...jongnoCrossings,...sajikCrossingEnds]){
   const clearance='depth' in c?Number(c.depth)/2+.55:8;
   assert.ok(distanceSegment(p,{x:c.a[0],z:c.a[1]},{x:c.b[0],z:c.b[1]})>=clearance);
  }
 }
 for(const [i,s] of jongnoStops.entries()){
  const {centre,spread}=masts[i];
  assert.ok(((s.dx?centre.x:centre.z)-s.exit)*(s.dx||s.dz)>=0);
  assert.ok(spread>2);
  for(const offset of [-spread,spread]){
   const right=masts[i].right;
   assert.ok(overlapsJongno(centre.x+offset*right.x,centre.z+offset*right.z));
  }
 }
});

test('the first surface seen from approaching lane height is the lens, and the back is opaque',()=>{
 signals.group.updateMatrixWorld(true);
 const ray=new Raycaster(),matrix=new Matrix4(),point=new Vector3();
 let i=0;
 for(const {right,spread} of masts){
  const normal=new Vector3(-right.z,0,right.x);
  for(let head=0;head<(spread?2:1);head++){
   for(let aspect=0;aspect<3;aspect++,i++){
    signals.bulbs.getMatrixAt(i,matrix);point.set(.027,.013,0).applyMatrix4(matrix);
    for(const side of [1,-1]){
     const eye=point.clone().addScaledVector(normal,side*28);eye.y=1.65;
     ray.set(eye,point.clone().sub(eye).normalize());
     const first=ray.intersectObjects(signals.group.children,false)[0];
     assert.ok(first,'missing housing '+i);
     if(side===1)assert.equal(first.instanceId,i,'approach lens '+i);
     else assert.notEqual(first.object,signals.bulbs,'rear lens '+i);
    }
   }
  }
 }
 assert.equal(i,33);
});

test('every head follows its own controller through green, amber and red, with stable buffers between changes',()=>{
 const rgb=new Color();
 for(let t=0;t<156;t+=.5){
  const clock={light:(phase:number,signal:string)=>signalState(signal==='sajik'?t*.87:t,phase,signal)};
  signals.update(clock);
  let i=0;
  for(const m of masts){
   for(let head=0;head<(m.spread?2:1);head++){
    for(const aspect of ['red','amber','green'] as const){
     signals.bulbs.getColorAt(i++,rgb);
     assert.equal(Math.max(rgb.r,rgb.g,rgb.b)>.5,clock.light(m.phase,m.signal)===aspect);
    }
   }
  }
  const version=signals.bulbs.instanceColor!.version;signals.update(clock);
  assert.equal(signals.bulbs.instanceColor!.version,version);
 }
});
