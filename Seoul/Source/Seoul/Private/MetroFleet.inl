// The same wheel rig serves the player and cars following lane paths.
struct Rig {
 int model=0,design=0;
 UProceduralMeshComponent* lamps[2]{};
 int flashing=0;
 void indicators(AMetroDriver* driver,int mode){
  if(mode==flashing)return;
  flashing=mode;
  for(int i=0;i<2;i++)lamps[i]->SetMaterial(0,(mode==2||mode==2*i-1)?driver->Blinker.Get():driver->Palette[Rubber].Get());
 }
 UStaticMeshComponent* wheels[4]{};
 SeoulMotor::Motion motion;
 void roll(double distance,double curvature,double dt=0,double speed=0,double prior=0){
  motion.advance(design,distance,curvature,dt,speed,prior);
 }
 void stance(UStaticMeshComponent* body,P point,double z,double heading,double slope,double crossGrade=0.,const double* contact=nullptr){
  auto d=SeoulMotor::hub[design];
  FQuat road=FRotator(FMath::RadiansToDegrees(atan(slope)),FMath::RadiansToDegrees(heading),-FMath::RadiansToDegrees(atan(crossGrade))).Quaternion();
  FQuat lean=FRotator(FMath::RadiansToDegrees(motion.pitch),0.,FMath::RadiansToDegrees(motion.roll)).Quaternion();
  FQuat pose=road*lean;
  V origin=pos(point,z);
  body->SetWorldLocationAndRotation(origin*100.,pose);
  for(int k=0;k<4;k++){
   double side=k%2?1.:-1.;
   V hub=road.RotateVector(V(k<2?d.front:d.rear,side*d.track,d.radius));
   if(contact)hub.Z+=FMath::Clamp(contact[k]+d.radius-z-hub.Z,-.028,.028);
   FQuat turn=FRotator(FMath::RadiansToDegrees(side*motion.phase[k]),FMath::RadiansToDegrees(motion.steering[k])+(side<0?180.:0.),0.).Quaternion();
   wheels[k]->SetRelativeLocationAndRotation(pose.UnrotateVector(hub)*100.,lean.Inverse()*turn);
  }
 }
};
Rig personal;
SeoulMotor::Indicator blinker;
int tracking=0;
void blinkKeys(APlayerController* pc){
 if(pc->WasInputKeyJustPressed(EKeys::Comma))blinker.toggle(-1);
 if(pc->WasInputKeyJustPressed(EKeys::Period))blinker.toggle(1);
 if(pc->WasInputKeyJustPressed(EKeys::Slash))blinker.toggle(2);
}
int chosenPaint=6;
static const TCHAR* motorName(int id){
 const TCHAR* labels[]={TEXT("Fastback"),TEXT("Crossover"),TEXT("City hatch"),TEXT("Delivery truck"),TEXT("Silver sedan"),TEXT("Seoul taxi")};
 return labels[id];
}
FLinearColor paintTint(int n)const{
 static const FLinearColor tints[]={
  {.915f,.90f,.85f},{.52f,.565f,.61f},{.204f,.23f,.264f},{.046f,.052f,.065f},
  {.039f,.097f,.218f},{.385f,.043f,.038f},{.077f,.177f,.164f},{.587f,.478f,.346f}
 };
 return tints[n];
}
void shadeMotor(UStaticMeshComponent* part,bool full=false,bool bus=false){
 if(oldFeet){part->SetReceivesDecals(false);return;}
 auto* mat=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Seoul/Materials/M_ContactShade.M_ContactShade"));
 if(!mat)return;
 part->SetReceivesDecals(true);
 auto patch=[&](V size,V offset){
  auto* mark=UGameplayStatics::SpawnDecalAttached(mat,size,part,NAME_None,offset,FRotator(-90.,0.,0.));
  if(mark){mark->SetFadeScreenSize(.012f);mark->SetVisibility(part->IsVisible());}
 };
 if(bus){
  patch(V(28.,175.,675.),V::ZeroVector);
  for(int a:{1,-1})for(int b:{1,-1})patch(V(22.,34.,54.),V(a*303.,b*105.,0.));
 }else patch(V(17.,135.,289.),V::ZeroVector);
 if(full)for(int a:{1,-1})for(int b:{1,-1})patch(V(12.,28.,48.),V(a*136.,b*79.,0.));
 part->SetReceivesDecals(false);
}
bool loadFleet(){
 shadeMotor(owner->CarBody,true);
 owner->FleetAssets.Add(owner->CarBody->GetStaticMesh());
 for(const TCHAR* suffix:{TEXT("Crossover"),TEXT("Hatch"),TEXT("Delivery")}){
  for(const TCHAR* prefix:{TEXT(""),TEXT("Rim"),TEXT("Park")}){
   FString path=FString::Printf(TEXT("/Game/Seoul/Meshes/SM_Fleet%s%s.SM_Fleet%s%s"),prefix,suffix,prefix,suffix);
   auto* asset=LoadObject<UStaticMesh>(nullptr,*path);
   if(!asset)return false;
   owner->FleetAssets.Add(asset);
  }
 }
 for(const TCHAR* mat:{TEXT("FleetGlass"),TEXT("FleetCoat")}){
  FString path=FString::Printf(TEXT("/Game/Seoul/Materials/M_%s.M_%s"),mat,mat);
  auto* surfaceMat=LoadObject<UMaterialInterface>(nullptr,*path);
  if(!surfaceMat)return false;
  int variations=owner->Finishes.Num()==0?1:8;
  for(int k=0;k<variations;k++){
   auto* finish=UMaterialInstanceDynamic::Create(surfaceMat,owner);
   if(!finish)return false;
   owner->Finishes.Add(finish);dimmers.Add(finish);
   if(owner->Finishes.Num()>1)finish->SetVectorParameterValue(TEXT("Lacquer"),paintTint(k));

  }
 }
 for(auto name:{TEXT("CarPaintDrive"),TEXT("CarWhiteDrive"),TEXT("CarTaxiDrive"),TEXT("RoadRimCarPaint"),TEXT("RoadRimCrossover"),TEXT("RoadRimHatch"),TEXT("RoadRimDelivery"),TEXT("RoadRimCarWhite"),TEXT("RoadRimCarTaxi"),TEXT("DeliveryDrive")}){
  FString path=FString::Printf(TEXT("/Game/Seoul/Meshes/SM_%s.SM_%s"),name,name);
  auto* asset=LoadObject<UStaticMesh>(nullptr,*path);
  if(!asset)return false;
  owner->FleetAssets.Add(asset);
 }
 owner->Blinker=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Seoul/Materials/M_Blinker.M_Blinker"));
 if(!owner->Blinker||owner->FleetAssets.Num()!=20||owner->Finishes.Num()!=9)return false;
 fitWheels(personal,owner->CarBody,0,chosenPaint);
 return true;
}
void applyFinish(UStaticMeshComponent* m,int tint){
 m->SetMaterialByName(TEXT("M_FleetCoat"),owner->Finishes[tint+1]);
 m->SetMaterialByName(TEXT("M_FleetGlass"),owner->Finishes[0]);
}
void fitWheels(Rig& rig,UStaticMeshComponent* body,int id,int tint){
 rig.design=id;rig.model=SeoulMotor::body(id);rig.motion={};
 body->EmptyOverrideMaterials();
 constexpr int meshes[]={10,1,4,19,11,12};
 body->SetStaticMesh(owner->FleetAssets[meshes[id]]);
 if(id==5)body->SetMaterialByName(TEXT("M_Plate20"),LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Seoul/Materials/M_Plate02.M_Plate02")));
 if(rig.model)applyFinish(body,tint);
 for(int k=0;k<4;k++){
  auto*& wheel=rig.wheels[k];

  if(!wheel){
   wheel=NewObject<UStaticMeshComponent>(owner);
   wheel->SetReceivesDecals(false);wheel->SetCanEverAffectNavigation(false);wheel->SetCollisionEnabled(ECollisionEnabled::NoCollision);
   wheel->SetupAttachment(body);wheel->RegisterComponent();
  }
  wheel->SetStaticMesh(owner->FleetAssets[13+id]);
  auto d=SeoulMotor::hub[id];
  wheel->SetRelativeLocation(V(k<2?d.front:d.rear,k%2?d.track:-d.track,d.radius)*100.);
  wheel->SetVisibility(body->IsVisible());
 }
 static const V strips[6][4][9]={
 #include "MetroBlinkers.inl"
 };
 rig.flashing=0;
 for(int i=0;i<2;i++){
  if(rig.lamps[i])rig.lamps[i]->DestroyComponent();
  Builder parts(V::ZeroVector);
  for(int face=0;face<2;face++){
   const V* pts=strips[id][2*i+face];
   for(int j=1;j<9;j++){
    V mid=(pts[j]+pts[j-1])*.5;
    P edge(pts[j].X-pts[j-1].X,pts[j].Y-pts[j-1].Y);
    parts.beam(Rubber,P(mid.X,mid.Y),edge.GetSafeNormal(),mid.Z-.015,edge.Size()+.003,.016,.030);
   }
  }
  auto* lamp=parts.finish(owner,false);
  lamp->AttachToComponent(body,FAttachmentTransformRules::SnapToTargetNotIncludingScale);
  lamp->SetVisibility(body->IsVisible());rig.lamps[i]=lamp;
 }
 rig.stance(body,P(body->GetComponentLocation().X,body->GetComponentLocation().Y)*.01,body->GetComponentLocation().Z*.01,FMath::DegreesToRadians(body->GetComponentRotation().Yaw),0.);
}
bool selectCar(int id,int tint){
 if(id<0||id>5||tint<0||tint>7||car.walking||FMath::Abs(car.speed)>.08)return false;
 chosenPaint=tint;
 auto* body=owner->CarBody.Get();
 fitWheels(personal,body,id,tint);
 if(driverBrake)body->SetMaterialByName(TEXT("M_Diode"),owner->Palette[BrakeLamp]);
 if(checking)UE_LOG(LogTemp,Display,TEXT("FLEET_SELECTED %d paint %d"),id,tint);
 return true;
}
void swapCar(bool colour){
 int id=personal.design;
 if(colour&&!personal.model){flash(TEXT("Z   Paint available on crossover, hatch and truck"));return;}
 if(!selectCar(colour?id:(id+1)%6,colour?(chosenPaint+1)%8:chosenPaint)){flash(TEXT("Stop the car to change vehicles"));return;}
 const TCHAR* labels[]={TEXT("Pearl"),TEXT("Silver"),TEXT("Graphite"),TEXT("Black"),TEXT("Indigo"),TEXT("Garnet"),TEXT("Juniper"),TEXT("Champagne")};
 flash(personal.model?FString::Printf(TEXT("%s   /   %s     Shift + Z   Paint"),motorName(personal.design),labels[chosenPaint]):FString(FString::Printf(TEXT("%s     Z   Change car"),motorName(personal.design))));
 camera(0);
}
