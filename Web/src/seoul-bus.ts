import * as T from 'three';
import {busRoofCover} from './bus-roof';
import {serviceSigns} from './bus-signs';
import type {BusService} from './traffic';
import {buildBusCab,busHeaderSurface} from './bus-cab';
import {carReflections} from './car-reflections';
import {busHead,busFaceMaterial,busDriver,busRiderMaterial} from './bus-heads';
import {BUS_FLOOR_Y,BUS_SILL_X} from './bus-road';
import {seatedRider} from './bus-passengers';
import {worldStyle} from './world-style';
import {RoundedBoxGeometry} from 'three/addons/geometries/RoundedBoxGeometry.js';
import {mergeGeometries} from 'three/addons/utils/BufferGeometryUtils.js';

// Vehicle-local metres, nose toward -Z. Length follows the game's collision envelope.
export function seoulBus(color:string,workingDoors=false,fleetNumber=0,separateWheels=false,service?:BusService) {
 const bus=new T.Group();
 bus.name='Seoul low-floor bus';
 const solid=new T.MeshStandardMaterial({vertexColors:true,roughness:.55,metalness:.18});
 const windows=new T.MeshPhysicalMaterial({vertexColors:true,color:'#263e48',roughness:.16,metalness:.06,envMapIntensity:.65,
  clearcoat:.45,transparent:true,opacity:.43,depthWrite:false,side:T.DoubleSide});
 const windshield=new T.MeshPhysicalMaterial({color:'#384e5a',vertexColors:true,roughness:.13,metalness:.08,clearcoat:.6,transparent:true,opacity:.47,depthWrite:false});
 if(workingDoors&&typeof document!=='undefined')bus.userData.updateReflection=carReflections(windows,windshield,.56);
 const lenses=new T.MeshStandardMaterial({vertexColors:true,roughness:.19,metalness:.25});
 lenses.onBeforeCompile=shader=>{
  shader.uniforms.busNight=worldStyle.night;
  shader.fragmentShader='uniform float busNight;\n'+shader.fragmentShader;
  shader.fragmentShader=shader.fragmentShader.replace('#include <emissivemap_fragment>',
   '#include <emissivemap_fragment>\n totalEmissiveRadiance+=vColor.rgb*(.10+busNight*2.6);');
 };
 // The same solid batch carries a per-vertex cabin-light weight. This
 // lets the floor, seats and vestibules receive ceiling light after dusk.
 let cabinWeight=0;
 solid.onBeforeCompile=shader=>{
  shader.uniforms.busNight=worldStyle.night;
  shader.vertexShader='attribute float cabinLight; varying float busCabinLight;\n'+shader.vertexShader;
  shader.vertexShader=shader.vertexShader.replace('#include <begin_vertex>','#include <begin_vertex>\n busCabinLight=cabinLight;');
  shader.fragmentShader='uniform float busNight; varying float busCabinLight;\n'+shader.fragmentShader;
  shader.fragmentShader=shader.fragmentShader.replace('#include <emissivemap_fragment>',
   '#include <emissivemap_fragment>\n totalEmissiveRadiance+=vColor.rgb*busCabinLight*busNight*vec3(.86,.91,.93);');
 };
 const groups=new Map<T.Material,T.BufferGeometry[]>();
 const rubber='#252b30', skirt=service?color:'#b9c1c3', alloy='#9ca3a7';
 function painted(geo:T.BufferGeometry,c:string,mat:T.Material){
  // The textured head meshes already share an indexed position/normal/UV layout.
  if(mat===busFaceMaterial||mat===busRiderMaterial)return geo;
  const g=geo.index?geo.toNonIndexed():geo;
  const n=g.getAttribute('position').count, rgb=new Float32Array(n*3),tint=new T.Color(c);
  for(let i=0;i<n;i++)tint.toArray(rgb,i*3);
  for(const name of Object.keys(g.attributes))if(!['position','normal'].includes(name))g.deleteAttribute(name);
  g.setAttribute('color',new T.BufferAttribute(rgb,3));
  if(mat===solid)g.setAttribute('cabinLight',new T.Float32BufferAttribute(new Float32Array(n).fill(cabinWeight),1));
  if(g!==geo)geo.dispose();return g;
 }
 function add(geo:T.BufferGeometry,c:string,mat:T.Material=solid){
  const g=painted(geo,c,mat),list=groups.get(mat)??[];list.push(g);groups.set(mat,list);
 }
 function box(x:number,y:number,z:number,w:number,h:number,d:number,c:string,round=0,mat=solid as T.Material){
  const g=round?new RoundedBoxGeometry(w,h,d,1,round):new T.BoxGeometry(w,h,d);
  add(g.translate(x,y,z),c,mat);
 }
 const bays=[[-4.73,-3.54],[-.72,.60]];
 const withoutDoors=(a:number,b:number)=>{
  const runs:number[][]=[];let start=a;
  for(const [lo,hi] of bays){if(hi<=start||lo>=b)continue;if(lo>start)runs.push([start,lo]);start=Math.max(start,hi);}
  if(start<b)runs.push([start,b]);return runs;
 };
 function coachwork(y:number,w:number,h:number,d:number,c:string,r:number){
  const nose=-4.71,back=d/2,skin=.085;
  box(-w/2+skin/2,y,(nose+back)/2,skin,h,back-nose,c,Math.min(r,.035));
  const sideRuns=withoutDoors(nose,back);
  for(const [a,b] of sideRuns)box(w/2-skin/2,y,(a+b)/2,skin,h,b-a,c,Math.min(r,.035));
  box(0,y,back-skin/2,w,h,skin,c,Math.min(r,.035));
 }
 const sill=1.51,header=2.66;
 coachwork((1.21+sill)/2,2.45,sill-1.21,10.06,color,.045);
 coachwork((header+2.945)/2,2.45,2.945-header,10.06,color,.045);
 coachwork(.76,1.88,.55,9.92,rubber,.09);
 for(const x of [-1.17,1.17]){
  const skirtRuns=[[-4.71,-3.515],[-2.165,2.325],[3.675,4.98]];
  for(const [a,b] of x>0?skirtRuns.flatMap(([a,b])=>withoutDoors(a,b)):skirtRuns){
   box(x,.831,(a+b)/2,.13,.765,b-a,color,.055);
   box(x,.47,(a+b)/2,.14,.12,b-a-.04,skirt,.025);
  }
  for(const z of [-2.84,3]){
   // Bodywork follows the tyre arch from the sill to the beltline.
   const arch=new T.Shape();arch.moveTo(-.675,.46);arch.lineTo(-.675,1.212);arch.lineTo(.675,1.212);arch.lineTo(.675,.46);
   arch.absarc(0,.52,.675,0,Math.PI,false);arch.closePath();
   const panel=new T.ExtrudeGeometry(arch,{depth:.034,bevelEnabled:false,curveSegments:12});
   add(panel.rotateY(Math.PI/2).translate(x>0?1.185:-1.219,0,z),color);
   if(separateWheels)continue;
   for(const [radius,depth,offset,c] of [[.52,.27,1.09,rubber],[.30,.06,1.23,alloy],[.17,.065,1.248,'#596269']] as const){
    const g=new T.CylinderGeometry(radius,radius,depth,24).rotateZ(Math.PI/2);
    add(g.translate(Math.sign(x)*offset,.52,z),c);
   }
   for(let i=0;i<8;i++){
    const a=i*Math.PI/4;
    add(new T.CylinderGeometry(.023,.023,.023,6).rotateZ(Math.PI/2).translate(Math.sign(x)*1.2715,.52+.21*Math.cos(a),z+.21*Math.sin(a)),'#555d61');
   }
  }
 }
 const paneBays=[...bays,[-3.48,-2.15],[-2.09,-.78],[.66,1.95],[2.01,3.32],[3.38,4.76]].sort((a,b)=>a[0]-b[0]);
 for(const side of [-1,1]){
  const x=side*1.224;
  let last=-4.77;
  for(const [a,b] of paneBays){
   // A solid mullion separates the apertures. Keep the ceramic edge on
   // the pane itself thin enough to see the seat rows as the bus passes.
   box(x,(sill+header)/2,(last+a)/2,.078,header-sill,a-last,rubber);
   last=b;
   if(side===1&&bays.some(door=>door[0]===a))continue;
   const z=(a+b)/2,len=b-a;
   add(new T.PlaneGeometry(len-.028,header-sill-.034).rotateY(side*Math.PI/2).translate(x,(sill+header)/2,z),'#ffffff',windows);
   for(const y of [sill+.012,header-.012])box(x,y,z,.068,.024,len,rubber);
   for(const end of [a+.009,b-.009])box(x,(sill+header)/2,end,.066,header-sill,.018,rubber);
   box(x,2.34,z,.048,.029,len,rubber);
   box(x-side*.032,2.34,z,.018,.013,len,'#98a09f');
   box(x-side*.059,sill+.025,z,.075,.054,len,'#657273',.012);
  }
  box(x,(sill+header)/2,(last+5.00)/2,.085,header-sill,5.00-last,color);
 }
 // Long sight line through the windshield. The aisle stays clear through
 // both vestibules and rises to the rear seats over the engine.
 cabinWeight=.62;
 box(0,BUS_FLOOR_Y-.035,.02,2.30,.07,9.68,'#565c5d');
 box(0,.56,2.68,2.28,.42,4.05,'#50575a');
 // Intermediate tread rises from the low aisle onto the rear engine deck.
 box(0,.455,.54,1.25,.21,.23,'#50575a');
 box(0,2.74,.04,2.30,.14,9.47,'#aaaead');
 const pattern=fleetNumber+(color==='#3faa48'?7:color==='#d23b2e'?13:0);
 for(const side of [-1,1]){
  box(side*.70,2.661,.72,.062,.012,7.54,'#bac4ba',0,lenses);
  box(side*.58,2.65,.24,.043,.038,8.38,'#94958a');
  for(const [row,z] of [-2.65,-1.68,1.20,1.97,2.70,3.58,4.41].entries()){
   const base=z>.6?.77:BUS_FLOOR_Y,x=side*.80;
   const trim=z<0&&side<0?'#c08552':z===1.20&&side>0?'#985b6e':'#405e79';
   box(x,base+.40,z,.49,.10,.41,trim,.044);
   box(x,base+.64,z+.16,.48,.47,.095,trim,.045);
   box(x,base+.18,z+.04,.082,.34,.10,'#717777');
   const loop=new T.TorusGeometry(.083,.012,5,14).scale(1.35,1,1).translate(x,base+.875,z+.16);
   add(loop,'#a2aaad');
   const seat=row*2+Number(side>0),seed=(pattern*17+seat*11+Math.floor(seat/3)*7)%97;
   if(seed%5<2)seatedRider(add,x,base,z,seed);

  }
  for(const z of [-3.12,-1.22,1.52,3.96]){
   const floor=z>.6?.77:BUS_FLOOR_Y;
   box(side*.50,(2.64+floor)/2,z,.034,2.64-floor,.034,'#a7aaa0');
   box(side*.50,1.56,z-.026,.052,.094,.031,'#bc4941',.014);
  }
  for(const z of [-2.96,-1.94,-.65,.27,1.66,2.54,3.39]){
   box(side*.58,2.56,z,.024,.15,.030,'#89928b');
   add(new T.TorusGeometry(.058,.011,5,12).rotateY(.32*side).translate(side*.58,2.44,z),'#aab0a5');
  }
 }
 cabinWeight=0;
 // Front boarding reader beside the cab, facing the entry from the curb.
 box(.10,BUS_FLOOR_Y+.46,-4.39,.044,.94,.045,'#565557');
 box(.10,BUS_FLOOR_Y+1.07,-4.39,.118,.262,.198,'#303942',.034);
 box(.164,BUS_FLOOR_Y+1.125,-4.39,.013,.073,.138,'#80bfbe',.005,lenses);
 box(.165,BUS_FLOOR_Y+1.026,-4.39,.012,.088,.133,'#4f6878',.009);
 if(workingDoors&&typeof document!=='undefined'){
  const canvas=document.createElement('canvas');canvas.width=128;canvas.height=64;
  const ctx=canvas.getContext('2d')!,map=new T.CanvasTexture(canvas);map.colorSpace=T.SRGBColorSpace;
  const display=new T.Mesh(new T.PlaneGeometry(.138,.073),new T.MeshBasicMaterial({map}));
  display.position.set(.172,BUS_FLOOR_Y+1.125,-4.39);display.rotation.y=Math.PI/2;display.name='Bus fare reader';bus.add(display);
  let paid:boolean|undefined;
  bus.userData.readerAccepted=(accepted:boolean)=>{
   if(accepted===paid)return;paid=accepted;
   ctx.fillStyle=paid?'#165a43':'#173b50';ctx.fillRect(0,0,128,64);
   ctx.textAlign='center';ctx.font='bold 25px sans-serif';ctx.fillStyle='#ecf4ed';ctx.fillText(paid?'승차':'교통카드',64,34);
   ctx.fillStyle=paid?'#74df92':'#83c5d1';ctx.fillRect(10,45,108,5);map.needsUpdate=true;
  };
  bus.userData.readerAccepted(false);
 }
 const leaves:{pivot:T.Group;hinge:number;side:number;sliding:boolean}[]=[];
 const doorFrame=workingDoors?new T.MeshStandardMaterial({color:rubber,roughness:.66}):undefined;
 const doorGlass=workingDoors?new T.MeshPhysicalMaterial({side:T.DoubleSide,color:'#90adb2',roughness:.17,metalness:.12,transparent:true,opacity:.35,depthWrite:false}):undefined;
 for(const [a,b] of bays){
  if(workingDoors){
   const mid=(a+b)/2,w=(b-a)/2;
   // Opposite glazing and the forward seat or driver partition are visible
   // behind the yellow stanchions under the ceiling lights.
   cabinWeight=.66;
   box(-1.11,.99,mid,.05,1.01,b-a,'#647372');
   box(-1.085,1.515,mid,.045,.055,b-a,'#788186');
   box(0,2.67,mid,2.32,.14,b-a,'#c6cac0');
   box(.36,2.594,mid,.09,.018,b-a-.16,'#f3edcd');
   box(-.15,(2.57+BUS_FLOOR_Y)/2,mid+w-.09,.037,2.57-BUS_FLOOR_Y,.037,'#d9b246');
   box(-.51,2.48,mid+w-.09,.74,.036,.036,'#d9b246');
   cabinWeight=0;
   box(1.11,2.75,mid,.22,.37,b-a,color,.025);
   box(0,BUS_FLOOR_Y-.0325,mid,2.51,.065,b-a,'#777d7c');
   box(BUS_SILL_X,BUS_FLOOR_Y-.004,mid,.031,.012,b-a,'#cdb452');
   for(const side of [-1,1]){
    box(a< -1?.62:.76,1.41,mid+side*(w-.16),.035,1.86,.035,'#c9ad60');
    const hinge=mid+side*w,pivot=new T.Group();pivot.position.set(1.243,0,hinge);
    const parts=[
     new T.BoxGeometry(.055,.12,w-.01).translate(0,2.48,-side*w/2),
     new T.BoxGeometry(.055,.68-BUS_FLOOR_Y,w-.01).translate(0,(.68+BUS_FLOOR_Y)/2,-side*w/2),
     new T.BoxGeometry(.055,.035,w-.01).translate(0,1.28,-side*w/2),
     ...[.028,w-.028].map(z=>new T.BoxGeometry(.055,1.82,.046).translate(0,1.55,-side*z))
    ];
    const door=new T.Mesh(mergeGeometries(parts),doorFrame);parts.forEach(p=>p.dispose());
    door.castShadow=door.receiveShadow=true;
    const pane=new T.Mesh(new T.PlaneGeometry(w-.065,1.80).rotateY(Math.PI/2),doorGlass);
    pane.position.set(0,1.55,-side*w/2);
    pivot.name=a< -1?'Bus front door':'Bus centre door';pivot.add(door,pane);bus.add(pivot);
    leaves.push({pivot,hinge,side,sliding:a> -1});
   }
  }else{
   const w=(b-a)/2;
   for(const fraction of [.25,.75]){
    const z=a+(b-a)*fraction;
    add(new T.PlaneGeometry(w-.05,1.83).rotateY(Math.PI/2).translate(1.245,1.55,z),'#ffffff',windows);
    box(1.245,(.68+BUS_FLOOR_Y)/2,z,.048,.68-BUS_FLOOR_Y,w,rubber);
    for(const y of [1.28,2.52])box(1.245,y,z,.048,y===1.28?.037:.14,w,rubber);
    for(const end of [z-w/2+.014,z+w/2-.014])box(1.245,1.55,end,.048,1.92,.028,rubber);
   }
   box(1.245,BUS_FLOOR_Y-.033,(a+b)/2,.078,.065,b-a,'#c9ac58');
  }
 }
 let driverHead:T.Mesh|undefined,driverTurn:T.Mesh|undefined;
 if(workingDoors)bus.userData.setDoors=(amount:number)=>{
  const t=T.MathUtils.clamp(amount,0,1),open=t*t*(3-2*t);
  if(driverHead)driverHead.rotation.y=-.48*open;if(driverTurn)driverTurn.rotation.y=-.2*open;
  for(const {pivot,hinge,side,sliding} of leaves){
   if(sliding){pivot.position.x=1.243+.092*Math.min(1,open*5);pivot.position.z=hinge+side*.67*Math.max(0,(open-.2)/.8);}
   else pivot.rotation.y=side*open*1.45;
  }
 };
 // Glazing rubber, the waist moulding and side indicators break up the flank.
 for(const side of [-1,1]){
  const runs=side>0?[[-3.54,-.72],[.6,4.81]]:[[-4.81,4.81]];
  for(const [a,b] of runs)box(side*1.231,sill-.06,(a+b)/2,.018,.036,b-a,rubber);
  for(const z of [-3.65,1.88,4.50])box(side*1.239,1.14,z,.021,.052,.14,'#db9b41');
 }
 const headParts:T.BufferGeometry[]=[];
 const neck=new T.Vector3(-.57,1.803,-4.042);
 const whole=busDriver();
 if(whole)whole.scale(.93,.93,.93).translate(-.57,1.235,-4.05);
 const detailed=whole?undefined:busHead((fleetNumber%2)*3);
 if(whole&&!workingDoors)add(whole,'#ffffff',busRiderMaterial);
 if(detailed){
  if(workingDoors)headParts.push(painted(detailed,'#ffffff',busFaceMaterial));
  else add(detailed.translate(...neck.toArray()),'#ffffff',busFaceMaterial);
 }
 buildBusCab(add,color,windshield,lenses,detailed||whole?null:workingDoors?(geo,c)=>{
  headParts.push(painted(geo.translate(-neck.x,-neck.y,-neck.z),c,solid));
 }:add,!whole);
 if(whole&&workingDoors){
  // The driver looks over as people get on.
  const mesh=new T.Mesh(whole.translate(.57,0,4.05),busRiderMaterial);mesh.name='Bus driver';mesh.position.set(-.57,0,-4.05);mesh.castShadow=mesh.receiveShadow=true;bus.add(mesh);driverTurn=mesh;
 }
 if(headParts.length){
  const head=new T.Mesh(mergeGeometries(headParts),detailed?busFaceMaterial:solid);headParts.forEach(g=>g.dispose());
  head.name='Bus driver head';head.position.copy(neck);head.castShadow=head.receiveShadow=true;bus.add(head);
  driverHead=head;
 }
 box(0,2.975,.105,2.40,.16,9.63,color,.07);
 add(busRoofCover(),color);
 box(0,3.115,1.76,1.74,.28,3.75,'#d6d9d6',.12);
 for(let i=0;i<14;i++)box(0,3.258,.28+i*.20,1.19,.012,.047,'#626f75');
 for(const side of [-1,1]){
  box(side*.984,3.14,-2.16,.012,.034,2.75,'#335977');
  for(let i=0;i<14;i++)box(side*.862,3.13,.30+i*.16,.020,.080,.036,'#73818a');
  for(const z of [3.96,4.52]){
   box(side*1.237,1.18,z,.014,.49,.43,'#364a56');
   for(let i=0;i<7;i++)box(side*1.249,.983+i*.065,z,.016,.024,.39,color);
  }
 }
 // High rear window, removable engine hatch, louvres and a separate bumper.
 const rearSill=1.84,rearTop=2.66;
 box(0,(sill+rearSill)/2,4.985,2.43,rearSill-sill,.085,color);
 for(const x of [-1.11,1.11])box(x,(rearSill+rearTop)/2,4.985,.23,rearTop-rearSill,.085,color);
 for(const y of [rearSill+.018,rearTop-.018])box(0,y,5.026,2.04,.036,.044,rubber);
 for(const x of [-1.006,1.006])box(x,2.25,5.026,.031,.82,.044,rubber);
 add(new T.PlaneGeometry(1.99,.79).translate(0,2.25,5.037),'#ffffff',windows);
 box(0,1.30,5.036,1.88,.75,.027,'#384a51',.035);
 box(0,1.30,5.055,1.84,.713,.023,color,.028);
 for(let i=0;i<6;i++)box(.52,1.13+i*.064,5.071,.68,.026,.018,'#303d43',.009);
 box(-.27,1.58,5.075,.17,.028,.023,'#58626a');
 box(0,.73,5.014,2.29,.55,.092,color,.055);
 box(0,.47,5.03,2.29,.14,.11,'#43494c',.045);
 for(const x of [-.93,.93]){
  box(x,.88,5.065,.35,.32,.037,rubber,.035);
  box(x,.823,5.087,.30,.115,.024,'#9e2722',.022,lenses);
  box(x,1.005,5.084,.27,.054,.021,'#da9741',.011);
 }
 box(0,.68,5.074,.47,.20,.03,'#e0ad42',.009);
 for(const x of [-1.29,1.29]){
  box(x,2.47,-4.68,.24,.07,.08,rubber);
  box(x*1.06,2.30,-4.68,.10,.30,.18,rubber,.04);
 }
 for(const [mat,list] of groups){
  const mesh=new T.Mesh(mergeGeometries(list),mat);
  mesh.castShadow=mat!==windshield&&mat!==windows;mesh.receiveShadow=true;bus.add(mesh);list.forEach(g=>g.dispose());
 }
 if(typeof document!=='undefined'){
  if(service)bus.add(serviceSigns(service));
  else {
  const board=document.createElement('canvas');board.width=512;board.height=80;
  const ctx=board.getContext('2d')!,service=color==='#3faa48'?'지선':color==='#d23b2e'?'광역':'간선';
  ctx.fillStyle='#0c1317';ctx.fillRect(0,0,512,80);ctx.fillStyle='#ffb13e';ctx.textAlign='center';
  ctx.font='bold 54px sans-serif';ctx.fillText(workingDoors?'광화문 경유':'서울 '+service+'버스',256,61);
  // Dark matrix between diodes merges into a continuous word in the distance.
  ctx.fillStyle='rgba(11,16,17,.58)';
  for(let x=0;x<512;x+=4)ctx.fillRect(x,0,1,80);
  for(let y=0;y<80;y+=4)ctx.fillRect(0,y,512,1);
  const map=new T.CanvasTexture(board);map.colorSpace=T.SRGBColorSpace;
  const front=busHeaderSurface(),frontSign=front.toNonIndexed();front.dispose();
  const rear=new T.PlaneGeometry(1.01,.22).translate(0,2.59,5.08);
  const side=new T.PlaneGeometry(.95,.19).rotateY(Math.PI/2).translate(1.265,2.22,-2.80);
  const signs=[frontSign,rear.toNonIndexed(),side.toNonIndexed()];rear.dispose();side.dispose();
  bus.add(new T.Mesh(mergeGeometries(signs),new T.MeshBasicMaterial({map})));signs.forEach(g=>g.dispose());
  }
  const plate=document.createElement('canvas');plate.width=256;plate.height=112;
  const pc=plate.getContext('2d')!;pc.fillStyle='#e7b23c';pc.fillRect(0,0,256,112);
  pc.textAlign='center';pc.fillStyle='#252a26';pc.font='bold 37px sans-serif';pc.fillText('서울 74',128,38);
  pc.font='bold 64px sans-serif';pc.fillText('사 '+(5100+fleetNumber),128,99);
  const plateMap=new T.CanvasTexture(plate);plateMap.colorSpace=T.SRGBColorSpace;
  const f=new T.PlaneGeometry(.45,.19).rotateY(Math.PI).translate(0,.68,-5.123);
  const r=new T.PlaneGeometry(.45,.19).translate(0,.68,5.092);
  bus.add(new T.Mesh(mergeGeometries([f,r]),new T.MeshStandardMaterial({map:plateMap,roughness:.62})));f.dispose();r.dispose();
 }
 if(workingDoors&&separateWheels){
  const coach=new T.Group();coach.name='Sprung bus body';coach.matrixAutoUpdate=false;
  coach.add(...bus.children.slice());bus.add(coach);bus.userData.coach=coach;
 }
 return bus;
}
