/// <reference types="vite/client" />
import {FarFleet,FleetLayer,fleetKind} from './fleet';
import {serviceSigns,busServiceKey} from './bus-signs';
import {busStopPose} from './bus-suspension';
import * as T from 'three';
import {mergeGeometries} from 'three/addons/utils/BufferGeometryUtils.js';
import {distantSedan} from './ambient-traffic';
import {busBodyOffset,sedanRoadMatrix,busRoadMatrix,distantBus,BUS_DETAIL_DISTANCE} from './bus-road';
import {makeBusContact,trafficContact,updateCarContact} from './car-contact';
import {seoulBus} from './seoul-bus';
import {worldStyle} from './world-style';
import {TrafficWheels} from './vehicle-wheels';
import {detailedCar} from './sedan';
import type {Road} from './city';
import {ApproachSignals,signalMasts} from './approach-signals';
import {overlapsJongno,roadSurfaceLift} from './jongno-junction';
import {RoadIndex,projectToRoad} from './road-index';
import {blocked,type Obstacle} from './simulation';
import {trafficReflections} from './car-reflections';
import {TrafficPlates} from './traffic-plates';
import {taxiLamps,taxiPaint,taxiDisplays,addTaxiDisplay,taxiStatus,taxiPassenger,addTaxiLamp} from './taxi-lamp';
import {Traffic} from './traffic';
import {BusBoarding} from './bus-boarding';
export class TrafficView {
 private fleet:FleetLayer;private farFleet:FarFleet;
 readonly boarding:BusBoarding;
 private brakePose=new T.Matrix4();
 private wheels:TrafficWheels;private contact=trafficContact(16);
 private reflections:ReturnType<typeof trafficReflections>;
 private plates:TrafficPlates;private displays:T.InstancedMesh;private passengers:T.InstancedMesh[];
 private lamps:T.InstancedMesh;
 private proxy:T.InstancedMesh;
 private nearBrake!:T.InstancedMesh;
 private brake:T.InstancedMesh;
 private busBrake:T.InstancedMesh;
 private turnLamps:T.InstancedMesh;
 private farBus:T.InstancedMesh;
 private farBusSigns=new Map<string,T.InstancedMesh[]>();
 private busContacts=new Map<number,T.Mesh>();
 private body!:T.InstancedMesh;
 private colors:T.Color[];

 cars:T.InstancedMesh[]=[];private vehicles=new Map<number,T.Object3D>();private approachSignals:ApproachSignals;
 constructor(private traffic:Traffic,scene:T.Scene,roads:Road[],colliders:Obstacle[],height:(x:number,z:number)=>number){this.fleet=new FleetLayer(scene,16,'Pilot traffic');this.farFleet=new FarFleet(scene,traffic.agents.length,'Pilot traffic');scene.add(this.contact);this.wheels=new TrafficWheels(scene,16,traffic.agents.filter(a=>a.bus).length);this.lamps=taxiLamps(traffic.agents.length);scene.add(this.lamps);for(const agent of traffic.agents.filter(a=>a.bus)){
  const service=agent.route.busStop?.service;
  const bus=seoulBus('#286eb7',true,agent.id,true,service);
  if(service&&!this.farBusSigns.has(busServiceKey(service))){
   const parts=serviceSigns(service,true).children.map(part=>{
    const source=part as T.Mesh,mesh=new T.InstancedMesh(source.geometry,source.material,traffic.agents.filter(a=>a.bus&&a.route.busStop?.service&&busServiceKey(a.route.busStop.service)===busServiceKey(service)).length);
    mesh.name='Distant '+service.number+' '+source.name;mesh.count=0;mesh.frustumCulled=false;mesh.receiveShadow=source.receiveShadow;scene.add(mesh);return mesh;
   });
   this.farBusSigns.set(busServiceKey(service),parts);
  }
  bus.userData.agentId=agent.id;bus.visible=false;this.vehicles.set(agent.id,bus);scene.add(bus);
  const contact=makeBusContact();contact.visible=false;this.busContacts.set(agent.id,contact);scene.add(contact);
 }
 if(import.meta.env.DEV && new URLSearchParams(location.search).get('fleet')==='local'){
  void import('./local-traffic-preview').then(({loadLocalFleet})=>loadLocalFleet(traffic.agents,(id,model)=>{
   this.vehicles.get(id)?.removeFromParent();model.visible=false;scene.add(model);this.vehicles.set(id,model);
  }));
 }
 this.farBus=distantBus('#286eb7',this.vehicles.size);scene.add(this.farBus);
 const slots=traffic.agents.length,template=detailedCar('#ffffff',false,true);
 this.reflections=trafficReflections(template.userData.bodyMaterial,template.userData.glassMaterial,16);
 this.plates=new TrafficPlates(scene,16,template.userData.plateDepth);
 this.displays=taxiDisplays(slots);this.passengers=taxiPassenger(scene,16);scene.add(this.displays);
 const addInstances=(geometry:T.BufferGeometry,material:T.Material,n:number,name:string)=>{
  const mesh=new T.InstancedMesh(geometry,material,Math.max(1,n));
  mesh.name=name;mesh.castShadow=!material.transparent;mesh.receiveShadow=true;mesh.frustumCulled=false;mesh.count=0;scene.add(mesh);return mesh;
 };
 for(const child of template.children){
  if(!(child instanceof T.Mesh))continue;
  this.reflections.bind(child.geometry,child.material);
  const mesh=addInstances(child.geometry,child.material,16,'Near pilot sedan');
  if(child.material===template.userData.bodyMaterial)this.body=mesh;
  if(child.name==='Sedan driver')mesh.name='Pilot sedan drivers';
  if(child.material===template.userData.brakeMaterial){
   this.nearBrake=addInstances(child.geometry,new T.MeshBasicMaterial({color:'#ff3728',toneMapped:false,polygonOffset:true,polygonOffsetFactor:-1,polygonOffsetUnits:-2}),16,'Near sedan brake lenses');
   this.nearBrake.castShadow=this.nearBrake.receiveShadow=false;
  }
  this.cars.push(mesh);
 }
 this.proxy=addInstances(distantSedan(),new T.MeshStandardMaterial({vertexColors:true,roughness:.46,metalness:.28}),slots,'Distant pilot sedans');
 const brakeLights=(side:number,y:number,z:number,w:number,h:number,n:number)=>{
  const parts=[-side,side].map(x=>new T.BoxGeometry(w,h,.035).translate(x,y,z));
  const mesh=addInstances(mergeGeometries(parts),new T.MeshBasicMaterial({color:'#ff3728',toneMapped:false}),n,'Pilot brake lights');
  parts.forEach(g=>g.dispose());mesh.castShadow=mesh.receiveShadow=false;return mesh;
 };
 this.brake=brakeLights(.64,.84,2.288,.26,.053,slots);
 this.busBrake=brakeLights(.93,.82,5.094,.29,.096,this.vehicles.size);
 const amber=[new T.BoxGeometry(.26,.054,.018).translate(.93,1.005,5.104),
  new T.BoxGeometry(.019,.055,.14).translate(1.259,1.14,-3.65),
  new T.SphereGeometry(.045,8,6).scale(1,.72,.75).translate(1.115,2.92,-4.865)];
 this.turnLamps=addInstances(mergeGeometries(amber),new T.MeshBasicMaterial({color:'#ffac27',toneMapped:false}),this.vehicles.size,'Bus right indicators');
 this.turnLamps.castShadow=this.turnLamps.receiveShadow=false;amber.forEach(g=>g.dispose());
 this.colors=traffic.agents.map(a=>new T.Color(a.id%6===2?taxiPaint(a.id):['#e3e5e3','#31383c','#bcc5c6','#e4d9c4','#758492'][a.id%5]));
 const roadIndex=new RoadIndex(roads,12,148,470);
 this.boarding=new BusBoarding(traffic.agents,p=>!blocked(p,.38,colliders)&&!overlapsJongno(p.x,p.z,.38)
  &&roadIndex.near(p.x,p.z).every(s=>projectToRoad(p.x,p.z,s).distance>s.road.width/2+.38));
 this.approachSignals=new ApproachSignals(signalMasts(roadIndex,colliders),height);
 scene.add(this.approachSignals.group);
 }

 update(height:(x:number,z:number)=>number,eye:T.Vector3){
  const matrix=new T.Matrix4(),q=new T.Quaternion(),position=new T.Vector3(),scale=new T.Vector3(1,1,1),up=new T.Vector3(0,1,0);
  const sorted=this.traffic.agents.filter(a=>a.active).map(a=>({a,d:(a.pose.x-eye.x)**2+(a.pose.z-eye.z)**2})).sort((a,b)=>a.d-b.d);
  for(const m of [...this.cars,this.proxy,this.nearBrake,this.brake,this.busBrake,this.turnLamps,this.farBus,this.lamps])m.count=0;
  for(const parts of this.farBusSigns.values())for(const mesh of parts)mesh.count=0;
  for(const model of this.vehicles.values())model.visible=false;
  for(const patch of this.busContacts.values())patch.visible=false;
  this.wheels.reset();this.plates.reset();for(const seat of this.passengers)seat.count=0;this.displays.count=0;this.contact.count=0;
  const fleet=this.fleet.begin(),farFleet=this.farFleet.begin();
  for(const {a,d} of sorted){
   if(d>650**2)break;
   position.set(a.pose.x,height(a.pose.x,a.pose.z)+roadSurfaceLift(a.pose.x,a.pose.z),a.pose.z);
   q.setFromAxisAngle(up,-a.pose.yaw);matrix.compose(position,q,scale);
   const custom=this.vehicles.get(a.id);
   if(custom){
    if(a.bus){
     busRoadMatrix(matrix,a.pose.x,a.pose.z,a.pose.yaw,height);
     const slip=a.route.slip;
     const indicating=slip&&a.served&&a.distance<slip.merge+4&&(this.traffic.time+a.id*.17)%.80<.39;
     if(d>BUS_DETAIL_DISTANCE**2&&custom.name==='Seoul low-floor bus'){
      if(indicating)this.turnLamps.setMatrixAt(this.turnLamps.count++,matrix);
      if(a.braking)this.busBrake.setMatrixAt(this.busBrake.count++,matrix);
      this.farBus.setMatrixAt(this.farBus.count++,matrix);
      const service=a.route.busStop?.service,signs=service&&this.farBusSigns.get(busServiceKey(service));
      if(signs)for(const mesh of signs)mesh.setMatrixAt(mesh.count++,matrix);
      continue;
     }
     if(custom.userData.coach){
      const dock=busStopPose(a.dwell,a.route.busStop?.dwell??0);
      const coach=custom.userData.coach as T.Group;
      busBodyOffset(coach.matrix,a.suspension,a.served?0:dock.kneel);
      coach.matrixWorldNeedsUpdate=true;
      this.wheels.add(a,a.pose,matrix,true,d);
      if(indicating)this.turnLamps.setMatrixAt(this.turnLamps.count++,this.brakePose.multiplyMatrices(matrix,coach.matrix));
      if(a.braking)this.busBrake.setMatrixAt(this.busBrake.count++,this.brakePose.multiplyMatrices(matrix,coach.matrix));
      custom.userData.setDoors(!a.served&&a.speed<.2?dock.door:0);
     }
     const patch=this.busContacts.get(a.id);
     if(patch){patch.visible=true;updateCarContact(patch,a.pose.x,a.pose.z,a.pose.yaw,height);}
     matrix.decompose(position,q,scale);
    }
    custom.visible=true;custom.position.copy(position);custom.quaternion.copy(q);
    if(a.bus&&custom.userData.setDoors){
     custom.userData.updateReflection?.(position.x,position.z,1-worldStyle.night.value);
     custom.userData.readerAccepted?.(this.boarding.readerAccepted(a));

    }
    continue;
   }
   const paint=this.colors[a.id];
   if(d<95**2&&this.body.count<this.body.instanceMatrix.count){
    sedanRoadMatrix(matrix,a.pose.x,a.pose.z,a.pose.yaw,height);
    if(this.contact.count<this.contact.instanceMatrix.count)this.contact.setMatrixAt(this.contact.count++,matrix);
    if(fleet&&this.fleet.add(matrix,a.id%6===2?'taxi':fleetKind(a.id),paint,a.id,a.braking,{id:a,x:a.pose.x,z:a.pose.z,yaw:a.pose.yaw}))continue;
    this.wheels.add(a,a.pose,matrix,false,d);
    this.reflections.set(this.body.count,a.pose.x,a.pose.z,1-worldStyle.night.value);
    this.plates.add(matrix,a.id,a.id%6===2);
    if(a.id%6===2){
     addTaxiDisplay(this.displays,matrix,a.id);
     if(taxiStatus(a.id)==='occupied')for(const seat of this.passengers)seat.setMatrixAt(seat.count++,matrix);
    }
    this.body.setColorAt(this.body.count,paint);
    for(const m of this.cars)m.setMatrixAt(m.count++,matrix);
    if(a.braking)this.nearBrake.setMatrixAt(this.nearBrake.count++,matrix);
   }else{
    if(farFleet&&this.farFleet.add(matrix,a.id%6===2?'taxi':fleetKind(a.id),paint)){if(a.braking)this.brake.setMatrixAt(this.brake.count++,matrix);continue;}
    if(a.id%6===2)addTaxiDisplay(this.displays,matrix,a.id,true);
    this.proxy.setColorAt(this.proxy.count,paint);this.proxy.setMatrixAt(this.proxy.count++,matrix);
    if(a.braking)this.brake.setMatrixAt(this.brake.count++,matrix);
   }
   if(a.id%6===2)addTaxiLamp(this.lamps,matrix,a.id);
  }
  for(const m of [...this.cars,this.proxy,this.nearBrake,this.brake,this.busBrake,this.turnLamps,this.farBus,this.lamps]){
   m.instanceMatrix.needsUpdate=true;if(m.instanceColor)m.instanceColor.needsUpdate=true;
  }
  for(const parts of this.farBusSigns.values())for(const mesh of parts)mesh.instanceMatrix.needsUpdate=true;
  this.plates.finish();for(const seat of this.passengers)seat.instanceMatrix.needsUpdate=true;this.wheels.finish();this.contact.instanceMatrix.needsUpdate=true;
  this.fleet.finish();this.farFleet.finish();this.approachSignals.update(this.traffic); }

 visible(p:{x:number;z:number},camera:T.Camera){const v=new T.Vector3(p.x,1,p.z).project(camera);return v.z<1&&v.z>-1&&Math.abs(v.x)<1.3&&Math.abs(v.y)<1.3;}
}
