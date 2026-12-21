// x points down the road, y from the road towards the rack. All positions are in metres.
struct BikeDock{
 int id,district,slots,capacity;
 P centre,start,u;
 P side()const{return P(-u.Y,u.X);}
};
TArray<BikeDock> docks;
int cycleStops[25]{};
UInstancedStaticMeshComponent* racks[3]{};
UStaticMeshComponent* cycleParts[8]{};
TArray<int> nearbyRacks;
P lastDockScan=P(1.e8,1.e8),cycleHome;
Hongdae::WalkCycle pedalPose,balancePose,scootMoving,scootStopped;
TArray<P> cyclePosts;
double planted=1.;
SeoulCycle::Bike bicycle;
SeoulCycle::Bell cycleSound;
bool cycleReview=false,cycleFilm=false,cycleMenu=false;
int rental=-1,nearestDock=-1,cycleCam=0,cycleChoice=0,cycleTarget=-1;
double cyclePitch=0,cycleSec=0,cycleHint=0,lookCycle=0,cycleOrbit=0;
FString stationDigits,cycleMsg;
bool loadCycles(){
 Bytes file;
 if(!file.load(TEXT("stations.bin"))||file.i()!=0x42494b31)return false;
 int total=file.i();if(total<2500||file.b.Num()!=108+40*total)return false;
 for(int& k:cycleStops){k=file.i();if(k<0||k>=total)return false;}
 for(int i=0;i<total;i++){
  auto& q=docks.AddDefaulted_GetRef();
  q.id=file.i();q.district=file.i();q.slots=file.i();q.capacity=file.i();
  q.centre=file.point();q.start=file.point();q.u=file.point();
  // Rack 667 sits above the wall of the Jegi-ro approach. Use its
  // inland side for dismounts, preserving the mapped rack and bearing.
  if(q.id==667&&(q.centre-P(6170.139,-1406.868)).SizeSquared()<.01)
   q.start=q.centre*2.-q.start;
  if(q.district<0||q.district>=25||q.slots<1||q.slots>5||FMath::Abs(1.-q.u.SizeSquared())>.0001||!available.Contains(cell(q.centre)))return false;
 }
 for(int i=0;i<25;i++)if(docks[cycleStops[i]].district!=i)return false;
 TArray<uint8> data;
 if(!FFileHelper::LoadFileToArray(data,*(FPaths::ProjectContentDir()/TEXT("StreetData/pedal.bin"))))return false;
 Hongdae::WalkReader reader{data.GetData(),size_t(data.Num())};
 if(!pedalPose.read(reader)||reader.left||pedalPose.triangles!=heroData.clips[0].triangles||pedalPose.uv!=heroData.clips[0].uv)return false;
 if(!FFileHelper::LoadFileToArray(data,*(FPaths::ProjectContentDir()/TEXT("StreetData/balance.bin"))))return false;
 Hongdae::WalkReader idleReader{data.GetData(),size_t(data.Num())};
 if(!balancePose.read(idleReader)||idleReader.left||balancePose.triangles!=pedalPose.triangles||balancePose.uv!=pedalPose.uv)return false;
 if(!readLinks())return false;
 for(const TCHAR* label:{TEXT("Body"),TEXT("Fork"),TEXT("Wheel"),TEXT("Crank"),TEXT("Pedal"),TEXT("Helmet"),TEXT("Stand"),TEXT("Park"),TEXT("Sign")}){
  FString path=FString::Printf(TEXT("/Game/Seoul/Meshes/SM_Cycle%s.SM_Cycle%s"),label,label);
  auto* asset=LoadObject<UStaticMesh>(nullptr,*path);if(!asset)return false;
  owner->CycleAssets.Add(asset);
 }
 for(int j=0;j<3;j++){
  auto* part=NewObject<UInstancedStaticMeshComponent>(owner);racks[j]=part;
  part->SetStaticMesh(owner->CycleAssets[6+j]);part->SetCanEverAffectNavigation(false);part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
  part->SetCullDistances(12500,16000);part->RegisterComponent();
 }
 constexpr int shape[]={0,1,2,2,3,4,4,5};
 for(int j=0;j<8;j++){
  auto* part=NewObject<UStaticMeshComponent>(owner);cycleParts[j]=part;
  part->SetStaticMesh(owner->CycleAssets[shape[j]]);part->SetVisibility(false);part->SetCanEverAffectNavigation(false);
  part->SetReceivesDecals(!oldFeet&&j==0);part->SetCollisionEnabled(ECollisionEnabled::NoCollision);part->RegisterComponent();
 }
 auto* shade=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Seoul/Materials/M_ContactShade.M_ContactShade"));
 if(shade)for(double x:{-.535,.535,0.}){
  V size=x==0.?V(30.,43.,114.):V(31.,14.,28.);
  auto* decal=UGameplayStatics::SpawnDecalAttached(shade,size,cycleParts[0],NAME_None,V(x*100.,0.,0.),FRotator(-90.,0.,0.));
  if(decal){decal->SetVisibility(false);decal->SetFadeScreenSize(.002f);}
 }
 cycleParts[0]->SetReceivesDecals(false);
 auto scooterData=[&](Hongdae::WalkCycle& clip,const TCHAR* path){
  if(!FFileHelper::LoadFileToArray(data,*(FPaths::ProjectContentDir()/path)))return false;
  Hongdae::WalkReader input{data.GetData(),size_t(data.Num())};
  return clip.read(input)&&!input.left&&clip.triangles==pedalPose.triangles&&clip.uv==pedalPose.uv;
 };
 if(!scooterData(scootMoving,TEXT("StreetData/scoot.bin"))||!scooterData(scootStopped,TEXT("StreetData/scoot_stop.bin")))return false;
 UE_LOG(LogTemp,Display,TEXT("BIKE_DATA %d %d"),docks.Num(),pedalPose.count);
 return true;
}
int dockNumber(int n)const{
 for(int j=0;j<docks.Num();j++)if(docks[j].id==n)return j;
 return -1;
}
int closestDock(P point,int skip=-1)const{
 int result=-1;double best=1.e15;
 for(int i=0;i<docks.Num();i++)if(i!=skip){
  double dist=(point-docks[i].centre).SizeSquared();
  if(dist<best){result=i;best=dist;}
 }
 return result;
}
#include "MetroBikeSigns.inl"
void dockCollisions(P place){
 nearbyRacks.Reset();cyclePosts.Reset();
 for(auto& entry:tiles){
  if((entry.Value.origin+P(500,500)-place).GetAbsMax()>586.)continue;
  for(P at:entry.Value.posts)if((at-place).SizeSquared()<55.*55.)cyclePosts.Add(at);
 }
 for(int j=0;j<docks.Num();j++){
  const auto& d=docks[j];
  if((d.centre-place).SizeSquared()<=191.*191.&&tiles.Contains(cell(d.centre)))nearbyRacks.Add(j);
 }
}
void cycleStands(P place,bool force=false){
 if(!force&&(place-lastDockScan).SizeSquared()<26.*26.)return;
 lastDockScan=place;dockCollisions(place);
 TArray<FTransform> rows[3];
 for(int j:nearbyRacks){
  const auto& d=docks[j];
  P side=d.side();
  double yaw=FMath::RadiansToDegrees(atan2(side.Y,side.X));
  auto add=[&](int index,P p,double angle){
   double h=terrain(p)+.139+raised(p);
   rows[index].Emplace(FRotator(0,angle,0),pos(p,h)*100.);
  };
  for(int k=0;k<d.slots;k++){
   P at=d.centre+d.u*((k-(d.slots-1)*.5)*.83);
   add(0,at+side*.50,yaw);
   if(k==d.slots/2?j!=rental:(d.id+3*k)%5!=1)add(1,at,yaw);
  }
  add(2,d.centre-d.u*(d.slots*.415+.071),yaw-17.);
 }
 dockSigns(place);
 for(int j=0;j<3;j++){
  racks[j]->ClearInstances();if(!rows[j].IsEmpty())racks[j]->AddInstances(rows[j],false,true,false);
 }
}
bool hitsDock(P p,double radius)const{
 for(P post:cyclePosts)if((post-p).SizeSquared()<FMath::Square(.133+radius))return true;
 for(int j:nearbyRacks){
  const auto& d=docks[j];P diff=p-d.centre;
  if(FMath::Abs(diff|d.u)<d.slots*.415+radius+.09&&FMath::Abs(diff|d.side())<.88+radius)return true;
 }
 return false;
}
void riderPose(bool motorized=false){
 positions.SetNumUninitialized(pedalPose.count);normals.SetNumUninitialized(pedalPose.count);
 FQuat steer=FQuat(V(-.207,0,.978).GetSafeNormal(),bicycle.steer);V pivot=motorized?V(.59,0,.276):V(.535,0,.326);
 if(planted>.0001)(motorized?scootStopped:balancePose).sample(bicycle.crank/SeoulCycle::tau,[&](uint32 j,double x,double y,double z,double a,double b,double c){
  positions[j]=V(x,y,z);normals[j]=V(a,b,c);
 });
 (motorized?scootMoving:pedalPose).sample(bicycle.crank/SeoulCycle::tau,[&](uint32 j,double x,double y,double z,double a,double b,double c){
  V point(x,y,z),n(a,b,c);
  if(planted>.0001){point=FMath::Lerp(point,positions[j],planted);n=FMath::Lerp(n,normals[j],planted);}
  double grip=FMath::SmoothStep(.09,.302,x)*FMath::SmoothStep(.14,.227,FMath::Abs(y))*(1.-FMath::SmoothStep(1.16,1.39,z))*FMath::SmoothStep(.87,1.012,z);
  if(grip>0.){
   point=FMath::Lerp(point,pivot+steer.RotateVector(point-pivot),grip);
   n=FMath::Lerp(n,steer.RotateVector(n),grip);
  }
  positions[j]=point*100.;normals[j]=n.GetSafeNormal();
 });
 tangents.Reset();
 playerPair.show(false);footwear(playerPair,hero,heroData.clips[0],1,false,0.,0.);
 heroBasis.pose(positions,normals,scratch,[&](Hongdae::StreetTangents::Vec vec,bool flip){tangents.Emplace(V(vec.x,vec.y,vec.z),flip);});
 TArray<P> uv;TArray<FColor> colors;
 hero->UpdateMeshSection(0,positions,normals,uv,colors,tangents);
}
void cycleCamera(){
 P p=here(),u(cos(car.heading),sin(car.heading));bool deck=false;
 double f=surface(p+u*.535,deck),b=surface(p-u*.535,deck);
 double dz=FMath::Clamp(f-b,-.27,.27);cyclePitch=atan2(dz,1.07);
 V base=pos(p,lastZ+FMath::Clamp((f+b)*.5-lastZ,-.075,.075));
 FQuat body=FRotator(FMath::RadiansToDegrees(cyclePitch),FMath::RadiansToDegrees(car.heading),FMath::RadiansToDegrees(bicycle.lean)).Quaternion();
 FQuat steer(V(-.207,0,.978).GetSafeNormal(),bicycle.steer);V pivot(.535,0,.326);
 auto at=[&](V loc){return base+body.RotateVector(loc);};
 auto set=[&](int i,V v,FQuat q){
  cycleParts[i]->SetWorldLocationAndRotation(at(v)*100.,body*q);
  cycleParts[i]->SetVisibility(i!=7||cycleCam!=1,true);
 };
 auto axleRotation=[](double rad){return FQuat(V(0,1,0),rad);};
 set(0,V::ZeroVector,FQuat::Identity);
 set(1,pivot-steer.RotateVector(pivot),steer);
 set(2,pivot,steer*axleRotation(bicycle.front));set(3,V(-.535,0,.326),axleRotation(bicycle.rear));
 V hub(-.124,0,.304);auto cr=axleRotation(bicycle.crank);set(4,hub,cr);
 for(int side:{-1,1})set(side<0?5:6,hub+cr.RotateVector(V(0,side*.136,side*.167)),FQuat::Identity);
 set(7,V(.039+.024*planted,.011*sin(bicycle.crank),1.752-.061*planted),FQuat::Identity);
 hero->SetVisibility(cycleCam!=1);hero->SetMeshSectionVisible(1,false);
 if(cycleCam!=1){
  hero->SetWorldLocationAndRotation(base*100.,body);riderPose();
 }
 owner->SetActorLocation(pos(p,lastZ)*100.);
 owner->CarBody->SetVisibility(false,true);
 details(p);showKerb(p);cycleStands(p);lightStreet();
 V eye,target;
 double bearing=car.heading+cycleOrbit;
 V dir(cos(bearing),sin(bearing),0);
 if(cycleCam==1){
  eye=at(V(.001,0,1.642));target=eye+dir*8.+V(0,0,8.*(lookCycle-.27+cyclePitch*.65));
 }else{
  bool profile=cycleCam==2;
  double a=bearing+(profile?-1.12:PI),len=profile?3.47:4.42;
  P axis(cos(a),sin(a));
  for(double k=.91;k<len;k+=.22)if(!free(p+axis*k,.15,true)){len=k-.16;break;}
  eye=pos(p+axis*len,lastZ+(profile?1.03:2.08)+lookCycle);
  target=pos(p,lastZ+(profile?.92:1.02))+V(u.X,u.Y,0)*(profile?.04:1.21);
 }
 owner->Eye->SetWorldLocationAndRotation(eye*100.,(target-eye).Rotation());
 owner->Eye->SetFieldOfView(cycleCam==1?89.f:cycleCam==2?58.f:72.f);
 owner->Eye->PostProcessSettings.AutoExposureBias=roadEV+(mood==2?0.f:.51f);
}
void cycleFrame(double dt){
 planted+=((1.-FMath::SmoothStep(.15,1.24,bicycle.speed))-planted)*(1.-exp(-14.*dt));
 stream(here());bustle(dt);footfall(dt);cycleCamera();
 cycleHint-=dt;cycleSec+=dt;nearestDock=closestDock(here());
}
bool startBike(int i){
 if(!docks.IsValidIndex(i))return false;
 const auto& d=docks[i];
 P leave=here();
 if(!jump(d.start,-1))return false;
 if(rental<0)cycleHome=leave;
 rental=i;cycleCam=0;cycleCourse=-1;planted=1.;cycleSec=cycleHint=cycleOrbit=lookCycle=0;cycleMenu=false;
 bicycle={};cycleSound={};stationDigits.Reset();cycleChoice=d.district;
 bool deck=false;
 P p=d.start;
 cycleStands(p,true);
 if(!free(p,.36)||hitsDock(p,.32)){
  for(double shift:{1.,-1.,2.,-2.,3.,-3.,4.,-4.})if(free(p+d.u*shift,.36)&&!hitsDock(p+d.u*shift,.32)&&within(p+d.u*shift)){p+=d.u*shift;break;}
 }
 cycleTarget=closestDock(p,i);
 car.walking=true;car.x=p.X;car.y=p.Y;car.heading=atan2(d.u.Y,d.u.X);car.speed=0;
 parked=P(1.e6,1.e6);hide=cycleReview;first=aerial=cabRequested=false;hideCab();
 lastZ=terrain(p)+.137;lastZ=surface(p,deck);
 cycleFrame(0);
 return true;
}
bool leaveBike(bool dock){
 if(rental<0)return false;
 if(dock&&(bicycle.speed>.31||nearestDock<0||(docks[nearestDock].centre-here()).Size()>9.))return false;
 P dest=dock?here():cycleHome;
 bool completed=dock&&cycleCourse>=0&&nearestDock==cycleTarget;
 int id=dock?docks[nearestDock].id:0;
 if(!jump(dest,-1)&&!jump(cycleHome,-1)&&!jump(stops[12].point,12))return false;
 rental=-1;hide=false;cycleMenu=false;
 for(auto* piece:cycleParts)piece->SetVisibility(false,true);
 hero->SetMeshSectionVisible(1,true);hideHero();headView=false;
 cycleStands(here(),true);camera(0);
 if(completed)flash(FString::Printf(TEXT("Ride complete    #%d     %.0f m     %.0f s"),id,bicycle.metres,cycleSec),4.);
 else if(id)flash(FString::Printf(TEXT("Bike returned   /   %d     %.0f m"),id,bicycle.metres),3.);
 return true;
}
void pedal(double dt,bool push,bool brake,double turn){
 bicycle.move(dt,push,brake,turn,tan(cyclePitch),mood==1||(dateIndex>=0&&archive[dateIndex].wet()),[&](double distance,double yaw){
  if(distance<1.e-8)return true;
  P u(cos(car.heading+yaw*.5),sin(car.heading+yaw*.5));
  P p=here()+u*distance;
  bool deck=false;double h=surface(p,deck);
  if(!within(p)||FMath::Abs(h-lastZ)>.38||busBlock(p,.84))return false;
  for(double dx:{-.53,0.,.53}){
   P q=p+u*dx;
   if(!free(q,.31,deck)||(!deck&&hitsDock(q,.30)))return false;
   for(const auto& m:traffic)if(m.live&&FMath::Abs(m.z-h)<2.25){
    P d=q-m.point;
    if(FMath::Abs(d|m.heading)<2.61&&FMath::Abs(cross(d,m.heading))<1.34&&(d|u)<0)return false;
   }
   for(auto& w:walkers)if(w.live&&(w.p-q).SizeSquared()<.56*.56&&((w.p-q)|u)>0.)return false;
   if(nearCommuter(q,.62))return false;
  }
  car.heading=std::remainder(car.heading+yaw,2.*PI);car.x=p.X;car.y=p.Y;lastZ=h;return true;
 });
 car.speed=bicycle.speed;
}
#include "MetroBikeLinks.inl"
#include "MetroBikeInput.inl"
#include "MetroBikeReview.inl"
