import * as T from 'three';
import {worldStyle} from './world-style';
import {busHead,busFaceMaterial,loadBusHeads} from './bus-heads';
import {sedanNose,frontDepth,fitSedanFront} from './sedan-front';
import {sedanAxles,vehicleWheel,wheelMaterial} from './vehicle-wheels';
import {mergeGeometries} from 'three/addons/utils/BufferGeometryUtils.js';

type Point = [number, number, number];
const axles = [sedanAxles.front,sedanAxles.rear];
const rubber = () => new T.MeshStandardMaterial({color: '#181b20', roughness: .84});

// Cross sections run from the nose towards the boot. Independent end caps keep the
// bumper face from pulling the side-panel normals round a ninety-degree corner.
function skin(rings: Point[][], caps: 'none'|'both' = 'none') {
  const size = rings[0].length;
  const points = rings.flat();
  const indices: number[] = [];
  for (let row = 1; row < rings.length; row++) {
    for (let j = 0; j < size - 1; j++) {
      const a = (row - 1) * size + j;
      indices.push(a, a + 1, a + size, a + 1, a + size + 1, a + size);
    }
  }
  if (caps !== 'none') {
    for (const row of [0,rings.length-1]) {
      const start = points.length;
      const ring = rings[row].slice(0, -1);
      // Bumpers have a crowned top and a tucked lower lip. Use a centre fan.
      const mid = ring.reduce((v,p) => v.add(new T.Vector3(...p)), new T.Vector3()).divideScalar(ring.length);
      points.push(mid.toArray() as Point, ...ring);
      for (let j = 0; j < ring.length; j++) {
        const a = start + 1 + j, b = start + 1 + (j + 1) % ring.length;
        if (row === 0) indices.push(start, b, a);
        else indices.push(start, a, b);
      }
    }
  }
  const geometry = new T.BufferGeometry();
  geometry.setAttribute('position', new T.Float32BufferAttribute(points.flat(), 3));
  geometry.setIndex(indices);
  geometry.computeVertexNormals();
  return geometry;
}

// Rear bumper and boot bow outward between the shoulders. The changing depth
// creates a lip above the plate and a return under the boot lid.
const rearProfile=[
  [.22,-.105],[.32,-.068],[.39,-.010],[.44,.016],[.52,-.015],
  [.59,.021],[.67,.031],[.71,.008],[.73,-.012],[.77,.004],
  [.91,.008],[1.02,.024],[1.055,.014],[1.096,-.012],
];
function rearDepth(x:number,y:number){
  let i=1;
  while(i<rearProfile.length-1 && rearProfile[i][0]<y)i++;
  const [lo,a]=rearProfile[i-1],[hi,b]=rearProfile[i];
  const delta=T.MathUtils.lerp(a,b,T.MathUtils.clamp((y-lo)/(hi-lo),0,1));
  return 2.30-.16*(x/.834)**2+delta*Math.max(0,1-(x/.835)**4);
}
function rearFace(ring:Point[]) {
  const edge=ring.slice(2,10);
  const rows = edge.slice(0,-1).flatMap(([x,low],i)=>{
    const [xx,high]=edge[i+1];
    const ys=[low,...rearProfile.map(p=>p[0]).filter(y=>y>low && y<high)];
    return ys.map(y=>[T.MathUtils.lerp(x,xx,(y-low)/(high-low||1)),y]);
  });
  rows.push([0,edge[edge.length-1][1]]);
  return skin(rows.map(([w,y])=>Array.from({length:17},(_,j):Point=>{
    const x=w*(j/8-1);
    return [x,y,rearDepth(x,y)];
  })));
}
function bodySection(z:number){
  const end=Math.max(0,(Math.abs(z)-1.80)/.5);
  const w=.928-.094*end**2,crown=1.05+.046*z-.085*end**2;
  const nearAxle=Math.min(...axles.map(axle=>Math.abs(z-axle)));
  const sill=nearAxle<=.397?.355+Math.sqrt(Math.max(0,.397**2-nearAxle**2)):.225+.09*end;
  const flank=Math.max(sill+.045,crown-.21);
  return {end,w,crown,sill,flank};
}
// Evaluate the same stamped flank as the body mesh, so the door gaps lie on its surface.
function doorSurface(y:number,z:number){
  const {w,crown,sill,flank}=bodySection(z);
  const levels=[[sill,w-.026],[flank,w],[crown-.095,w-.012],[crown-.03,w-.064]];
  for(let i=1;i<levels.length;i++){
    const [lo,a]=levels[i-1],[hi,b]=levels[i];
    if(y<=hi)return T.MathUtils.lerp(a,b,T.MathUtils.clamp((y-lo)/(hi-lo||1),0,1));
  }
  return w-.064;
}
function coachwork() {
  const stations = [-2.30,-2.25,-2.09,-1.87,-1.06,-.6,0,.7,1.08,1.9,2.08,2.24,2.30];
  for (const axle of axles) {
    for (let j = 0; j <= 14; j++) stations.push(axle - .397 * Math.cos(Math.PI * j / 14));
    stations.push(axle - .405, axle + .405);
  }
  const rings = stations.sort((a,b) => a-b).map(z => {
    const {end,w,crown,sill,flank}=bodySection(z);
    const ring: Point[] = [];
    const add = (x:number,y:number) => {
      const bumper=z-Math.sign(z)*end**2*.16*(Math.abs(x)/w)**2;
      const returnDepth=end**3*(z>0?rearDepth(x,y)-(2.30-.16*(x/.834)**2):frontDepth(x,y)-(-2.30+.16*(x/.834)**2));
      ring.push([x,y,bumper+returnDepth]);
    };
    const floor=.22+.095*end**2;
    add(-.65,floor); add(0,floor); add(.65,floor); add(.69,sill); add(w-.026,sill);
    add(w,flank); add(w-.012,crown-.095); add(w-.064,crown-.03);
    add(w*.67,crown+.006); add(0,crown+.025); add(-w*.67,crown+.006);
    add(-w+.064,crown-.03); add(-w+.012,crown-.095); add(-w,flank);
    add(-w+.026,sill); add(-.69,sill); add(-.65,floor);
    return ring;
  });
  const body=skin(rings),rear=rearFace(rings[rings.length-1]),nose=sedanNose(rings[0]);
  nose.deleteAttribute('uv');
  const sections=[body.toNonIndexed(),rear.toNonIndexed(),nose];
  const result=mergeGeometries(sections);
  body.dispose();rear.dispose();sections.forEach(section=>section.dispose());
  return result;
}

// One continuous crown from cowl to parcel shelf. Glass and paint share the
// boundary vertices, including the rear quarters where the side glass tapers.
function greenhouse() {
  const profile = [
    [-1.24,.03],[-1.13,.105],[-.95,.245],[-.70,.418],[-.50,.504],
    [-.40,.518],[-.15,.531],[.08,.535],[.16,.534],[.39,.514],
    [.53,.488],[.62,.461],[.78,.407],[1,.304],[1.24,.17],[1.47,.048],[1.56,.008],
  ];
  const panels: T.BufferGeometry[][] = [[],[],[]];
  // Smoothly close each side window as it meets the A and C pillars.
  // All four materials use exactly the same panel boundaries.
  function bands(z:number){
    const edge=.63+.065*Math.min(1,Math.abs(z));
    const side=.735+.207*Math.max(T.MathUtils.smoothstep(z,.50,1.24),1-T.MathUtils.smoothstep(z,-1.13,-.63));
    const half=[0,edge*.38,edge*.72,edge-.013,edge,(edge+side)/2,side,side+.014,.965,.980,1];
    return [...half].reverse().concat(half.slice(1).map(t=>-t));
  }
  function vertex(z:number,h:number,t:number):Point {
    const angle = t * Math.PI/2;
    return [(.867-.038*Math.abs(z))*Math.sin(angle)*(1-.11*(h/.535)*Math.cos(angle)),1.045+.043*z+h*(1-Math.abs(t)**3.6),z];
  }
  function normal(i:number,t:number) {
    const [z,h]=profile[i];
    const prev=profile[Math.max(0,i-1)], next=profile[Math.min(profile.length-1,i+1)];
    const across=new T.Vector3(...vertex(z,h,Math.max(-1,t-.001)))
      .sub(new T.Vector3(...vertex(z,h,Math.min(1,t+.001))));
    const along=new T.Vector3(...vertex(next[0],next[1],t))
      .sub(new T.Vector3(...vertex(prev[0],prev[1],t)));
    return across.cross(along).normalize().toArray();
  }
  for (let i=1;i<profile.length;i++) {
    const [z0,h0]=profile[i-1], [z1,h1]=profile[i], z=(z0+z1)/2;
    const start=bands(z0),end=bands(z1);
    for(let j=1;j<start.length;j++){
      const band=Math.min(j-1,start.length-1-j); // outer sill to roof centre
      const front=z> -1.13 && z<-.50, rear=z>.53 && z<1.47;
      const side=z> -1.13 && z<1.24;
      let part=0;
      if((front||rear)&&band>=6)part=band===6?2:1;
      if(side&&band>=1&&band<=3)part=(band===1||band===3||z>.08&&z<.16)?2:1;
      const bucket=panels[part];
      const a=start[j-1],b=start[j],c=end[j-1],d=end[j];
      const panel=skin([[vertex(z0,h0,a),vertex(z0,h0,b)],[vertex(z1,h1,c),vertex(z1,h1,d)]]);
      panel.setAttribute('normal',new T.Float32BufferAttribute([normal(i-1,a),normal(i-1,b),normal(i,c),normal(i,d)].flat(),3));
      bucket.push(panel);
    }
  }
  return panels.map(parts => {
    const result=mergeGeometries(parts);
    parts.forEach(g=>g.dispose());
    return result;
  });
}

function registration(frontZ:number) {
  const canvas = document.createElement('canvas');
  canvas.width=256; canvas.height=64;
  const ctx=canvas.getContext('2d')!;
  ctx.fillStyle='#dce2df'; ctx.fillRect(0,0,256,64);
  ctx.fillStyle='#1e272e'; ctx.font='600 42px sans-serif'; ctx.textAlign='center';
  ctx.fillText('123가 4567',128,48);
  const texture=new T.CanvasTexture(canvas); texture.colorSpace=T.SRGBColorSpace;
  const front=new T.PlaneGeometry(.52,.13).rotateY(Math.PI).translate(0,.55,frontZ);
  const rear=new T.PlaneGeometry(.52,.13).translate(0,.524,2.314);
  const plates=mergeGeometries([front,rear]);
  front.dispose();rear.dispose();
  return new T.Mesh(plates,new T.MeshStandardMaterial({map:texture,roughness:.48}));
}

export function detailedCar(color:string, animated=false, separateWheels=false) {
  const car=new T.Group(),body=animated?new T.Group():car;
  if(animated){car.add(body);car.userData.chassis=body;}
  const paint=new T.MeshPhysicalMaterial({color,metalness:.48,roughness:.29,clearcoat:1,clearcoatRoughness:.14});
  const occupied=animated||separateWheels;
  const glass=new T.MeshPhysicalMaterial({color:'#273841',metalness:.12,roughness:.105,clearcoat:.85,transparent:occupied,opacity:occupied?.48:1,depthWrite:!occupied});
  const dark=rubber(), alloy=new T.MeshStandardMaterial({color:'#a4abb2',metalness:.75,roughness:.28});
  const tail=new T.MeshStandardMaterial({color:'#811a22',emissive:'#a30c08',emissiveIntensity:.12});
  const lamp=new T.MeshStandardMaterial({color:'#cedbe2',metalness:.35,roughness:.18,emissive:'#cfdeef',emissiveIntensity:.20});
  lamp.onBeforeCompile=shader=>{
    shader.uniforms.nightDrive=worldStyle.night;
    shader.fragmentShader='uniform float nightDrive;\n'+shader.fragmentShader;
    shader.fragmentShader=shader.fragmentShader.replace('#include <emissivemap_fragment>','#include <emissivemap_fragment>\n totalEmissiveRadiance*=1.+nightDrive*22.;');
  };
  car.userData.glassMaterial=glass;car.userData.bodyMaterial=paint;car.userData.brakeMaterial=tail;
  const parts=new Map<T.Material,T.BufferGeometry[]>();
  function add(g:T.BufferGeometry,m:T.Material) {
    const geom=g.index?g.toNonIndexed():g;
    if (geom!==g) g.dispose();
    geom.deleteAttribute('uv');
    if(!parts.has(m)) parts.set(m,[]);
    parts.get(m)!.push(geom);
  }
  function oval(x:number,y:number,z:number,rx:number,ry:number,rz:number,m:T.Material) {
    const g=new T.SphereGeometry(1,12,8);
    add(g.scale(rx,ry,rz).translate(x,y,z),m);
  }

  add(coachwork(),paint);
  const [roof,windows,seals]=greenhouse(); add(roof,paint); add(windows,glass); add(seals,dark);
  if(occupied){
    // Locate the parked wipers on the ruled lower windscreen, between
    // the same two cross-sections used by the glass mesh.
    function lowerGlass(x:number,z:number){
      const t=(z+1.13)/.18,h=.105+.140*t;
      const a=Math.asin(x/((.867-.038*Math.abs(z))*(1-.11*h/.535)))*2/Math.PI;
      return 1.045+.043*z+h*(1-Math.abs(a)**3.6);
    }
    for(const side of [-1,1]){
      const blade: T.Vector3[]=[];
      for(let i=0;i<=8;i++){
        const u=i/8,x=-.666+(side===1?.622:0)+.591*u,z=-1.076+.042*u+.012*Math.sin(u*Math.PI);
        blade.push(new T.Vector3(x,lowerGlass(x,z)+.007,z));
      }
      const curve=new T.CatmullRomCurve3(blade);
      add(new T.TubeGeometry(curve,8,.008,5),dark);
      const end=curve.getPoint(.52),x=end.x+.18,z=-1.14;
      add(new T.TubeGeometry(new T.LineCurve3(new T.Vector3(x,lowerGlass(x,z)+.007,z),end),1,.009,5),dark);
    }
    const upholstery=new T.MeshStandardMaterial({color:'#494741',roughness:.98});
    // Parcel shelf below the rear glass, with a recessed third stop lamp.
    oval(0,1.115,1.0,.716,.035,.45,upholstery);
    for(const side of [-1,1]){
      for(const z of [-.23,.63]){
        oval(side*.389,1.12,z,.282,.175,.105,upholstery);
        oval(side*.389,1.317,z+.025,.142,.093,.075,upholstery);
      }
    }
    // The wheel and driver are on the left. The lower dashboard masks the
    // opaque body top that fills the engine bay and lower cabin.
    oval(0,1.055,-.866,.735,.050,.27,dark);
    const wheel=new T.TorusGeometry(.164,.015,6,24).rotateX(-.58).translate(-.386,1.093,-.75);
    add(wheel,dark);
    oval(-.386,1.105,-.407,.202,.152,.107,upholstery);
    for(const side of [-1,1]){
      const start=new T.Vector3(-.386+side*.154,1.188,-.426),end=new T.Vector3(-.386+side*.126,1.128,-.725);
      const sleeve=new T.CylinderGeometry(.035,.065,start.distanceTo(end),9);
      sleeve.applyQuaternion(new T.Quaternion().setFromUnitVectors(new T.Vector3(0,1,0),end.clone().sub(start).normalize()));
      add(sleeve.translate(...start.lerp(end,.5).toArray()),upholstery);
    }
    const addDriver=(face:T.BufferGeometry)=>{
      const head=new T.Mesh(face.scale(.93,.93,.93).translate(-.386,1.206,-.40),busFaceMaterial);
      head.name='Sedan driver';head.receiveShadow=true;body.add(head);
    };
    const face=busHead(0);
    if(face)addDriver(face);
    else if(animated&&typeof window!=='undefined'){
      const interim=new T.Mesh(new T.SphereGeometry(1,12,8).scale(.098,.137,.099).translate(-.386,1.362,-.41),upholstery);
      body.add(interim);void loadBusHeads().then(()=>{
        const loaded=busHead(0);if(loaded){body.remove(interim);interim.geometry.dispose();addDriver(loaded);}
      }).catch(()=>{});
    }else oval(-.386,1.362,-.41,.098,.137,.099,upholstery);
    // Mirror backing visible through the windshield, with its stalk at the header.
    add(new T.BoxGeometry(.025,.085,.024).translate(0,1.468,-.548),dark);
    oval(0,1.423,-.56,.117,.036,.021,dark);
    oval(0,1.148,1.21,.16,.043,.085,dark);
    add(new T.BoxGeometry(.254,.026,.017).translate(0,1.151,1.283),tail);
  }
  // Lamp strips follow the curve around each corner of the bumper.
  function rearLens(side:number,mat:T.Material) {
    const section=[[.29,2.307,.961,.040],[.59,2.241,.975,.104],[.80,2.174,.976,.134],[.866,2.117,.986,.095],[.899,2.02,1.004,.047],[.91,1.91,1.01,.008]];
    const rings = section.map(([x,z,y,h]):Point[]=>[[side*x,y-h*.5,z],[side*x,y+h*.5,z],[side*(x-.035),y+h*.45,z-.043],[side*(x-.035),y-h*.45,z-.043],[side*x,y-h*.5,z]]);
    if(side===1) rings.reverse();
    add(skin(rings,'both'),mat);
  }
  const redLens=new T.MeshPhysicalMaterial({color:'#781826',clearcoat:1,roughness:.23,metalness:.21});
  for(const side of [-1,1]){
    rearLens(side,redLens);
    const facets=[[.30,2.307,.961,.035],[.59,2.241,.975,.101],[.80,2.174,.976,.130],[.866,2.117,.986,.090],[.899,2.02,1.004,.041],[.908,1.94,1.009,.016]];
    for(const fraction of [-.17,.22]){
      const rows=[-.5,.5].map(edge=>facets.map(([x,z,y,h]):Point=>
        [side*(x+.005*x),y+h*(fraction+edge*.21),z+.006]));
      if(side<0)rows.forEach(row=>row.reverse());
      add(skin(rows),tail);
    }
    oval(side*.893,1.122,-.74,.083,.045,.075,dark);
    oval(side*.954,1.15,-.755,.102,.065,.127,paint);
    for(const z of [-.35,.61]){
      const y=.956+.046*z,x=doorSurface(y,z);
      oval(side*x,y-.01,z,.013,.030,.111,dark);
      oval(side*(x+.011),y,z,.014,.019,.095,alloy);
    }
    const seam=(path:number[][],width:number,mat:T.Material)=>{
      // A narrow ribbon in the door plane, joined at its bends.
      const samples=path.slice(0,-1).flatMap(([z,y],i)=>{
        const [nz,ny]=path[i+1],n=Math.ceil(Math.hypot(nz-z,ny-y)/.045);
        return Array.from({length:n},(_,j)=>[z+(nz-z)*j/n,y+(ny-y)*j/n]);
      });
      samples.push(path[path.length-1]);
      const rows=[-.5,.5].map(edge=>samples.map(([z,y],i):Point=>{
        const prev=samples[Math.max(0,i-1)],next=samples[Math.min(samples.length-1,i+1)];
        const dy=next[1]-prev[1],dz=next[0]-prev[0],len=Math.hypot(dy,dz);
        const pz=z-dy/len*edge*width,py=y+dz/len*edge*width;
        return [side*(doorSurface(py,pz)+.003),py,pz];
      }));
      if(side>0)rows.reverse();
      add(skin(rows),mat);
    };
    seam([[-.98,.956],[-.96,.86],[-.93,.66],[-.87,.38],[-.82,.33],[.77,.33],[.84,.38],[.91,.57],[.96,.76],[1.025,.927],[1.05,1.032]],.010,dark);
    seam([[.13,1.01],[.148,.93],[.143,.77],[.116,.56],[.096,.34]],.011,dark);
  }
  const plateDepth=fitSedanFront(add,dark,alloy,lamp);
  function rearStrip(coords:number[][],height:number,mat:T.Material){
    // Rows go up the face, columns left to right (normal points aft).
    const samples=coords.slice(0,-1).flatMap(([x,y],i)=>{
      const [xx,yy]=coords[i+1],steps=Math.max(1,Math.ceil(Math.hypot(xx-x,yy-y)/.06));
      return Array.from({length:steps},(_,j)=>[x+(xx-x)*j/steps,y+(yy-y)*j/steps]);
    });
    samples.push(coords[coords.length-1]);
    const rows=[-.5,.5].map(offset=>samples.map(([x,y]):Point=>{
      const h=y+height*offset;
      return [x,h,rearDepth(x,h)+.009];
    }));
    add(skin(rows),mat);
  }
  const valance=[.0,.26,.48,.63,.72,.77];
  const widths=[...valance.slice(1).reverse().map(x=>-x),...valance];
  const lowerBumper=[0,.24,.55,1].map(t=>widths.map((x):Point=>{
    const edge=Math.abs(x)/.77;
    const low=.317+.040*edge**3,high=.393-.025*edge**2;
    const y=T.MathUtils.lerp(low,high,t);
    return [x,y,rearDepth(x,y)+.008];
  }));
  add(skin(lowerBumper),dark);
  rearStrip([[-.78,.36],[-.66,.37],[-.42,.394],[0,.407],[.42,.394],[.66,.37],[.78,.36]],.054,dark);
  rearStrip([[-.67,.942],[-.59,.77],[-.54,.716],[-.47,.705],[0,.70],[.47,.705],[.54,.716],[.59,.77],[.67,.942]],.012,dark);
  for(const side of [-1,1]){
    rearStrip([[side*.71,.438],[side*.74,.46],[side*.755,.515]].sort((a,b)=>a[0]-b[0]),.023,redLens);
  }
  add(new T.BoxGeometry(.532,.143,.054).translate(0,.524,2.285),dark);

  if(!separateWheels)for(const side of [-1,1])for(const z of axles){
    const x=side*sedanAxles.halfTrack,y=sedanAxles.radius;
    if(animated){
      const pivot=new T.Group(),spin=new T.Group(),wheel=new T.Mesh(vehicleWheel('sedan'),wheelMaterial);
      wheel.rotation.y=side<0?Math.PI:0;wheel.castShadow=wheel.receiveShadow=true;
      pivot.position.set(x,y,z);pivot.userData.front=z<0;
      pivot.name=(side<0?'Left ':'Right ')+(z<0?'front':'rear')+' wheel';
      spin.add(wheel);pivot.add(spin);car.add(pivot);(car.userData.wheels??=[]).push(pivot);
    }else{
      // Parked instances share the body batches and their low-detail fixed hubs.
      const disc=(r:number,w:number,offset:number,mat:T.Material)=>add(new T.CylinderGeometry(r,r,w,18).rotateZ(Math.PI/2).translate(x+side*offset,y,z),mat);
      disc(y,.205,0,dark);disc(.226,.009,.105,alloy);disc(.199,.009,.114,dark);
      for(let j=0;j<5;j++)add(new T.BoxGeometry(.015,.031,.164).rotateX(.16).translate(side*.123,0,.119).rotateX(j*2*Math.PI/5).translate(x,y,z),alloy);
      disc(.065,.019,.122,alloy);
    }
  }
  for(const [mat,geometries] of parts){
    const mesh=new T.Mesh(mergeGeometries(geometries),mat);
    mesh.castShadow=mesh.receiveShadow=true;body.add(mesh);
    geometries.forEach(g=>g.dispose());
  }
  car.userData.plateDepth=plateDepth;
  if(!separateWheels)body.add(registration(plateDepth));
  return car;
}
