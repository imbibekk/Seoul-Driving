// Access is tied to the platform's mapped OSM door. The local room is
// an interpretation anchored well below the ground mesh to isolate it
// from unrelated building basements, underpasses and street lighting.
bool hallSurvey=false,hallAll=false,hallPhotos=false,hallLoaded=false,hallSaved=true;
int hallIndex=-1,hallDoor=-1,hallVisits=0;
P hallOrigin=P::ZeroVector,hallAxis=P(1.,0.),hallPoint=P::ZeroVector;
double hallZ=0.,hallYaw=0.,hallPitch=0.,hallWalk=0.;
bool hallMutedHUD=false;
UProceduralMeshComponent* hallMesh=nullptr;
TArray<UPointLightComponent*> hallLights;
SeoulHall::Ambience hallAmbience;
SeoulHall::Passport passport;
SeoulHall::Stop hallKey(int id)const{
 const auto& site=platforms[id];
 return {site.line,FMath::RoundToInt(site.point.X*10.),FMath::RoundToInt(site.point.Y*10.)};
}
FString hallFile()const{
 return hallSurvey?(review/TEXT("TestVisits.dat")):(FPaths::ProjectSavedDir()/TEXT("SaveGames/SeoulStations1.dat"));
}
bool loadPassport(){
 hallLoaded=true;
 const FString filename=hallFile();
 const auto size=IFileManager::Get().FileSize(*filename);
 if(size<0)return true;
 if(size<SeoulHall::Passport::head||size>SeoulHall::Passport::head+SeoulHall::Passport::step*SeoulHall::Passport::capacity)return false;
 TArray<uint8> raw;
 return FFileHelper::LoadFileToArray(raw,*filename)&&passport.decode(raw.GetData(),raw.Num());
}
int recentHall()const{
 if(!hallLoaded||!passport.serial)return -1;
 for(int j=0;j<passport.size;j++)if(passport.entries[j].sequence==passport.serial)
  for(int i=0;i<platforms.Num();i++)if(platforms[i].town>=0&&hallKey(i)==passport.entries[j].key)return i;
 return -1;
}
bool stampHall(){
 if(!hallLoaded)hallSaved=loadPassport();
 hallVisits=passport.visit(hallKey(hallIndex));
 // Never overwrite an unreadable or newer format. Normal validation
 // uses a completely separate file beneath the per-run review folder.
 if(!hallSaved||hallVisits<=0||(checking&&!hallSurvey))return false;
 auto filename=hallFile();
 TArray<uint8> raw;raw.SetNumUninitialized(passport.bytes());
 if(!passport.encode(raw.GetData(),raw.Num()))return false;
 IFileManager::Get().MakeDirectory(*FPaths::GetPath(filename),true);
 FString temporary=filename+TEXT(".tmp");
 return FFileHelper::SaveArrayToFile(raw,*temporary)&&IFileManager::Get().Move(*filename,*temporary,true);
}
#include "MetroHallModel.inl"
#include "MetroHallPeople.inl"
void hallCamera(){
 const P v(-hallAxis.Y,hallAxis.X),world=hallOrigin+hallAxis*hallPoint.X+v*hallPoint.Y;
 const double yaw=atan2(hallAxis.Y,hallAxis.X)+hallYaw;
 owner->SetActorLocation(pos(world,hallZ)*100.);
 const double bob=.012*FMath::Sin(9.12*hallWalk);
 owner->Eye->SetWorldLocationAndRotation(pos(world,hallZ+1.633+bob)*100.,
  FRotator(FMath::RadiansToDegrees(hallPitch),FMath::RadiansToDegrees(yaw),0.));
 owner->Eye->SetFieldOfView(78.);
 owner->Eye->PostProcessSettings.AutoExposureBias=-.397f;
 owner->Eye->PostProcessSettings.bOverride_ColorGammaShadows=false;
 owner->Eye->PostProcessSettings.bOverride_ColorCorrectionShadowsMax=false;
}
// Only use a nearby entrance on the player's side of the road for
// spontaneous walk-ins. Interchanges prefer the closest platform centre.
int nearestHall(P point,double range=8.5)const{
 int which=-1;double best=range*range,centre=1.e9;
 for(int i=0;i<platforms.Num();i++){
  const auto& station=platforms[i];if(station.town<0)continue;
  const double dist=(point-station.point).SizeSquared();
  if(dist>FMath::Square(range+301.))continue;
  for(P door:station.doors){
   const double d=(point-door).SizeSquared();
   if(d>best||(d==best&&dist>=centre))continue;
   bool clear=true;
   const int steps=FMath::CeilToInt(FMath::Sqrt(d)*2.);
   for(int j=0;j<steps;j++)if(!pathAtDoor(point+(door-point)*(double(j)/steps),.08)){
    clear=false;break;
   }
   if(!clear)continue;
   best=d;centre=dist;which=i;
  }
 }
 return which;
}
bool enterHall(int id,int minute){
 if(hallIndex>=0||!car.walking||!platforms.IsValidIndex(id)||platforms[id].town<0||
    platforms[id].doors.IsEmpty())return false;
 const auto& platform=platforms[id];int best=-1;
 double radius=30.03*30.03;
 for(int j=0;j<platform.doors.Num();j++){
  const double delta=(here()-platform.doors[j]).SizeSquared();
  if(delta<radius){radius=delta;best=j;}
 }
 if(best<0)return false;
 hallIndex=id;hallDoor=best;hallOrigin=platform.doors[best];
 hallAxis=(platform.point-hallOrigin).GetSafeNormal();
 if(hallAxis.IsNearlyZero())hallAxis=P(1.,0.);
 hallZ=terrain(hallOrigin)-58.;hallPoint=P(1.69,0.);
 hallYaw=0.;hallPitch=-.072;hallWalk=0.;hallElapsed=hallNextStep=0.;
 hallMutedHUD=false;hallAmbience={};
 car.speed=0.;hideHero();hideCab();
 if(veil)veil->SetVisibility(false);
 hallSnapshot(minute);
 fitHall();hallPeople(0.,true);hallCamera();
 hallSaved=stampHall();
 return true;
}
void leaveHall(){
 if(hallIndex<0)return;
 for(auto& local:hallCrowd){
  local.visible(false);
  for(auto& foot:local.pair.both)if(foot.contact)foot.contact->DestroyComponent();
  local.mesh->DestroyComponent();
 }
 hallCrowd.Reset();
 if(hallMesh){hallMesh->DestroyComponent();hallMesh=nullptr;}
 for(auto* lamp:hallLights)lamp->DestroyComponent();
 hallLights.Reset();
 hallIndex=hallDoor=-1;
 camera(0.);
}
bool visitHall(int index){
 if(!platforms.IsValidIndex(index)||platforms[index].town<0||platforms[index].doors.IsEmpty())return false;
 if(!cityExit(false,index))return false;
 return enterHall(index,replayMinute);
}
void moveHall(double dt,double forward,double strafe){
 const P heading(cos(hallYaw),sin(hallYaw)),v(-heading.Y,heading.X);
 P dir=heading*forward+v*strafe;
 if(dir.SizeSquared()>1.)dir.Normalize();
 const P delta=dir*(dt*1.84);
 const int n=FMath::Max(1,FMath::CeilToInt(delta.Size()/.063));
 auto canWalk=[&](P p){
  if(!SeoulHall::free(p.X,p.Y))return false;
  for(const auto& person:hallCrowd)
   if((p-person.a).SizeSquared()<.60*.60&&(p-person.a).SizeSquared()<(hallPoint-person.a).SizeSquared())return false;
  return true;
 };
 for(int k=0;k<n;++k){
  P next=hallPoint+delta/n;
  if(!canWalk(next)){
   if(canWalk(P(next.X,hallPoint.Y)))next.Y=hallPoint.Y;
   else if(canWalk(P(hallPoint.X,next.Y)))next.X=hallPoint.X;
   else break;
  }
  if((next.X>=SeoulHall::bar)!=(hallPoint.X>=SeoulHall::bar))hallAmbience.through();
  hallWalk+=(next-hallPoint).Size();
  hallPoint=next;
 }
 if(hallWalk>hallNextStep){hallAmbience.stepAt(.18*(FMath::FloorToInt(hallWalk/.69)%2?1.:-1.));hallNextStep=hallWalk+.69;}
 advanceBoard(dt);animationTime+=dt;hallPeople(dt);hallCamera();
}
void hallKeys(APlayerController* pc,double dt){
 auto press=[pc](FKey key){return pc->WasInputKeyJustPressed(key);};
 auto down=[pc](FKey key){return int(pc->IsInputKeyDown(key));};
 if(press(EKeys::N)){muted=!muted;owner->StreetMix->SetVolumeMultiplier(muted?0.f:.8f);}
 if(press(EKeys::B))hallMutedHUD=!hallMutedHUD;
 if(press(EKeys::Escape)||(press(EKeys::E)&&hallPoint.X<3.8)){leaveHall();return;}
 if(press(EKeys::M)||(press(EKeys::E)&&hallPoint.X>SeoulHall::bar)){
  const int from=hallIndex,depart=(hallMinute+(hallSecond?1:0))%525600;
  leaveHall();openCity(false);
  originStation=from;replayMinute=depart;
  if(originStation==arriveStation)arriveStation=closestPlatform(stops[current==12?15:12].point,-1,originStation);
  planCity();
  pc->bShowMouseCursor=true;pc->SetInputMode(FInputModeGameAndUI());return;
 }
 float dx=0.,dy=0.;pc->GetInputMouseDelta(dx,dy);
 double seconds=FMath::Clamp(dt,0.,.12);
 hallYaw=FMath::UnwindRadians(hallYaw+dx*.003+(down(EKeys::D)-down(EKeys::A))*seconds*1.97);
 hallPitch=FMath::Clamp(hallPitch-dy*.003,-1.25,1.21);
 moveHall(seconds,down(EKeys::W)-down(EKeys::S),down(EKeys::Right)-down(EKeys::Left));
 audio(0.,false);
}
