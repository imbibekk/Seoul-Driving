import {CityLife,municipal} from './city-life';
import {Market,lanternMarket,stalls,row} from './lanterns';
import {DriveKeys} from './drive-keys';
import {followShownLights} from './shown-lights';
import {DistantShadow,aimShadow,alignSky} from './realism';
import {CityField} from './glazing';
import {StreetLight,streetLight} from './street-light';
import {fitPlayerCar,loadFleet} from './fleet';
import {DriverSeat,SEAT_LAYER,seatFov} from './driver-seat';
import {WheelMotion,sedanAxles,wheelSteer} from './vehicle-wheels';
import {roadSurfaceLift} from './jongno-junction';
import {makeRoadDetails} from './roads';
import {carReflections} from './car-reflections';
import {loadCommuters} from './commuters';
import {mapFile,nowPlayable,onPrepare,playable,requestMap,skyDone,wideFile} from './startup';
import {loadBusHeads} from './bus-heads';
import {makeCarContact,updateCarContact} from './car-contact';
import {makeSejongFacades} from './sejong-facade';
import {cueLabel, korean, onLanguageChange, t} from './language';
import {Pilot, type Trip} from './pilot';
const pilot=new Pilot();
let hood=false,seated=false;const VIEWS=['Chase','Driver','Elevated','Hood'];
import {makeKyoboFacade} from './kyobo-facade';
import {pilotLanes} from './pilot-lanes';
import {gwanghwamunRoute,gwanghwamunTrafficData,updateDriveProgress,routeStart} from './gwanghwamun-drive';
import {makeRouteRoadDetail} from './route-road-detail';
import {makeAnchorRoofs} from './anchor-roofs';
import {NightLighting} from './night-lighting';
import {worldStyle} from './world-style';
import {inTheWay,Traffic,vehicleCircles,circlesOverlap,type CorridorData,bodyCircles} from './traffic';
import {TrafficView} from './traffic-view';
import {AmbientTraffic,AmbientTrafficView} from './ambient-traffic';
import {BridgeDecks} from './bridges';
import {OpenRoads} from './open-road';
import {Tunnels,type Strip} from './tunnels';
import {TunnelView} from './tunnel-view';
import {updateGroundCut} from './ground-cut';
import {carryOnAll} from './avenue-ends';
import {makeHorizon} from './horizon';
import {SidewalkPeople,sidewalkWalks,JongnoPlanting} from './sidewalk-life';
import {makeCorridorIdentity} from './corridor-identity';
import {corridorGuide} from './route-guide';
import {FrameHistory,CAPTURE_POSES} from './diagnostics';
const params=new URLSearchParams(location.search),capture=CAPTURE_POSES[params.get('capture')||''];
const frameHistory=new FrameHistory();let elevated=params.get('camera')==='elevated';
import {CityRendering} from './rendering';
import {makeLandmarks,landmarkDestinations} from './landmarks';
import {addNativeLandmarks,setLandmarkNight} from './native-landmarks';
import {Streetscape} from './streetscape';
import {StreetDetails} from './street-details';
import {NearArchitecture} from './architecture';
import {PoiStore} from './storefronts';
import {CityStream,neighbourhood,tileKey,setRoofSnow,type Atlas} from './streaming';
import {tileDistance} from './stream-plan';
import {inflate} from './city-pack';
import {unpackTrip} from './trip-pack';
import {setupAtlas,safeRoadSpawn} from './atlas';
import {Terrain} from './terrain';
import {makeSkyline} from './skyline';
import {makeLandscape} from './landscape';
import {EngineAudio} from './audio';
import {solarPosition,sunDirection,atmosphere,fetchSeoulConditions,describeWeather,dustGrade,seoulClock,seoulMonth,overrideConditions,clockAt,type Conditions,type Atmosphere} from './live-seoul';
import {WeatherFX} from './weather-fx';
import {SkyDome} from './sky-dome';
import {CloudLayer} from './cloud-layer';
import {filmStrength} from './wet-road';
import {setRoadWetness} from './roads';
import {setFoliageSeason} from './vegetation';
import {LiveSubway} from './subway-live';
import {setSeason,groundSeason} from './natural-ground';
import * as T from 'three';
import {loadSky} from './sky-pack';
import {Sky} from 'three/addons/objects/Sky.js';
import {OrbitControls} from 'three/addons/controls/OrbitControls.js';
import {ParkedCars} from './parked-cars';
import {makeBoulevardFixtures,makeCity,makeCar,makePerson,landmarkPoints,type MapData,type Road} from './city';
import {advance,blocked,obstacle,cameraFraction,Delivery,BOUNDS,type Vehicle,type Point} from './simulation';
import {heritageCourt} from './uijeongbu';
import {terraceRise,terraceVehicleBarrier} from './woldae';
import {SPAWN,PICKUP,DESTINATION,worldColliders} from './world';
const $=<E extends HTMLElement=HTMLElement>(id:string)=>document.getElementById(id) as E;
const canvas=$<HTMLCanvasElement>('world'),scene=new T.Scene();if(location.hostname==="127.0.0.1"||location.hostname==="localhost")(window as unknown as {__seoulScene:T.Scene}).__seoulScene=scene;
const renderer=new T.WebGLRenderer({canvas,antialias:!matchMedia("(pointer:coarse)").matches,powerPreference:'high-performance'});renderer.setPixelRatio(Math.min(devicePixelRatio,matchMedia("(pointer:coarse)").matches?1.15:1.7));renderer.setSize(innerWidth,innerHeight);renderer.shadowMap.enabled=true;renderer.shadowMap.type=T.PCFSoftShadowMap;renderer.toneMapping=T.ACESFilmicToneMapping;renderer.toneMappingExposure=.85;scene.fog=new T.Fog('#b9cbd6',2200,10000);
const camera=new T.PerspectiveCamera(58,innerWidth/innerHeight,2,48000);camera.position.set(300,490,650);
const rendering=new CityRendering(renderer,scene,camera);
const nightLighting=new NightLighting(renderer);
let boulevardFixtures:ReturnType<typeof makeBoulevardFixtures>|undefined;
$<HTMLSelectElement>('quality').onchange=()=>rendering.setQuality($<HTMLSelectElement>('quality').value as 'auto'|'high'|'balanced');
const controls=new OrbitControls(camera,canvas);controls.target.set(-20,0,-25);controls.enableDamping=true;controls.dampingFactor=.07;controls.maxPolarAngle=Math.PI*.43;controls.minDistance=85;controls.maxDistance=1600;controls.maxTargetRadius=Infinity;controls.update();
const sun=new T.DirectionalLight('#fff4d8',2.4);sun.position.set(-400,650,300);sun.castShadow=true;sun.shadow.mapSize.setScalar(matchMedia('(pointer:coarse)').matches?2048:4096);sun.shadow.camera.left=-150;sun.shadow.camera.right=150;sun.shadow.camera.top=150;sun.shadow.camera.bottom=-150;sun.shadow.camera.near=1;sun.shadow.camera.far=2000;sun.shadow.bias=-.0002;sun.shadow.normalBias=.09;scene.add(sun,sun.target);const distantShadow=new DistantShadow(scene),shadowCentre=new T.Vector3();const ambient=new T.HemisphereLight('#e6eef6','#8a8478',.35);scene.add(ambient);
const sky=new Sky();sky.scale.setScalar(15000);scene.add(sky);
const skyUniforms=sky.material.uniforms;skyUniforms.turbidity.value=3;skyUniforms.rayleigh.value=1.5;skyUniforms.mieCoefficient.value=.005;skyUniforms.mieDirectionalG.value=.8;
skyUniforms.sunPosition.value.copy(sun.position).normalize();
const environmentGenerator=new T.PMREMGenerator(renderer),environmentScene=new T.Scene();environmentScene.add(sky.clone());
let environment=environmentGenerator.fromScene(environmentScene,.02,.1,100,{size:512});scene.environment=environment.texture;scene.environmentIntensity=.2;
let skyTexture:T.DataTexture|undefined;const sunDay=new T.Vector3(-400,470,300);
void playable.then(()=>loadSky('./materials/sky.bin').then(texture=>{alignSky(texture,sunDay);skyTexture=texture;texture.mapping=T.EquirectangularReflectionMapping;applyLighting();skyDone();}).catch(e=>{console.warn('Sky texture unavailable; using procedural sky.',e);skyDone();}));
const state:Vehicle={...SPAWN},spawn={...state},foot={x:15,z:220,yaw:0};let mode:'car'|'foot'='car',overview=true,started=false,paused=false,night=false,last=performance.now(),accumulator=0,toastUntil=0,hitCooldown=0;
const audio=new EngineAudio();
const keys=new DriveKeys(),mission=new Delivery(PICKUP,DESTINATION);
const car=makeCar(undefined,false,true);const updateCarReflection=carReflections(car.userData.bodyMaterial,car.userData.glassMaterial);car.position.set(state.x,.24,state.z);scene.add(car);void fitPlayerCar(car).catch(e=>console.warn('Fleet models unavailable; keeping the built-in cars.',e));const carContact=makeCarContact();scene.add(carContact);const person=makePerson();person.visible=false;scene.add(person);
const pin=new T.Group();const pinMat=new T.MeshStandardMaterial({color:'#e6a24a',emissive:'#d48d32',emissiveIntensity:.35});const ring=new T.Mesh(new T.TorusGeometry(5,.35,8,40),pinMat);ring.rotation.x=Math.PI/2;pin.add(ring);const diamond=new T.Mesh(new T.OctahedronGeometry(1.7),pinMat);diamond.position.y=9;pin.add(diamond);scene.add(pin);pin.visible=false;
const labelEls=landmarkPoints.map(l=>{const el=document.createElement('div');el.className='landmark';el.innerHTML=`<span>${t(l.name)}</span><i></i><b></b>`;$('landmark-labels').append(el);return {el,l};});
let skyline:Awaited<ReturnType<typeof makeSkyline>>|undefined;let landmarkGroup:T.Group|undefined,landmarkNight:boolean|undefined;
let streetDetails:StreetDetails|undefined;let parkedCars:ParkedCars|undefined;let subway:LiveSubway|undefined;
let streetscape:Streetscape|undefined;
let planting:ReturnType<typeof makeCity>['planting'];
let forecourtHeight:((x:number,z:number)=>number|undefined)|undefined;
const treePaving=(x:number,z:number)=>streetscape?.walkingHeight(x,z)??forecourtHeight?.(x,z);
let architecture:NearArchitecture|undefined;const pois=new PoiStore();let poiKey='';(window as unknown as {seoulDebug:unknown}).seoulDebug={pois,streetLight,rendering:()=>rendering,ambientTraffic:()=>({time:ambientCars.time,cars:ambientCars.cars.map(c=>({id:c.id,x:c.x,z:c.z,yaw:c.yaw,speed:c.speed,bus:c.bus,road:c.lane.road.name,stops:c.lane.stops?.map(stop=>({...stop,distance:stop.s-c.s}))}))}),subway:()=>subway,architecture:()=>architecture,scene:()=>scene,wetRoad:()=>rendering.wetRoad,teleport:(x:number,z:number,yaw=0,y?:number)=>{preferDeckUntil=y===undefined?performance.now()+10000:0;surfaceY=y??tunnels?.floor(x,z)??earth(x,z);return Object.assign(state,{x,z,yaw,speed:0});},bridges:()=>bridges,worldStyle,holdCamera:(...v:number[])=>{debugCam=v.length===6?v:null;},info:()=>({calls:renderer.info.render.calls,triangles:renderer.info.render.triangles,geometries:renderer.info.memory.geometries}),
 // Reproducible comparison viewpoints: stand on the nearest drivable road (or bridge deck) to (x,z), facing the target.
 snapView:(x:number,z:number,tx:number,tz:number)=>{if(!stream)return undefined;const roads=Array.from(stream.loaded.values()).flatMap(t=>t.data.roads).filter(r=>['motorway','trunk','primary','secondary','tertiary','residential','unclassified'].includes(r.kind)&&((r as {layer?:number}).layer??0)>=0);
  let best:[number,number]|undefined,bd=Infinity;for(const r of roads)for(let i=1;i<r.points.length;i++){const a=r.points[i-1],b=r.points[i],dx=b[0]-a[0],dz=b[1]-a[1],L2=dx*dx+dz*dz||1,t=Math.max(0,Math.min(1,((x-a[0])*dx+(z-a[1])*dz)/L2)),px=a[0]+dx*t,pz=a[1]+dz*t,d=Math.hypot(px-x,pz-z);if(d<bd){bd=d;best=[px,pz];}}
  if(!best)return undefined;const [px,pz]=best,yaw=Math.atan2(tx-px,-(tz-pz));preferDeckUntil=performance.now()+10000;Object.assign(state,{x:px,z:pz,yaw,speed:0});return {x:px,z:pz,yaw,offset:bd};}};
/** Street detail of the starting area is left out once it is too far away to be made out (metres from the centre). */
const centreDetail:[T.Object3D,number][]=[];function nearCentre<O extends T.Object3D>(o:O,metres:number){centreDetail.push([o,metres]);return o;}
let landscape:ReturnType<typeof makeLandscape>|undefined;let terrain:Terrain|undefined;let tunnels:Tunnels|undefined,tunnelView:TunnelView|undefined;const earth=(x:number,z:number)=>terrain?.height(x,z)||0;
// The road surface: the sunken floor in a cutting or tunnel, otherwise the terrain.
const ground=(p:Point)=>tunnels?.floor(p.x,p.z,surfaceY)??earth(p.x,p.z);
// Bridge decks: the player rides a deck only when it is reachable from the current surface (driving on from the approach),
// so passing under a flyover keeps the car on the road below. For a few seconds after load or a teleport the deck is preferred, until bridge tiles stream in.
const bridges=new BridgeDecks((x,z)=>terrain?.height(x,z)||0);let bridgeMesh:T.Group|undefined,bridgeRevision=-1,surfaceY=0,preferDeckUntil=performance.now()+15000;
const elevation=(p:Point)=>{const g=ground(p)+(mode==='foot'?terraceRise(p.x,p.z):0),d=bridges.deck(p.x,p.z,0,undefined,performance.now()<preferDeckUntil?undefined:surfaceY);if(d===undefined)return g;return performance.now()<preferDeckUntil||Math.abs(d-surfaceY)<2.5||d-g<1.2?d:g;};
let bridgeShape='';
function syncBridges(){if(stream&&stream.revision!==bridgeRevision){bridgeRevision=stream.revision;const q=player(),old=bridges.deck(q.x,q.z,0,undefined,surfaceY),onDeck=old!==undefined&&Math.abs(old-surfaceY)<2.5;bridges.build(Array.from(stream.loaded.values()).flatMap(t=>t.data.roads));const now=bridges.deck(q.x,q.z,0,undefined,surfaceY);if(onDeck&&now!==undefined)surfaceY=now;
 // Meshes change only when a loaded tile adds or removes part of a bridge, and are built in a worker. The old ones stay until the new ones are ready.
 const shape=bridges.signature();if(shape===bridgeShape)return;bridgeShape=shape;const roads=bridges.sources;
 void stream.decks(roads).then(parts=>{if(shape!==bridgeShape)return;const old=bridgeMesh;bridgeMesh=bridges.makeMesh(parts);scene.add(bridgeMesh);if(old){scene.remove(old);old.traverse(o=>{if(o instanceof T.Mesh)o.geometry.dispose();});}});}}
/** Where the car is heading, for fetching streets ahead of it. */
const motion=()=>{const v=mode==='car'?state.speed:0;return {vx:Math.sin(state.yaw)*v,vz:-Math.cos(state.yaw)*v,route:mode==='car'&&pilot.route&&!pilot.arrived&&pilot.offset<60?pilot.route.points.slice(pilot.index,pilot.index+900):undefined};};
let stream:CityStream|undefined,atlasData:Atlas|undefined,streamBusy=false,travelBusy=false,coreColliders:ReturnType<typeof worldColliders>=[];
const cityHeights=new CityField(),streetLighting=new StreetLight();
let data:MapData,colliders:ReturnType<typeof makeCity>['colliders']=[];
// Background arterial traffic everywhere outside the Gwanghwamun pilot core.
const openRoads=new OpenRoads();const ambientCars=new AmbientTraffic(140,(x,z)=>Math.abs(x)<700&&Math.abs(z)<900);let ambientView:AmbientTrafficView|undefined,ambientKey='';
ambientCars.apart=(c,preview)=>{const p=player();return Math.hypot(c.x-p.x,c.z-p.z)<90&&bridges.apart(c,c.lane.road,surfaceY,tunnels?.wayFloor(c.x,c.z,c.lane.road.id),p,preview);};
let driveRoute:ReturnType<typeof gwanghwamunRoute>,driveActive=false,driveCheckpoint=0;
let bodyPitch=0,bodyRoll=0,previousSpeed=0;
const playerWheels=new WheelMotion(sedanAxles);
let traffic:Traffic|undefined,trafficView:TrafficView|undefined,corridorData:CorridorData|undefined;let trafficCpuMs=0,guide:number[][]|undefined,guideAt=0;
const trafficEnabled=params.get('traffic')!=='off';
// Retain the source of persistent labels so switching languages never resets a trip.
const labels = new Map<string, string | (() => string)>();
function renderLabel(id: string, source: string | (() => string)) {
 const value = typeof source === 'string' ? t(source) : source();
 $(id).textContent = id === 'mini-district' ? value.toUpperCase() : value;
}
function label(id: string, source: string | (() => string)) {
 labels.set(id,source);
 renderLabel(id,source);
}
function toast(s:string,seconds=3){$('toast').textContent=t(s);toastUntil=performance.now()+seconds*1000;$('toast').classList.add('visible');}
let life:CityLife|undefined,market:Market|undefined;
function visitMarket(){
 const url=new URL(location.href);
 url.search='';url.searchParams.set('market','1');url.searchParams.set('lang',korean?'ko':'en');
 location.assign(url.href);
}
function beginMarket(){
 const {group:stalls3d,dart}=lanternMarket(scene,coreColliders,pedestrians.standing);
 const count=coreColliders.length;
 lightMode='evening';applyLighting();
 start();mode='foot';person.visible=true;Object.assign(foot,{x:stalls[0],z:row+4,yaw:0});
 updateMode();toast('',0);
 market=new Market(korean,dart,()=>{
  market=undefined;stalls3d.visible=false;
  coreColliders.splice(count-stalls.length,stalls.length);pedestrians.standing.splice(-stalls.length);
  mode='car';person.visible=false;updateMode();keys.clear();setOverview(false);
  history.replaceState(null,'',location.pathname);canvas.focus();
 });
}
function player():Point{return mode==='car'?state:foot;}
function showOverviewLabel(){
 $('overview').querySelector('span')!.textContent=t(overview?'Overview':'Map view');
}
function setOverview(value:boolean){if(paused)return;if(!started&&!value){start();return;}keys.clear();state.speed=0;overview=value;camera.near=value?2:.15;camera.updateProjectionMatrix();controls.enabled=value;$('overview').classList.toggle('active',value);showOverviewLabel();if(value){const p=player();const landmark=landmarkDestinations.find(l=>Math.hypot(l.center[0]-p.x,l.center[1]-p.z)<550),height=landmark?.name.startsWith('Lotte')?555:landmark?240:0;controls.target.set(landmark?landmark.center[0]:p.x,elevation(p)+height*.35,landmark?landmark.center[1]:p.z-80);camera.position.set(p.x+350,elevation(p)+Math.max(590,height+280),p.z+Math.max(640,height*1.5));controls.update();}canvas.focus();}
function start(){started=true;document.body.classList.add('playing');setOverview(false);label('start','Return to starting point');label('mission-title','The city is yours.');label('mission-copy','Follow Sejong-daero toward the palace. Press F to step out and explore the square.');toast('WASD to drive · F to get out · M for the map',5);}
function reset(){if(paused||travelBusy)return;if(pilot.route){void startTrip(lastFrom,lastTo,false).catch(e=>toast(e.message));return;}if(traffic&&!traffic.clear(spawn,5)||circlesOverlap(vehicleCircles(spawn),ambientCars.circles(),.5)){toast('The starting lane is occupied. Wait for traffic to clear.');return;}driveActive=false;$('drive-status').hidden=true;Object.assign(state,spawn,{steering:0});label('district-name','GWANGHWAMUN 광화문');label('mini-district','GWANGHWAMUN');mode='car';car.visible=true;person.visible=false;keys.clear();if(started)setOverview(false);updateMode();if(mission.phase==='idle')updateMission();toast('Back on Sejong-daero. Your delivery progress is kept.');}
function updateMode(){label('enter-label',mode==='car'?'Exit car':'Enter car');label('mode-label',mode==='car'?'BEHIND THE WHEEL':'ON FOOT');$('speedometer').style.display=mode==='car'?'flex':'none';}
function enterExit(){if(paused||dialog.open)return;if(started&&overview){toast('Close the map to enter or exit the car.');return;}if(!started){start();return;}if(mode==='car'){if(Math.abs(state.speed)>2){toast('Stop the car before stepping out.');return;}const offsets=[[-3,0],[3,0],[0,4],[0,-4]];let p:Point|undefined;for(const [dx,dz] of offsets){const c={x:state.x+dx*Math.cos(state.yaw)-dz*Math.sin(state.yaw),z:state.z+dx*Math.sin(state.yaw)+dz*Math.cos(state.yaw)};if(c.x>BOUNDS.minX&&c.x<BOUNDS.maxX&&c.z>BOUNDS.minZ&&c.z<BOUNDS.maxZ&&(!stream||stream.valid(c,.45))&&!blocked(c,.45,colliders)&&(!traffic||traffic.clear(c,.45))){p=c;break;}}if(!p){toast('There is no room to exit here. Move the car.');return;}Object.assign(foot,p,{yaw:state.yaw});state.speed=0;keys.clear();pilot.manual();mode='foot';person.visible=true;toast('On foot · WASD to walk · E at a delivery marker');}else{if(Math.hypot(foot.x-state.x,foot.z-state.z)>7){toast('Walk back to your yellow car to get in.');return;}for(let t=0;t<1;t+=.05){if(blocked({x:foot.x+(state.x-foot.x)*t,z:foot.z+(state.z-foot.z)*t},.45,colliders)){toast('Walk around the obstacle to reach your car.');return;}}mode='car';person.visible=false;toast('Back behind the wheel.');}updateMode();}
function interact(){if(paused||dialog.open||overview||market?.act())return;if(mission.interact(player(),mode==='foot')){if(mission.phase==='deliver')toast('Package collected. Deliver it beside Gwanghwamun Gate.',5);else toast('Delivered! A little piece of Seoul, explored.',6);updateMission();}else if(mission.phase==='pickup'||mission.phase==='deliver'){toast(mode==='car'?'Park, press F to step out, then E at the marker.':'Move closer to the gold delivery marker.');}else toast('Choose “Try a delivery” to start a mission.');}
function deliveryHint(){
 $('gwanghwamun-drive').title=t(mission.phase==='pickup'||mission.phase==='deliver'?'End this delivery and start the Gwanghwamun drive':'Drive north to the Gwanghwamun stop line');
}
function updateMission(){const phase=mission.phase;deliveryHint();if(phase==='idle'){label('mission-title','The city is yours.');label('mission-copy','Follow Sejong-daero toward the palace, or choose the Gwanghwamun drive.');label('mission-distance','A real-map playground');label('mission-time','자유 · FREE ROAM');}document.body.dataset.mission=phase;pin.visible=phase==='pickup'||phase==='deliver';if(pin.visible){const p=phase==='pickup'?mission.pickup:mission.destination;pin.position.set(p.x,.5,p.z);}label('delivery',phase==='idle'?'Try a delivery':phase==='complete'?'Another delivery':'Restart delivery');if(phase==='pickup'){label('mission-title','A special delivery.');label('mission-copy','Collect a package at the Sejong Center. Park by the gold marker, step out with F, and press E.');}if(phase==='deliver'){label('mission-title','Next stop: the palace.');label('mission-copy','Bring the package to the gold marker beside Gwanghwamun. Step out and press E to deliver.');}if(phase==='complete'){label('mission-title','Seoul, delivered.');label('mission-copy',()=>korean?`${Math.floor(mission.elapsed/60)}분 ${Math.floor(mission.elapsed%60)}초 만에 배달을 마쳤어요. 계속 둘러보거나 다음 배달에 도전하세요.`:`Delivery complete in ${Math.floor(mission.elapsed/60)}m ${Math.floor(mission.elapsed%60)}s. Keep exploring, or take another trip.`);label('mission-distance','DELIVERY COMPLETE');}}
function toggleCamera(){if(paused||dialog.open)return;const view=VIEWS[(VIEWS.indexOf(seated?'Driver':hood?'Hood':elevated?'Elevated':'Chase')+1)%VIEWS.length];hood=view==='Hood';elevated=view==='Elevated';seated=view==='Driver';if(seated)void seat.load().catch(()=>toast('The driver view is unavailable. Showing the hood view.'));label('camera-mode',view);canvas.focus();}
$('gwanghwamun-drive').onclick=async()=>{
 if(!driveRoute){toast('The Gwanghwamun route is unavailable. Reload to retry.');return;}
 if(paused||dialog.open||travelBusy||streamBusy||!stream){toast('Wait for the nearby streets to finish loading.');return;}
 const p=routeStart(driveRoute),previous={...player()},endingDelivery=mission.phase==='pickup'||mission.phase==='deliver';travelBusy=true;streamBusy=true;keys.clear();state.speed=0;
 try{await stream.ensure(p,TRAVEL_RADIUS);const obs=[...coreColliders,...stream.nearby(p)];
  if(blocked(p,1.7,obs)||!stream.valid(p)||circlesOverlap(vehicleCircles(p),[...(traffic?.circles()||[]),...ambientCars.circles()],.5)){toast('The starting lane is occupied. Try again when traffic clears.');return;}
  await prepareArrival(p);
  Object.assign(state,p,{steering:0});mode='car';person.visible=false;mission.phase='idle';updateMission();endNavigation();driveActive=true;driveCheckpoint=0;$('drive-status').hidden=false;updateMode();
  if(!started)start();else setOverview(false);
  camera.position.set(p.x-Math.sin(p.yaw)*9,elevation(p)+3.2,p.z+Math.cos(p.yaw)*9);
  label('mission-title','Gwanghwamun drive');label('mission-copy','Follow the blue route north along Sejong-daero. Cross Jongno, pass the square, then stop before Sajik-ro. W accelerates · S brakes / reverses.');
  toast(korean?`${endingDelivery?'배달 종료 · ':''}파란 경로를 따라 시속 30~50km로 달린 뒤 광화문 앞에 정차하세요.`:`${endingDelivery?'Delivery ended. ':''}Follow the blue route · Aim for 30–50 km/h · Stop at the palace approach`,6);
 }catch{await stream.ensure(previous,START_RADIUS).catch(()=>{});toast('Could not load the route. Please try again.');}finally{streamBusy=false;travelBusy=false;canvas.focus();}
};
$('camera-mode').onclick=toggleCamera;label('camera-mode',hood?'Hood':elevated?'Elevated':'Chase');$<HTMLSelectElement>('quality').value=params.get('quality')||'auto';
function togglePause(){if(!started)return;paused=!paused;keys.clear();document.body.classList.toggle('paused',paused);label('pause',paused?'▶︎ Resume':'Ⅱ Pause');$('touch-pause').textContent=paused?'▶︎':'Ⅱ';toast(paused?'Paused. Take a breath.':'Back to the city.');canvas.focus();}
$('audio').onclick=async()=>{try{const enabled=await audio.toggle();$('audio').textContent=enabled?'♫':'♪';$('audio').setAttribute('aria-label',t(enabled?'Mute engine sound':'Enable engine sound'));$('audio').classList.toggle('active',enabled);}catch{toast('Audio is unavailable in this browser.');}canvas.focus();};
const dialog=$<HTMLDialogElement>('info');function showInfo(){keys.clear();state.speed=0;dialog.showModal();}for(const id of ['help','sources'])$(id).onclick=showInfo;dialog.querySelectorAll('button').forEach(b=>b.addEventListener('click',()=>{dialog.close();canvas.focus();}));
$('start').onclick=()=>{if(started)reset();else start();};$('delivery').onclick=()=>{if(paused)return;driveActive=false;$('drive-status').hidden=true;if(!started)start();endNavigation();mission.start();updateMission();toast('First stop: the Sejong Center, west of the square.',5);canvas.focus();};$('overview').onclick=()=>setOverview(!overview);$('pause').onclick=togglePause;$('touch-pause').onclick=togglePause;
type LightMode='live'|'day'|'evening';
// Live mode follows the real sun over Seoul and the current Open-Meteo weather/fine-dust reading.
// Reproducible captures default to the original daylight preset unless ?time= is given.
let lightMode:LightMode=params.get('time')==='evening'?'evening':params.get('time')==='live'?'live':'day';
let conditions:Conditions|null=null,atmos:Atmosphere=atmosphere(52,null),proceduralSky=false,lastLighting=0,lastWeatherFetch=-1e9;
const skyDome=new SkyDome();scene.add(skyDome.mesh);const clouds=new CloudLayer();scene.add(clouds.mesh);const sunOffset=new T.Vector3(-400,650,300),weatherFx=new WeatherFX();scene.add(weatherFx.object);
const liveChip=document.createElement('span');liveChip.id='live-seoul';liveChip.className='live-seoul';$('district-name').parentElement!.append(liveChip);
function updateLiveChip(){const now=clockAt(params.get('hour')),w=conditions?describeWeather(conditions.weatherCode):null,dust=dustGrade(conditions?.pm25??null);
 const parts=[`${seoulClock(now)} KST`];if(conditions&&w)parts.push(`${Math.round(conditions.temperature)}°C ${korean?w.ko:w.en}`);if(conditions?.pm25!=null&&dust)parts.push(`${korean?'초미세먼지':'PM2.5'} ${Math.round(conditions.pm25)} ${korean?dust.ko:dust.en}`);
 liveChip.textContent=(lightMode==='live'?(korean?'● 실시간 · ':'● LIVE · '):'')+parts.join(' · ');liveChip.title=conditions?korean?`서울 실시간 날씨 (Open-Meteo, ${conditions.observed} KST) · ${w?.ko} ${conditions.temperature.toFixed(1)}°C · 운량 ${conditions.cloudCover}% · 가시거리 ${(conditions.visibility/1000).toFixed(1)}km${conditions.pm25!=null?` · 초미세먼지 ${conditions.pm25.toFixed(0)} µg/m³ (${dust?.ko})`:''}`:`Live Seoul conditions (Open-Meteo, ${conditions.observed} KST): ${w?.en}, ${conditions.temperature.toFixed(1)}°C, cloud ${conditions.cloudCover}%, visibility ${(conditions.visibility/1000).toFixed(1)} km${conditions.pm25!=null?`, PM2.5 ${conditions.pm25.toFixed(0)} µg/m³ (${dust?.en})`:''}.`:t('Seoul time. Live weather unavailable; using the astronomical sun only.');}
function applyLighting(){
 const live=lightMode==='live',now=clockAt(params.get('hour')),sp=solarPosition(now);
 const altitude=live?sp.altitude:lightMode==='day'?52:-10;atmos=atmosphere(altitude,live?conditions:null);night=atmos.night;boulevardFixtures?.setNight(night);setLandmarkNight(night);
 // The shadow-casting light is the sun by day and a high moon-like fill at night; never below 7°.
 const dir=new T.Vector3(...(live?sunDirection(sp.altitude,sp.azimuth):lightMode==='day'?sunDay.toArray():[-.5,.07,.35])).normalize();
 const shadowDir=dir.clone();if(night)shadowDir.set(-.45,.8,.4).normalize();else if(shadowDir.y<.12){shadowDir.y=.12;shadowDir.normalize();}
 sunOffset.copy(shadowDir).multiplyScalar(820);
 skyUniforms.sunPosition.value.copy(dir);skyUniforms.turbidity.value=live?atmos.turbidity:3;skyUniforms.rayleigh.value=live?(1.2+atmos.daylight*.6)*(1-.3*atmos.haze):1.5;skyUniforms.mieCoefficient.value=live?.005+.006*atmos.haze:.005;
 // Twilight uses the physical sky so the horizon glows where the sun actually sets; otherwise the HDR cloudscape.
 // Fine-dust days also use the physical sky: high turbidity washes the blue out to Seoul's familiar pale yellow-grey.
 const twilight=live&&altitude>-9&&altitude<8,veiled=live&&!twilight,wantProcedural=twilight&&atmos.overcast<.55;
 proceduralSky=wantProcedural;sky.visible=proceduralSky||!skyTexture;scene.background=proceduralSky||!skyTexture?null:skyTexture;
 // A sky fully covered by cloud is a flat grey dome matching the haze; the cloudscape photo would show blue sky.
 // Live daytime/night: a gradient dome whose horizon is exactly the fog colour, under a cloud deck that follows the live cloud cover.
 skyDome.mesh.visible=veiled||(twilight&&!wantProcedural);if(skyDome.mesh.visible&&!veiled){sky.visible=false;scene.background=null;skyDome.set(atmos.skyZenith,atmos.fogColor,atmos.sunColor,dir,0);}
 clouds.mesh.visible=live;if(live){const cover=(conditions?.cloudCover??15)/100,city=[.23,.21,.22];clouds.set(cover,dir,atmos.daylight>.05?atmos.sunColor:city,atmos.daylight>.05?[.55+.1*atmos.daylight,.57+.1*atmos.daylight,.62+.08*atmos.daylight].map(v=>v*(1-.35*atmos.overcast)):[.12,.11,.12],atmos.fogColor,atmos.daylight>.05?.55+.45*atmos.daylight*(1-.45*atmos.overcast):.6,conditions?.windSpeed?conditions.windSpeed/3.6:2);}if(veiled){sky.visible=false;scene.background=null;skyDome.set(atmos.skyZenith,atmos.fogColor,atmos.sunColor,dir,(1-atmos.overcast)*atmos.daylight);}
 (environmentScene.children[0] as Sky).material=sky.material;environment.dispose();environment=skyTexture&&!proceduralSky?environmentGenerator.fromEquirectangular(skyTexture):environmentGenerator.fromScene(environmentScene,.02,.1,100,{size:512});scene.environment=environment.texture;
 scene.environmentIntensity=lightMode==='day'&&skyTexture?1.05:skyTexture&&!proceduralSky?atmos.environmentIntensity:.2+.3*atmos.daylight;scene.backgroundIntensity=lightMode==='day'?1.45:atmos.backgroundIntensity;
 const fog=scene.fog as T.Fog;fog.color.setRGB(atmos.fogColor[0],atmos.fogColor[1],atmos.fogColor[2],T.SRGBColorSpace);fog.near=live?atmos.fogNear:2200;fog.far=live?atmos.fogFar:10000;
 sun.color.setRGB(atmos.sunColor[0],atmos.sunColor[1],atmos.sunColor[2],T.SRGBColorSpace);sun.intensity=lightMode==='day'?4.2:lightMode==='evening'?.16:atmos.sunIntensity;
 ambient.intensity=lightMode==='day'?1.45:lightMode==='evening'?.3:atmos.ambient;renderer.toneMappingExposure=lightMode==='live'?atmos.exposure:night?1:.68;
 weatherFx.set(live?atmos.precipitation:'none',atmos.precipitationRate);setRoadWetness(live?atmos.wetness:0,live?atmos.snowCover:0,live&&atmos.precipitation==='rain'?atmos.precipitationRate:0);groundSeason.snow.value=live?atmos.snowCover:0;worldStyle.snow.value=live?atmos.snowCover:0;setRoofSnow(live?atmos.snowCover:0);
 document.body.classList.toggle('night',night);showLightLabel();lastLighting=performance.now();}
function showLightLabel(){
 const live=lightMode==='live',night=lightMode==='evening';
 $('lighting').innerHTML=`${live?'◉':night?'☾︎':'☀︎'} <span>${t(live?'Live Seoul':night?'Evening':'Daylight')}</span>`;
 $('lighting').title=t('Lighting: Live Seoul (real sun, weather and fine dust) → Daylight → Evening');updateLiveChip();}
async function refreshConditions(){lastWeatherFetch=performance.now();const c=await fetchSeoulConditions();conditions=overrideConditions(params.get('weather'),c||conditions);applyLighting();}
// ?month=1..12 previews another season (default: the current month in Seoul).
const viewMonth=(m=>m>=1&&m<=12?m:seoulMonth(new Date()))(Math.round(Number(params.get('month'))));setSeason(viewMonth);setFoliageSeason(viewMonth);
$('lighting').onclick=()=>{lightMode=lightMode==='live'?'day':lightMode==='day'?'evening':'live';applyLighting();if(lightMode==='live'&&!conditions)void refreshConditions();canvas.focus();};
function press(code:string){
 if(paused||travelBusy||overview||!started)return;
 keys.press(code,mode==='car'?()=>pilot.manual():undefined);
}
window.addEventListener('keydown',e=>{if(life?.open||dialog.open||trips.open||($('city-atlas') as HTMLDialogElement).open)return;if(['Space','ArrowUp','ArrowDown','ArrowLeft','ArrowRight'].includes(e.code))e.preventDefault();if(e.code==='KeyV'&&!e.repeat&&!paused){keys.clear();life?.show();return;}
if(market&&mode==='foot'&&!paused&&e.code==='Space'){if(!e.repeat)market.act();return;}
if(e.code==='KeyG'){openTrips();return;}press(e.code);if(e.repeat)return;if(paused&&e.code!=='Escape')return;if(e.code==='KeyC')toggleCamera();if(e.code==='KeyM')setOverview(!overview);if(e.code==='KeyF')enterExit();if(e.code==='KeyE')interact();if(e.code==='KeyR')reset();if(e.code==='Escape')togglePause();});window.addEventListener('keyup',e=>keys.delete(e.code));window.addEventListener('blur',()=>{keys.clear();});document.addEventListener('visibilitychange',()=>{keys.clear();last=performance.now();accumulator=0;});
document.querySelectorAll<HTMLElement>('[data-key]').forEach(b=>{b.onpointerdown=e=>{e.preventDefault();b.setPointerCapture(e.pointerId);press(b.dataset.key!);};b.onpointerup=b.onpointercancel=b.onlostpointercapture=()=>keys.delete(b.dataset.key!);});$('touch-action').onclick=()=>{if(overview){setOverview(false);return;}const p=player(),goal=mission.phase==='pickup'?mission.pickup:mission.destination;if((mission.phase==='pickup'||mission.phase==='deliver')&&mode==='foot'&&Math.hypot(p.x-goal.x,p.z-goal.z)<10)interact();else enterExit();};
window.addEventListener('resize',()=>{camera.aspect=innerWidth/innerHeight;camera.updateProjectionMatrix();renderer.setSize(innerWidth,innerHeight);rendering.resize();});
function tick(dt:number){if(life?.open||paused||dialog.open||trips.open||($('city-atlas') as HTMLDialogElement).open||travelBusy||(stream&&!stream.ready(player()))||!started)return;if(overview)return;mission.tick(dt);const forward=Number(keys.has('KeyW')||keys.has('ArrowUp'))-Number(keys.has('KeyS')||keys.has('ArrowDown')),turn=Number(keys.has('KeyD')||keys.has('ArrowRight'))-Number(keys.has('KeyA')||keys.has('ArrowLeft'));
 if(mode==='car'){const before={...state},parkedCircles=parkedCars?.circles(state)||[];const control=pilot.input(state,{throttle:forward,steer:turn,brake:keys.brake()},dt,pilot.route?[...traffic?.circles(-1,state)??[],...parkedCircles,...ambientCars.hazards(state)]:[],ambientCars.time);
 openRoads.update(function*(){yield* data.roads;if(stream)for(const t of stream.loaded.values())yield* t.data.roads;},state,`${stream?.nearRevision}:${Math.round(state.x/120)}:${Math.round(state.z/120)}`);
 const bodies=[...(traffic?.agents.filter(a=>a.active&&Math.hypot(a.pose.x-state.x,a.pose.z-state.z)<20).flatMap(a=>bodyCircles(a.pose,a.bus))??[]),...ambientCars.cars.filter(c=>Math.hypot(c.x-state.x,c.z-state.z)<20&&!ambientCars.apart(c)).flatMap(c=>bodyCircles(c,!!c.bus)),...parkedCars?.bodies(state)??[]];
 const inWay=inTheWay(state,bodies);
 let hit=advance(state,control,dt,[],p=>!!tunnels?.wall(p,surfaceY,openRoads)||earth(p.x,p.z)-surfaceY<=3&&blocked(p,1.7,colliders)&&!openRoads.has(p)||blocked(p,1.7,[terraceVehicleBarrier,heritageCourt])||circlesOverlap(bodyCircles(p),inWay),lightMode!=="live"?1:atmos.precipitation==="rain"?.8:atmos.precipitation==="snow"?.6:1);if(stream&&!stream.valid(state)){Object.assign(state,before,{speed:0});hit=true;}const dx=state.x-before.x,dz=state.z-before.z;pilot.record(hit,Math.hypot(dx,dz),Math.abs(before.speed));
  playerWheels.advance(Math.hypot(dx,dz)*Math.sign(dx*Math.sin(state.yaw)-dz*Math.cos(state.yaw)),state.yaw-before.yaw);
  if(hit&&performance.now()>hitCooldown){toast(state.x<=BOUNDS.minX+5||state.x>=BOUNDS.maxX-5||state.z<=BOUNDS.minZ+5||state.z>=BOUNDS.maxZ-5?'Edge of the mapped city. Turn back or press R.':'Easy there. Reverse to get clear.');hitCooldown=performance.now()+3000;}}
 else{const dx=turn*4.8*dt,dz=-forward*4.8*dt;const length=Math.hypot(dx,dz),scale=length>4.8*dt?1/Math.SQRT2:1;let p={x:foot.x+dx*scale,z:foot.z};if(p.x>BOUNDS.minX&&p.x<BOUNDS.maxX&&(!stream||stream.valid(p,.45))&&!blocked(p,.45,colliders)&&!circlesOverlap([{...p,radius:.45}],vehicleCircles(state))&&(!traffic||traffic.clear(p,.45)))foot.x=p.x;p={x:foot.x,z:foot.z+dz*scale};if(p.z>BOUNDS.minZ&&p.z<BOUNDS.maxZ&&(!stream||stream.valid(p,.45))&&!blocked(p,.45,colliders)&&!circlesOverlap([{...p,radius:.45}],vehicleCircles(state))&&(!traffic||traffic.clear(p,.45)))foot.z=p.z;const focus=market?.face(foot);
 if(focus!==undefined&&(!length||market?.status().throwing))foot.yaw=focus;
 else if(length)foot.yaw=market&&Math.abs(foot.z-row)<10?0:Math.atan2(dx,-dz);}
 if(traffic&&trafficView){const t=performance.now();const external=[...vehicleCircles(state),...(mode==='foot'?[{...foot,radius:.45}]:[])];traffic.tick(dt,external,p=>Math.hypot(p.x-player().x,p.z-player().z)<85||trafficView!.visible(p,camera),p=>!stream||stream.valid(p,1.4),mode==='car'?bodyCircles(state):external);trafficCpuMs=performance.now()-t;}
}
const mini=$<HTMLCanvasElement>('minimap'),ctx=mini.getContext('2d')!;
const miniBase=document.createElement('canvas');miniBase.width=700;miniBase.height=900;
function buildMinimap(){const c=miniBase.getContext('2d')!;c.fillStyle='#e5e9d9';c.fillRect(0,0,700,900);c.translate(350,450);c.scale(.5,.5);c.fillStyle='#c6cebb';for(const b of data.buildings){c.beginPath();b.ring.forEach((v,i)=>i?c.lineTo(v[0],v[1]):c.moveTo(v[0],v[1]));for(const h of b.holes||[]){h.forEach((v,i)=>i?c.lineTo(v[0],v[1]):c.moveTo(v[0],v[1]));c.closePath();}c.fill('evenodd');}for(const r of data.roads){if(r.width<5)continue;c.strokeStyle='#fbfcf1';c.lineWidth=r.width;c.beginPath();r.points.forEach((v,i)=>i?c.lineTo(v[0],v[1]):c.moveTo(v[0],v[1]));c.stroke();}}
function minimap(){if(!data)return;const w=mini.width,h=mini.height,scale=.23,p=player();ctx.fillStyle='#e5e9d9';ctx.fillRect(0,0,w,h);ctx.save();ctx.translate(w/2-p.x*scale,h/2-p.z*scale);ctx.scale(scale,scale);if(stream)for(const tile of stream.loaded.values()){const [x,z,x1,z1]=tile.data.bounds;if(tile.preview)ctx.drawImage(tile.preview,x,z,x1-x,z1-z);}ctx.drawImage(miniBase,-700,-900,1400,1800);
 if(pilot.route){ctx.strokeStyle='#0066ee';ctx.lineWidth=16;ctx.beginPath();const a=pilot.route.points;
 for(let i=pilot.index;i<a.length&&i<pilot.index+850;i++)ctx.lineTo(a[i][0],a[i][1]);ctx.stroke();}if(driveActive&&driveRoute){ctx.strokeStyle='#2587a4';ctx.lineWidth=8;ctx.beginPath();driveRoute.points.forEach((q,i)=>i?ctx.lineTo(q[0],q[1]):ctx.moveTo(q[0],q[1]));ctx.stroke();const end=driveRoute.points.at(-1)!;ctx.fillStyle='#2587a4';ctx.beginPath();ctx.arc(end[0],end[1],11,0,Math.PI*2);ctx.fill();}if(pin.visible){if(corridorData&&performance.now()>guideAt){guideAt=performance.now()+700;guide=mode==='car'?corridorGuide(corridorData,{...p,yaw:state.yaw},pin.position):undefined;}ctx.strokeStyle='#e09a34';ctx.lineWidth=5;ctx.setLineDash([]);if(guide){ctx.beginPath();guide.forEach((q,i)=>i?ctx.lineTo(q[0],q[1]):ctx.moveTo(q[0],q[1]));ctx.stroke();}ctx.setLineDash([8,8]);ctx.lineWidth=2;ctx.beginPath();const end=guide?.at(-1);ctx.moveTo(end?end[0]:p.x,end?end[1]:p.z);ctx.lineTo(pin.position.x,pin.position.z);ctx.stroke();ctx.setLineDash([]);ctx.fillStyle='#d79632';ctx.beginPath();ctx.arc(pin.position.x,pin.position.z,14,0,Math.PI*2);ctx.fill();}life?.drawTransit(ctx);ctx.fillStyle='#c49a47';ctx.fillRect(state.x-5,state.z-8,10,16);ctx.restore();ctx.save();ctx.translate(w/2,h/2);ctx.rotate(mode==='car'?state.yaw:foot.yaw);ctx.fillStyle='#244b40';ctx.strokeStyle='#faffed';ctx.lineWidth=2;ctx.beginPath();ctx.moveTo(0,-8);ctx.lineTo(6,6);ctx.lineTo(0,3);ctx.lineTo(-6,6);ctx.closePath();ctx.fill();ctx.stroke();ctx.restore();}
/** Metres of city that must be there before play begins, and before a new place is opened. */
let arrivedUntil=0;
const START_RADIUS=350,TRAVEL_RADIUS=600;
let frame=0,frameAverage=16.7,maxFrameMs=0,boundsRevision=-1,loadedBounds:number[][]=[];const desired=new T.Vector3(),target=new T.Vector3(),anchor=new T.Vector3(),projected=new T.Vector3();
const pedestrians=new SidewalkPeople(scene),jongnoPlanting=new JongnoPlanting(scene);
let sidewalkRevision=-1,sidewalkTiles:object[]=[];
let walkZone='',footPhase=0,footStride=0;const lastFoot={x:0,z:0};
function prepareSidewalkLife(){
 if(!stream||!terrain||!data)return;
 const p=player();
 if(Math.abs(p.x)>240||p.z< -290||p.z>685){
  const zone=stream.nearRevision+':'+Math.round(p.x/70)+':'+Math.round(p.z/70);
  if(walkZone===zone)return;
  walkZone=zone;sidewalkRevision=-1;sidewalkTiles=[];
  const obstacles=stream.nearby(p,260);
  const paths=[...stream.loaded.values()].flatMap(t=>t.data.walks??[]).filter(([x,z])=>Math.hypot(x-p.x,z-p.z)<240)
    .filter(([x,z,u,v])=>![0,.25,.5,.75,1].some(f=>blocked({x:x+(u-x)*f,z:z+(v-z)*f},.23,obstacles)));
  pedestrians.set(paths.map(([x,z,u,v,seed])=>({a:{x,z},b:{x:u,z:v},length:Math.hypot(u-x,v-z),seed,surveyed:true,street:true})));
  return;
 }
 walkZone='';
 if(sidewalkRevision===stream.revision)return;
 sidewalkRevision=stream.revision;
 const relevant=[...stream.loaded.values()].filter(t=>{
  const [x,z,xx,zz]=t.data.bounds;
  return x<178&&xx> -178&&z<640&&zz> -240;
 });
 if(!boulevardFixtures){
  const coreTiles=['0_0','-1_0','0_-1','-1_-1'].flatMap(key=>stream!.loaded.get(key)??[]);
  if(coreTiles.length===4){
   const roads=[...data.roads,...coreTiles.flatMap(t=>t.data.renderRoads??t.data.roads)];
   const obstacles=[...coreColliders,...coreTiles.flatMap(t=>t.colliders)].filter(b=>b.maxX> -65&&b.minX<65&&b.maxZ> -130&&b.minZ<430);
   boulevardFixtures=makeBoulevardFixtures(roads,obstacles);scene.add(nearCentre(boulevardFixtures.group,1800));
   nightLighting.setBoulevard(boulevardFixtures.lamps);boulevardFixtures.setNight(night);
  }
 }
 if(relevant.length===sidewalkTiles.length&&relevant.every(t=>sidewalkTiles.includes(t)))return;
 sidewalkTiles=relevant;
 const trees=stream.trees.placements;
 const beds=relevant.flatMap(t=>t.data.areas.filter(a=>['grass','garden','scrub'].includes(a.kind)).map(a=>({
  ...obstacle(a.ring.map(([x,z])=>({x,z}))),holes:a.holes?.map(r=>r.map(([x,z])=>({x,z})))
 }))).filter(a=>a.minX<178&&a.maxX> -178&&a.minZ<640&&a.maxZ> -240);
 pedestrians.set(sidewalkWalks(data.roads,[...beds,...coreColliders,...stream.nearby({x:0,z:220},420)],trees));
 jongnoPlanting.rebuild(trees,(x,z)=>terrain!.height(x,z));

}
const seat=new DriverSeat(scene);camera.layers.enable(SEAT_LAYER);
let dragging:{id:number;x:number;y:number}|undefined;
canvas.addEventListener('pointerdown',e=>{if(seat.object.visible)dragging={id:e.pointerId,x:e.clientX,y:e.clientY};});
addEventListener('pointermove',e=>{if(!dragging||e.pointerId!==dragging.id)return;seat.turnHead(e.clientX-dragging.x,e.clientY-dragging.y);dragging.x=e.clientX;dragging.y=e.clientY;});
for(const end of ['pointerup','pointercancel'] as const)addEventListener(end,e=>{if(dragging?.id===e.pointerId){dragging=undefined;seat.releaseHead();}});
/** Seat, instruments and camera for the view from behind the wheel. The outside of the car is hidden meanwhile. */
function updateSeat(now:number,dt:number){
 const on=seated&&seat.ready&&mode==='car'&&!overview,chassis=car.userData.chassis as T.Group,fov=on?seatFov(camera.aspect):58;
 if(chassis.visible===on)document.body.classList.toggle('seated',on);
 chassis.visible=!on;for(const w of car.userData.wheels as T.Group[])w.visible=!on;
 if(Math.abs(camera.fov-fov)>.01){camera.fov=fov;if(!overview)camera.near=on?.1:.15;camera.updateProjectionMatrix();}
 if(!on){seat.hide();return;}
 const live=lightMode==='live',gas=keys.has('KeyW')||keys.has('ArrowUp')?1:0;let place='Seoul',best=Infinity;
 for(const d of stream?.atlas.districts??[]){const q=(d.center[0]-state.x)**2+(d.center[1]-state.z)**2;if(q<best){best=q;place=d.name;}}
 seat.place(car,chassis,camera,{dt:paused?0:dt,speed:state.speed,steering:state.steering??0,pedal:gas,rain:live&&atmos.precipitation==='rain'?Math.max(.25,atmos.precipitationRate):0,day:lightMode==='day'?1:live?atmos.daylight:.12,x:state.x,z:state.z,yaw:state.yaw,place,
  roads:seatRoads(),route:pilot.route?pilot.route.points.slice(pilot.index,pilot.index+400):driveActive&&driveRoute?driveRoute.points.map(q=>[q[0],q[1]]):guide},now);
}
/** Roads around the car for the sat-nav, gathered again as it moves on. City tiles carry the registered limits. */
let seatNear:Road[]=[],seatKey='';
function seatRoads(){const key=`${stream?.nearRevision}:${Math.round(state.x/60)}:${Math.round(state.z/60)}`;
 if(key!==seatKey){seatKey=key;seatNear=(stream?.loaded.size?[...stream.loaded.values()].flatMap(t=>t.data.roads):data?.roads??[]).filter(r=>r.points.some((p,i)=>{const q=r.points[Math.max(0,i-1)];return Math.max(p[0],q[0])>state.x-260&&Math.min(p[0],q[0])<state.x+260&&Math.max(p[1],q[1])>state.z-260&&Math.min(p[1],q[1])<state.z+260;}));}
 return seatNear;}
const camAt=new T.Vector3();
function animate(now:number){requestAnimationFrame(animate);if(stream){const p=player();stream.focusTrees(p);if(!travelBusy)stream.follow(p,motion(),now);if(tunnels){tunnelView!.update(p);updateGroundCut(tunnels,p,earth);}colliders=[...coreColliders.filter(o=>o.maxX>p.x-100&&o.minX<p.x+100&&o.maxZ>p.z-100&&o.minZ<p.z+100),...stream.nearby(p)];const lead=mode==='car'&&!overview?70:0;aimShadow(sun,shadowCentre.set(p.x+Math.sin(state.yaw)*lead,elevation(p),p.z-Math.cos(state.yaw)*lead),sunOffset);distantShadow.update(shadowCentre.set(p.x,elevation(p),p.z),sunOffset,stream.revision,now);if(!streamBusy)cityHeights.update(p.x,p.z,stream.midRevision,function*(){yield* data.buildings;for(const t of stream!.loaded.values())yield* t.data.buildings;},(x,z)=>terrain?.height(x,z)??0);streetLighting.update(renderer,sunOffset,overview?0:lightMode==='day'?1:lightMode==='evening'?.35:.35+.65*atmos.daylight,(x,z)=>terrain?.height(x,z)??0);}maxFrameMs=Math.max(maxFrameMs,now-last);if(started&&!paused&&!dialog.open&&!overview&&!travelBusy&&!streamBusy&&!document.hidden)frameHistory.add(now-last);if(started&&!streamBusy&&!paused&&rendering.quality.frame(now-last))rendering.resize();const dt=Math.min((now-last)/1000,.1);last=now;frameAverage=frameAverage*.95+dt*1000*.05;accumulator+=dt;while(accumulator>=1/60){tick(1/60);accumulator-=1/60;}
 updateCarReflection(state.x,state.z,atmos.daylight*(1-atmos.overcast*.7));
 updateCarContact(carContact,state.x,state.z,state.yaw,(x,z)=>elevation({x,z}));carContact.visible=!overview;
 car.position.set(state.x,elevation(state)+roadSurfaceLift(state.x,state.z),state.z);const forward={x:Math.sin(state.yaw),z:-Math.cos(state.yaw)},right={x:Math.cos(state.yaw),z:Math.sin(state.yaw)};const level=elevation(state),under=(x:number,z:number)=>{const y=elevation({x,z});return Math.abs(y-level)>1?level:y;},pitch=Math.atan2(under(state.x+forward.x*2,state.z+forward.z*2)-under(state.x-forward.x*2,state.z-forward.z*2),4),roll=Math.atan2(under(state.x+right.x,state.z+right.z)-under(state.x-right.x,state.z-right.z),2);const activeMotion=started&&!paused&&!overview&&!dialog.open&&!streamBusy&&!travelBusy;
 const accel=activeMotion&&dt>0?Math.max(-11,Math.min(6,(state.speed-previousSpeed)/dt)):0;previousSpeed=state.speed;
 const lateral=activeMotion?state.speed*state.speed/2.85*Math.tan(state.steering??0):0;
 bodyPitch+=(accel*.003-bodyPitch)*(1-Math.exp(-dt*6));bodyRoll+=(Math.max(-5.5,Math.min(5.5,lateral))*.006-bodyRoll)*(1-Math.exp(-dt*7));
 car.rotation.set(pitch,-state.yaw,roll,'YXZ');
 (car.userData.chassis as T.Group).rotation.set(bodyPitch,0,bodyRoll,'YXZ');
 const playerBase=sedanAxles.rear-sedanAxles.front;
 (car.userData.wheels as T.Group[]).forEach((wheel,i)=>{
  wheel.rotation.y=wheel.userData.front?-wheelSteer(Math.tan(state.steering??0)/2.85,wheel.position.x,playerBase):0;
  wheel.children[0].rotation.x=playerWheels.spin[i];
 });
 (car.userData.brakeMaterial as T.MeshStandardMaterial).emissiveIntensity=activeMotion&&(keys.has('Space')||(keys.has('KeyS')||keys.has('ArrowDown'))&&state.speed>0||(keys.has('KeyW')||keys.has('ArrowUp'))&&state.speed<0)?1.5:.12;
 person.position.set(foot.x,streetscape?.walkingHeight(foot.x,foot.z)??elevation(foot)+(Math.abs(foot.x)>240||foot.z< -290||foot.z>685?.037:.3),foot.z);person.rotation.y=-foot.yaw;
 {const moved=Math.min(.3,Math.hypot(foot.x-lastFoot.x,foot.z-lastFoot.z)),drawn=pedestrians.citizens.ready;lastFoot.x=foot.x;lastFoot.z=foot.z;footPhase+=moved*.62;footStride+=((moved>.001?1:0)-footStride)*(1-Math.exp(-dt*9));
  for(const part of person.children)part.visible=!drawn;pedestrians.player=drawn&&person.visible?{x:foot.x,y:person.position.y,z:foot.z,yaw:-foot.yaw,phase:footPhase,blend:footStride}:undefined;}
 if(!overview){const p=player(),yaw=mode==='car'?state.yaw:foot.yaw,dist=mode==='car'?(elevated?32:innerWidth<600?9.4:8.8+Math.abs(state.speed)*.07):5;desired.set(p.x-Math.sin(yaw)*dist,elevation(p)+(mode==='car'?(elevated?24:3.05):2.8),p.z+Math.cos(yaw)*dist);
  // Shorten the chase arm when a following car would fill the bottom of the frame.
  if(mode==='car'&&!elevated&&!hood){
   let arm=dist;
   const check=(q:Point,bus:boolean)=>{
    const dx=q.x-p.x,dz=q.z-p.z,back=-dx*Math.sin(yaw)+dz*Math.cos(yaw);
    if(back>2&&back<dist+6&&Math.abs(dx*Math.cos(yaw)+dz*Math.sin(yaw))<(bus?2.2:1.75))
     arm=Math.min(arm,Math.max(innerWidth<600?7.9:6.8,back-(bus?3.8:1)));
   };
   for(const a of traffic?.agents??[])if(a.active)check(a.pose,a.bus);
   for(const c of ambientCars.cars)if(Math.abs(c.x-p.x)<20&&Math.abs(c.z-p.z)<20&&!ambientCars.apart(c))check(c,!!c.bus);
   desired.x=p.x-Math.sin(yaw)*arm;desired.z=p.z+Math.cos(yaw)*arm;
   if(innerWidth<600)desired.y+=.5;
  }
  // In a cutting or bore the camera stays between the walls and under the ceiling.
  const bore=tunnels?.at(p.x,p.z,.3).find(s=>Math.abs(s.floor-surfaceY)<2&&s.depth>1);
  if(bore){for(let k=0;k<12&&!tunnels!.at(desired.x,desired.z,-.5).some(s=>Math.abs(s.floor-surfaceY)<2.5);k++)desired.lerp(camAt.set(p.x,desired.y,p.z),.12);const here=tunnels!.at(desired.x,desired.z,.3).find(s=>Math.abs(s.floor-surfaceY)<2.5);if(here?.covered)desired.y=Math.min(desired.y,here.ceiling-.45);}
  else desired.y=Math.max(desired.y,elevation(desired)+1.2);target.set(p.x+Math.sin(yaw)*5,elevation(p)+(mode==='car'&&!elevated&&innerWidth<600?1.05:2.1),p.z-Math.cos(yaw)*5);anchor.set(p.x,elevation(p)+2.1,p.z);const fraction=cameraFraction(anchor,desired,colliders);desired.lerpVectors(anchor,desired,fraction);camera.position.lerp(desired,1-Math.exp(-dt*5));if(!bore)camera.position.y=Math.max(camera.position.y,elevation(camera.position)+1.2);const safe=cameraFraction(anchor,camera.position,colliders);if(safe<1)camera.position.lerpVectors(anchor,camera.position,safe);camera.lookAt(target);
 if((hood||seated&&!seat.ready)&&mode==='car'){
  const sx=Math.sin(yaw),sz=-Math.cos(yaw),y=elevation(p)+1.54;
  camera.position.set(p.x+sx*.94,y,p.z+sz*.94);
  camera.lookAt(p.x+sx*14,y-.53+Math.sin(pitch)*14,p.z+sz*14);
 }
 }else controls.update();
 updateSeat(now,dt);
 // Use the capture viewpoint for traffic detail and rendering in the same frame.
 if(debugCam){camera.position.set(debugCam[0],debugCam[1],debugCam[2]);camera.lookAt(debugCam[3],debugCam[4],debugCam[5]);}
 audio.update(state.speed,started&&mode==='car'&&!paused&&!dialog.open&&!overview);
 prepareSidewalkLife();
 const walkGround=(x:number,z:number)=>ground({x,z}),paving=(x:number,z:number)=>streetscape?.walkingHeight(x,z);
 const boarders=trafficView?.boarding.riders(camera.position,walkGround,paving);
 pedestrians.update(!paused&&!overview?Math.min(.1,dt):0,player(),walkGround,!overview,paving,boarders,lightMode==='live'&&atmos.precipitation==='rain');
 trafficView?.update((x,z)=>ground({x,z}),camera.position);syncBridges();
 {const p=player();surfaceY=elevation(p);if(bridges.deck(p.x,p.z)!==undefined)preferDeckUntil=0;}
 life?.update(player());
 market?.update(foot,mode==='foot'&&!overview&&!paused&&!life?.open,now);
 if(stream){const p=player(),k=`${stream.midRevision}:${Math.round(p.x/200)}:${Math.round(p.z/200)}`;if(k!==ambientKey){ambientKey=k;ambientCars.setRoads([...Array.from(stream.loaded.values()).flatMap(t=>t.data.roads),...tunnels?.roads??[]],p,650,[p]);if(performance.now()<arrivedUntil)ambientCars.clearAround(p,14);}ambientCars.untangle=pilot.auto&&pilot.patience>16;if(!life?.open&&!paused&&!overview)ambientCars.tick(Math.min(.05,dt),[player(),...(mode==='foot'?[state]:[]),...(traffic?.agents.filter(a=>a.active).map(a=>a.pose)||[])],mode==='car'?pilot.claim(state):[]);streetDetails?.setTime(ambientCars.time);ambientView??=new AmbientTrafficView(ambientCars,scene);ambientView.eye.copy(camera.position);ambientView.update((x,z,road)=>road.bridge?bridges.laneDeck(x,z,road)??earth(x,z):tunnels?.wayFloor(x,z,road.id)??earth(x,z));}
 if(!paused)subway?.tick(Math.min(.1,dt),player());
 diamond.rotation.y=now*.001;diamond.position.y=9+Math.sin(now*.002)*.65;ring.scale.setScalar(1+Math.sin(now*.003)*.06);
 if(frame++%5===0){refreshTrip();if(data&&stream&&!streamBusy){const p=player(),revision=stream.nearRevision,needsArchitecture=architecture?.needsUpdate(p.x,p.z,revision),needsStreets=streetDetails?.needsUpdate(p.x,p.z,revision),needsPaving=streetscape?.needsUpdate(p.x,p.z,revision);if(parkedCars?.needsUpdate(p.x,p.z,revision))parkedCars.update(p.x,p.z,[...data.roads,...Array.from(stream.loaded.values()).flatMap(t=>t.data.roads)],revision);if(needsArchitecture||needsStreets||needsPaving){const {roads,buildings}=nearbyStreetData(stream);if(needsArchitecture)architecture!.update(p.x,p.z,buildings,roads,revision);else if(needsStreets)streetDetails!.update(p.x,p.z,roads,revision,colliders,[...stream.loaded.values()].flatMap(t=>t.data.zebras??[]));else if(needsPaving){streetscape!.update(p.x,p.z,roads,buildings,revision);stream.trees.setPaving(treePaving);}}}$('stream-status').textContent=t(!stream||stream.ready(player())?'':stream.errors.size?'Map connection lost. Retrying…':'Opening nearby streets…');if(driveActive&&driveRoute){const progress=updateDriveProgress(driveRoute,player(),driveCheckpoint,state.speed,mode==='car'&&!overview&&!paused);driveCheckpoint=progress.checkpoint;
 $('mission-distance').textContent=!progress.clearOfBar?t('Past the stop line · Rejoin the marked approach'):progress.distance>8?t('Return to the blue route'):`${Math.ceil(progress.remaining)} m · ${t(driveCheckpoint>driveRoute.length-20?'Stop behind the white line':'Sejong-daero northbound')}`;
 $('mission-time').textContent=t('GWANGHWAMUN DRIVE');$('drive-status').textContent=`${t('Gwanghwamun')} · ${$('mission-distance').textContent}${mode==='foot'?(korean?' · 차로 돌아가세요':' · Return to your car'):''}`;
 if(progress.arrived){driveActive=false;label('mission-title','Arrived at Gwanghwamun');label('mission-copy','The palace is ahead. Press F to step out, or keep exploring Seoul.');label('mission-distance','ROUTE COMPLETE');label('drive-status','Arrived at Gwanghwamun · Press F to explore the square.');toast('Gwanghwamun drive complete.',5);}}
 const near=pin.visible&&Math.hypot(player().x-pin.position.x,player().z-pin.position.z)<10;$('touch-action').textContent=t(overview?'Street view':mode==='car'?'Exit car':near?(mission.phase==='pickup'?'Collect package':'Deliver package'):'Enter car');$('coordinates').textContent=`${t('SEOUL, SOUTH KOREA')} ${(37.574-player().z/111320).toFixed(4)}° N · ${(126.977+player().x/(111320*Math.cos(37.574*Math.PI/180))).toFixed(4)}° E`;minimap();$('speed').textContent=Math.round(Math.abs(state.speed)*3.6).toString().padStart(2,'0');$('gear').textContent=Math.abs(state.speed)<.2?'P':state.speed<0?'R':'D';if(pin.visible){const p=player();$('mission-distance').textContent=korean?`${mission.phase==='pickup'?'수령지':'배달지'}까지 ${Math.round(Math.hypot(p.x-pin.position.x,p.z-pin.position.z))}m`:`${Math.round(Math.hypot(p.x-pin.position.x,p.z-pin.position.z))} m to ${mission.phase==='pickup'?'pickup':'delivery'}`;$('mission-time').textContent=`${Math.floor(mission.elapsed/60)}:${Math.floor(mission.elapsed%60).toString().padStart(2,'0')}`;}for(const {el,l} of labelEls){projected.set(l.x,l.height,l.z).project(camera);const visible=overview&&projected.z<1&&Math.abs(projected.x)<.9&&Math.abs(projected.y)<.9;el.style.display=visible?'flex':'none';el.style.left=`${(projected.x*.5+.5)*innerWidth}px`;el.style.top=`${(-projected.y*.5+.5)*innerHeight}px`;}
 // Read-only runtime state supports diagnostics without bypassing player controls.
 canvas.dataset.state=JSON.stringify({ready:!!data,mode,overview,paused,mission:mission.phase,x:+player().x.toFixed(2),z:+player().z.toFixed(2),speed:+state.speed.toFixed(2),geometries:renderer.info.memory.geometries,textures:renderer.info.memory.textures,drawCalls:renderer.info.render.calls,reflectionPasses:rendering.wetRoad.draws,triangles:renderer.info.render.triangles,tiles:stream?.loaded.size,tile:stream?tileKey(player()):null,streamReady:stream?.ready(player()),streamErrors:stream?Array.from(stream.errors.keys()):[],elevation:elevation(player()),streamBusy,frameMs:+frameAverage.toFixed(1),maxFrameMs:+maxFrameMs.toFixed(1),detailBuildMs:architecture?.buildMs,streetBuildMs:streetDetails?.buildMs,pavingBuildMs:streetscape?.buildMs,workerBuildMs:stream?.workerBuildMs,tileUploadMs:stream?.uploadMs,frameStats:frameHistory.snapshot(),traffic:traffic?.agents.map(a=>({id:a.id,x:+a.pose.x.toFixed(2),z:+a.pose.z.toFixed(2),speed:+a.speed.toFixed(2),active:a.active})),trafficTime:traffic?.time,trafficCpuMs:+trafficCpuMs.toFixed(3),driveActive,driveCheckpoint:+driveCheckpoint.toFixed(1),steering:+(state.steering??0).toFixed(3),cameraMode:seated?'driver':elevated?'elevated':'chase',quality:rendering.quality.detailed?'high':'balanced'});}
 if(frame%30===0){const p=player(),d=Math.hypot(p.x,p.z);for(const [o,metres] of centreDetail)o.visible=overview||d<metres;}
 if(now>toastUntil)$('toast').classList.remove('visible');if(stream&&boundsRevision!==stream.revision){loadedBounds=Array.from(stream.loaded.values()).map(t=>t.data.bounds);boundsRevision=stream.revision;planting?.setTrees(stream.trees.placements);landscape?.setTiles(loadedBounds);skyline?.setTiles(loadedBounds);}{const pk=tileKey(player());if(pk!==poiKey){poiKey=pk;void pois.ensure(player().x,player().z).then(added=>{if(added&&architecture)architecture.revision=-1;});}}architecture?.pump();architecture?.setNight(night);if(landmarkGroup&&landmarkNight!==night){landmarkNight=night;landmarkGroup.userData.setNight?.(night);}worldStyle.time.value=traffic?.time||mission.elapsed;worldStyle.map.value=overview?1:0;worldStyle.night.value=night?1:0;if(night&&frame%3===0&&data){const roads=[...data.roads,...Array.from(stream?.loaded.values()||[]).flatMap(t=>t.data.roads)];nightLighting.shops=architecture?.shopLights??[];nightLighting.update(player(),roads,[state,...(traffic?.agents.filter(a=>a.active).map(a=>a.pose)||[])],stream?.nearRevision||0,night,surfaceY);}sky.position.copy(camera.position);skyDome.mesh.position.copy(camera.position);clouds.mesh.visible=lightMode==='live'&&!overview;if(clouds.mesh.visible)clouds.update(Math.min(.05,dt),camera.position);if(weatherFx.active&&!overview)weatherFx.update(Math.min(.05,dt),camera.position,(conditions?.windSpeed||0)/3.6);weatherFx.object.visible=!overview;if(now-lastLighting>30000)applyLighting();if(lightMode==='live'&&now-lastWeatherFetch>600000)void refreshConditions();seat.reflect(renderer,now,rendering.quality.detailed?90:200);rendering.render(overview,lightMode==='live'?filmStrength(atmos.wetness,atmos.snowCover):0,weatherFx.object);
}
let debugCam:number[]|null=null;
// On a district jump the distant building shell can appear for several frames before
// the detailed facade and kerb batches replace it. Prepare them under the travel gate.
async function prepareArrival(p:Point){
 if(!stream||!architecture||!streetscape||!streetDetails)return;
 const revision=stream.nearRevision,{roads,buildings}=nearbyStreetData(stream);
 if(await pois.ensure(p.x,p.z))architecture.revision=-1;
 architecture.update(p.x,p.z,buildings,roads,revision);
 streetscape.update(p.x,p.z,roads,buildings,revision);
 stream.trees.setPaving(treePaving);
 streetDetails.update(p.x,p.z,roads,revision,[...coreColliders,...stream.nearby(p)],[...stream.loaded.values()].flatMap(t=>t.data.zebras??[]));
 while(architecture.building){
  architecture.pump(8);
  if(architecture.building)await new Promise<void>(resolve=>requestAnimationFrame(()=>resolve()));
 }
}
function nearbyStreetData(city:CityStream){
 const tiles=[...city.loaded.values()];
 return {roads:[...data.roads,...tiles.flatMap(t=>t.data.renderRoads??t.data.roads)],
  buildings:[...data.buildings,...tiles.flatMap(t=>t.data.buildings)]};
}
/** Programs depend on where they draw, so they are compiled for the effects target the game renders into. */
async function compileForView(o:T.Object3D){
 const previous=renderer.getRenderTarget();renderer.setRenderTarget(rendering.composer.renderTarget2);
 const done=renderer.compileAsync(o,camera,scene);renderer.setRenderTarget(previous);await done;
}
onPrepare(async(o,textures)=>{const frame=()=>new Promise<void>(r=>requestAnimationFrame(()=>r()));await compileForView(o);for(const t of textures){renderer.initTexture(t);await frame();}});
async function init(){
 const cityData=municipal().catch(()=>undefined);
 // The older figures stand in only where the native people cannot be shown.
 void pedestrians.citizens.loaded.then(ok=>ok?undefined:loadCommuters()).catch(e=>console.warn('Using instanced pedestrians.',e));
 const busFaces=loadBusHeads().catch(e=>console.warn('Using simple bus faces.',e));
 requestMap(['./data/gwanghwamun.json','./data/wide/manifest.bin','./data/wide/terrain.bin','./data/seoul-corridor.json','./data/landmarks.json',...neighbourhood(state).filter(k=>tileDistance(k,state)<=START_RADIUS).map(k=>`./data/city/${k}.bin`)],[busFaces]);
 void pois.ensure(state.x,state.z).catch(()=>{});
 try{const response=await mapFile('./data/gwanghwamun.json');await busFaces;if(!response.ok)throw Error(`Map download failed (${response.status})`);data=await response.json();buildMinimap();const city=makeCity(data);planting=city.planting;forecourtHeight=city.forecourtHeight;colliders=worldColliders(data);coreColliders=colliders;scene.add(city.group);scene.add(makeAnchorRoofs(data.buildings));scene.add(nearCentre(makeKyoboFacade(data.buildings,data.roads),4500));scene.add(nearCentre(makeSejongFacades(data.buildings),4500));const identity=makeCorridorIdentity(data.buildings,coreColliders);scene.add(nearCentre(identity,1800));pedestrians.standing=identity.userData.visitors;
 const atlasResponse=await wideFile('manifest');if(!atlasResponse.ok)throw Error('Seoul map unavailable');atlasData=await atlasResponse.json();const terrainResponse=await wideFile('terrain');if(!terrainResponse.ok)throw Error('Elevation unavailable');terrain=new Terrain(await terrainResponse.json());scene.add(nearCentre(makeRouteRoadDetail(data.roads,(x,z)=>terrain!.height(x,z)),2600));scene.add(nearCentre(makeRoadDetails(data.roads,(x,z)=>terrain!.height(x,z),false,undefined,true),2600));addNativeLandmarks(city.group,data.buildings,terrain);stream=new CityStream(scene,atlasData!,terrain,data.roads,coreColliders,city.treeItems);stream.forest.setMonth(viewMonth,[]);architecture=new NearArchitecture(terrain,scene,pois);streetDetails=new StreetDetails(terrain,scene,ambientCars);parkedCars=new ParkedCars(scene,(x,z)=>terrain!.height(x,z));subway=new LiveSubway(terrain,scene);streetscape=new Streetscape(terrain,scene);landscape=makeLandscape(atlasData!,terrain);scene.add(landscape.mesh);void wideFile('tunnels').then(r=>r.ok?r.json():null).then((strips:Strip[]|null)=>{if(strips){tunnels=new Tunnels(strips,earth);tunnels.own=()=>pilot.level();tunnelView=new TunnelView(tunnels,scene,earth);ambientKey='';}}).catch(console.warn);void wideFile('horizon').then(r=>r.ok?r.json():null).then(h=>{if(h)scene.add(makeHorizon(h,atlasData!.bounds));}).catch(()=>{});await makeLandmarks(terrain).then(g=>{landmarkGroup=g;scene.add(g);}).catch(e=>console.warn('Landmark models unavailable; using mapped footprints.',e));void makeSkyline(terrain).then(s=>{skyline=s;s.setTiles(loadedBounds);scene.add(s.mesh);}).catch(e=>console.warn(e));const [minX,minZ,maxX,maxZ]=atlasData!.bounds;Object.assign(BOUNDS,{minX,minZ,maxX,maxZ});await stream.ensure(state,START_RADIUS);
 const openAtlas=setupAtlas(atlasData!,async(p,name)=>{if(travelBusy)throw Error('Travel already in progress');travelBusy=true;streamBusy=true;keys.clear();state.speed=0;const previous={...player()};try{await stream!.ensure(p,TRAVEL_RADIUS);const obs=[...coreColliders,...Array.from(stream!.loaded.values()).flatMap(t=>t.colliders)];p=name==='Gwanghwamun'?{...SPAWN}:safeRoadSpawn(Array.from(stream!.loaded.values()).flatMap(t=>t.data.roads),p,obs,q=>stream!.valid(q));await stream!.ensure(p,TRAVEL_RADIUS);if(traffic&&!traffic.clear(p,5)||circlesOverlap(vehicleCircles(p),ambientCars.circles(),.5))throw Error('Arrival lane is occupied. Please try again in a moment.');await prepareArrival(p);syncBridges();preferDeckUntil=0;surfaceY=p.deckLayer===undefined?tunnels?.floor(p.x,p.z)??earth(p.x,p.z):(bridges.deck(p.x,p.z,0,p.deckLayer)??ground(p));endNavigation();Object.assign(state,{x:p.x,z:p.z,yaw:p.yaw,speed:0,steering:0});driveActive=false;$('drive-status').hidden=true;mode='car';person.visible=false;if(!started)start();else setOverview(false);camera.position.set(p.x-Math.sin(p.yaw)*10,elevation(p)+4.2,p.z+Math.cos(p.yaw)*10);label('mission-title',name);label('district-name',name);label('mini-district',name);label('mission-copy','Explore the mapped streets. Open Seoul map to visit another district, or R to return to Gwanghwamun.');updateMode();toast(korean?`${t(name)}에 도착했습니다.`:`Welcome to ${name}.`,4);}catch(e){await stream!.ensure(previous,START_RADIUS).catch(()=>{});throw e;}finally{streamBusy=false;travelBusy=false;}});$('atlas-open').onclick=()=>{if(paused)return;if(streamBusy){toast('Opening nearby streets. Try again in a moment.');return;}keys.clear();state.speed=0;openAtlas();};if(blocked(state,1.7,colliders))throw Error('Starting point overlaps a building');
 const field=await cityData;
 if(field){
  ambientCars.municipal=field;ambientKey='';
  life=new CityLife(field,atlasData!,()=>ambientCars.refreshFlow(),visitMarket);
  $('city-life').addEventListener('close',()=>{keys.clear();canvas.focus()});
  $('city-open').addEventListener('click',()=>keys.clear());
 }else{$('city-open').hidden=true;console.warn('Municipal assets unavailable. Using simulated traffic.')}
 {const r=await mapFile('./data/seoul-corridor.json');if(r.ok){corridorData=await r.json() as CorridorData;streetDetails?.setPilotStops(corridorData);driveRoute=gwanghwamunRoute(corridorData);if(driveRoute)label('gwanghwamun-drive',()=>t('Gwanghwamun drive')+' · '+Math.round(driveRoute!.length)+' m');if(trafficEnabled){traffic=new Traffic(gwanghwamunTrafficData(corridorData),Number(params.get('seed')||17),carryOnAll(pilotLanes(corridorData,data.roads)));traffic.municipal=field;traffic.handover=a=>ambientCars.adopt(a.pose,a.speed,a.id,a.bus);// Give both signals time to develop a queue before the first playable frame.
 for(let batch=0;batch<12;batch++){
  for(let i=0;i<20;i++)traffic.tick(.1,[],()=>false,()=>true);
  await new Promise<void>(resolve=>requestAnimationFrame(()=>resolve()));
 }
 for(const a of traffic.agents)if(circlesOverlap(vehicleCircles(a.pose,a.bus),vehicleCircles(state),.7))a.active=false;trafficView=new TrafficView(traffic,scene,data.roads,coreColliders,(x,z)=>ground({x,z}));}}}
 if(capture){const p={...capture,speed:0};await stream.ensure(p,TRAVEL_RADIUS);const obs=[...coreColliders,...stream.nearby(p)];if(blocked(p,1.7,obs))throw Error('Capture pose is obstructed');Object.assign(state,p);if(traffic)for(const a of traffic.agents)if(circlesOverlap(vehicleCircles(a.pose,a.bus),vehicleCircles(state),.7))a.active=false;start();if(capture.camera==='overview')setOverview(true);}
 // Build the first block while the loading screen is visible. Compiling materials only
 // after the first turn caused a synchronous WebGL program query to stall the drive.
 $('load-message').textContent=t('Preparing nearby streets…');
 const first=player(),revision=stream.nearRevision,{roads,buildings}=nearbyStreetData(stream);
 await pois.ensure(first.x,first.z);
 architecture.update(first.x,first.z,buildings,roads,revision);
 while(architecture.building){architecture.pump(30);if(architecture.building)await new Promise<void>(r=>requestAnimationFrame(()=>r()));}
 streetDetails.update(first.x,first.z,roads,revision,[...coreColliders,...stream.nearby(first)]);
 streetscape.update(first.x,first.z,roads,buildings,revision);
 stream.trees.setPaving(treePaving);
 stream.focusTrees(first);prepareSidewalkLife();pedestrians.update(0,first,(x,z)=>ground({x,z}),!overview,(x,z)=>streetscape?.walkingHeight(x,z));
 // Vehicles join the scene on their first update, and must be there to be compiled.
 await loadFleet().catch(()=>{});trafficView?.update((x,z)=>ground({x,z}),new T.Vector3(first.x,2,first.z));
 await compileForView(scene);
 label('data-stats',()=>korean?`서울 전역 건물 외곽선 ${((atlasData?.counts.buildings||0)+data.buildings.length).toLocaleString()}개 · 출발 지역 건물 ${data.buildings.length.toLocaleString()}개 · 높이 또는 층수가 확인된 건물 ${((atlasData?.counts.knownHeights||0)+data.buildings.filter(b=>b.heightKnown).length).toLocaleString()}개 · OSM 기준일 ${data.timestamp.slice(0,10)}`:`${((atlasData?.counts.buildings||0)+data.buildings.length).toLocaleString()} mapped building footprints across Seoul); ${data.buildings.length.toLocaleString()} in the detailed starting area · ${(atlasData?.counts.knownHeights||0)+data.buildings.filter(b=>b.heightKnown).length} mapped heights or floor counts · OSM snapshot ${data.timestamp.slice(0,10)}.`);renderer.render(scene,camera);$('loading').style.opacity='0';setTimeout(()=>$('loading').remove(),800);updateMode();if(params.get('market')==='1')beginMarket();requestAnimationFrame(animate);nowPlayable();
 }catch(e){$('load-message').textContent=t(korean?'서울 지도를 불러오지 못했습니다. 새로고침해 주세요.':`Could not open Seoul: ${e instanceof Error?e.message:String(e)}. Please reload to retry.`);console.error(e);}}
const trips=$<HTMLDialogElement>('trips'),originSelect=$<HTMLSelectElement>('trip-from'),destSelect=$<HTMLSelectElement>('trip-to');
let lastFrom=0,lastTo=11;
type Directory={starts:Record<string,string>,ends:Record<string,string>,metres:Record<string,number>};
let directory:Directory|undefined;
async function routes(){
 if(!directory){
  const response=await fetch('./trips/index.json');
  if(!response.ok)throw Error('Route directory unavailable');
  directory=await response.json() as Directory;
 }
 return directory;
}
async function openTrips(){
 if(paused||travelBusy||trips.open)return;
 keys.clear();state.speed=0;
 try{
  const catalog=await routes();
  for(const [list,select] of [[catalog.starts,originSelect],[catalog.ends,destSelect]] as const){
   select.replaceChildren(...Object.entries(list).map(([key,label])=>new Option(t(label),key)));
  }
  originSelect.value=String(lastFrom);destSelect.value=String(lastTo);
  const distance=()=>{$('trip-length').textContent=(catalog.metres[originSelect.value+'-'+destSelect.value]/1000).toFixed(1)+' km';};
  originSelect.onchange=destSelect.onchange=distance;distance();trips.showModal();
 }catch{toast('Route directory unavailable. Try again.');}
}
async function startTrip(from=0,to=11,auto=true){
 if(paused||travelBusy||streamBusy||!stream||!data)throw Error('Wait for nearby streets to load.');
 const previous={...player()};travelBusy=true;streamBusy=true;keys.clear();state.speed=0;
 try{
  if(!Number.isInteger(from)||!Number.isInteger(to)||from<0||from>25||to<1||to>11)throw Error('Invalid route');
  const response=await fetch('./data/trips/'+from+'-'+to+'.bin');
  if(!response.ok)throw Error('Route unavailable.');
  const route=unpackTrip(await inflate(await response.arrayBuffer()));
  const [x,z]=route.points[0];await stream.ensure({x,z},START_RADIUS);
  const obs=[...coreColliders,...stream.nearby({x,z},90)];
  // Traffic and parked cars of the new place, not of the one just left.
  const near=[...stream.loaded.values()].flatMap(t=>t.data.roads);setNavigationLane(route.points);parkedCars?.update(x,z,[...data.roads,...near],stream.nearRevision);
  ambientCars.setRoads(near,{x,z});ambientCars.clearAround({x,z},14);arrivedUntil=performance.now()+8000;
  const parked=parkedCars?.circles({x,z})??[];
  let startAt:Vehicle|undefined;
  for(let i=0;i<Math.min(15,route.points.length-1);i++){
   const [x,z]=route.points[i],[nx,nz]=route.points[i+1],pose={x,z,yaw:Math.atan2(nx-x,z-nz),speed:0,steering:0};
   if(!stream.valid(pose)||blocked(pose,1.7,obs)||circlesOverlap(vehicleCircles(pose),parked,.25)||circlesOverlap(vehicleCircles(pose),ambientCars.circles(),.25))continue;
   startAt=pose;break;
  }
  if(!startAt)throw Error('Starting lane blocked. Choose another origin.');
  await prepareArrival(startAt);
  if(traffic)for(const a of traffic.agents)if(circlesOverlap(vehicleCircles(a.pose,a.bus),vehicleCircles(startAt),.7))a.active=false;
  syncBridges();preferDeckUntil=0;surfaceY=tunnels?.floor(startAt.x,startAt.z)??earth(startAt.x,startAt.z);
  Object.assign(state,startAt);mode='car';person.visible=false;car.visible=true;
  driveActive=false;$('drive-status').hidden=true;mission.phase='idle';updateMission();
  if(!started)start();else setOverview(false);
  camera.position.set(state.x-Math.sin(state.yaw)*10,elevation(state)+4.2,state.z+Math.cos(state.yaw)*10);
  label('district-name',route.from);label('mini-district',route.from);
  lastFrom=from;lastTo=to;pilot.begin(traffic?followShownLights(route,(p,id)=>traffic!.light(p,id)):route,auto);updateMode();refreshTrip();
  toast(auto?'Pilot on · steer or brake to take over':'Follow the blue line on the map',4);
  return pilot.result();
 }catch(e){setNavigationLane(pilot.route?.points);await stream.ensure(previous,START_RADIUS).catch(()=>{});throw e;}
 finally{streamBusy=false;travelBusy=false;canvas.focus();}
}
function setNavigationLane(points?:number[][]){
 parkedCars?.setRoute(points);
 openRoads.setRoute(points);
}
function endNavigation(){
 keys.clear();
 pilot.begin();
 setNavigationLane();
 refreshTrip();
}
function refreshTrip(){
 const r=pilot.route;
 $('route-bar').hidden=!r||overview;
 if(!r)return;
 $('route-name').textContent=t(r.to);
 $('route-cue').textContent=cueLabel(pilot.cue)+' · '+((r.length-pilot.metres)/1000).toFixed(2)+' km';
 $<HTMLProgressElement>('route-meter').value=pilot.metres/r.length;
 $('route-toggle').textContent=t(pilot.auto?'Take over':'AI drive');
 $<HTMLButtonElement>('route-toggle').disabled=pilot.arrived||mode!=='car'||pilot.offset>10;
}
$('route-open').onclick=$('pick-trip').onclick=openTrips;
$('trip-close').onclick=()=>trips.close();
for(const auto of [true,false])$(auto?'auto-trip':'drive-trip').onclick=()=>{
 trips.close();void startTrip(Number(originSelect.value),Number(destSelect.value),auto).catch(e=>toast(e.message,5));
};
$('route-toggle').onclick=()=>{if(pilot.auto)pilot.manual();else pilot.auto=true;refreshTrip();canvas.focus();};
$('route-end').onclick=()=>{endNavigation();canvas.focus();};
const agent={field:()=>life?.status(),market:()=>market?.status(),routes,start:startTrip,manual:()=>pilot.manual(),status:()=>({...pilot.result(),...state,mode,paused,ready:!!stream&&!streamBusy&&!travelBusy&&stream.ready(state)}),result:()=>pilot.result()};
Object.assign(window,{SeoulAgent:agent});
$('route-save').onclick=()=>{
 const a=document.createElement('a');a.href=URL.createObjectURL(new Blob([JSON.stringify(agent.status(),null,2)],{type:'application/json'}));
 a.download='seoul-'+lastFrom+'-'+lastTo+'.json';a.click();setTimeout(()=>URL.revokeObjectURL(a.href),1000);
};

init();

onLanguageChange(() => {
 keys.clear();
 toast('',0);
 for (const [id,source] of labels) renderLabel(id,source);
 for (const {el,l} of labelEls) el.querySelector('span')!.textContent=t(l.name);
 showOverviewLabel();
 showLightLabel();
 deliveryHint();
 $('audio').setAttribute('aria-label',t(audio.enabled?'Mute engine sound':'Enable engine sound'));
 market?.setLanguage(korean);
 refreshTrip();
});
