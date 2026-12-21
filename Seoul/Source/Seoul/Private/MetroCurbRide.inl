// One directed ride per district, plus the Seogyo-dong live house.
enum class RunPhase{Free,Brief,Ride,Carry,Club,Exchange,Receipt};
RunPhase runPhase=RunPhase::Free;
bool curbTest=false,cityGuide=false,heldLight=false,yielding=false;
int runId=0,stars[26]{};
double legTime=0.,tripSeconds=0.,integrity=100.,roadS=0.,lastClear=0.,steerLook=0.,riderNote=0.,rideHz=0.,rollSound=0.;
FString rideTip;
Route ridePath,footRoute;
P scooterSpot=P::ZeroVector;
double scooterZ=0.,scooterBearing=0.,stageS=0.;
bool specialRun()const{return runId==25;}
const CoffeeSite& runSite()const{
 static const CoffeeSite basement={-6,2,230,-1,17,25,-5050.025,2502.725,-.66085,-.75052,9.,TEXT("무신사 개러지")};
 return specialRun()?basement:coffeeSites[runId];
}
int driverRating()const{int n=0;for(int value:stars)n+=value;return n;}
double allowance()const{return ridePath.length()/6.7+ridePath.stops.size()*14.+(specialRun()?40.:28.);}
int rateRide()const{return 1+int(integrity>=88.)+int(tripSeconds<=allowance());}
FString riderLedger()const{return FPaths::ProjectSavedDir()/TEXT("SaveGames/SeoulRider1.dat");}
void runScore(bool write){
 if(checking)return;
 TArray<uint8> bytes;
 if(write){
  for(int value:stars)bytes.Add(uint8(value));
  auto path=riderLedger();IFileManager::Get().MakeDirectory(*FPaths::GetPath(path),true);
  if(!FFileHelper::SaveArrayToFile(bytes,*(path+TEXT(".tmp")))||!IFileManager::Get().Move(*path,*(path+TEXT(".tmp")),true))riderFlash(TEXT("Save unavailable"));
 }else if(FFileHelper::LoadFileToArray(bytes,*riderLedger())&&bytes.Num()==26){
  for(int j=0;j<26;++j)if(bytes[j]<=3)stars[j]=bytes[j];
 }
}
void riderFlash(FString s){rideTip=MoveTemp(s);riderNote=2.1;}
void seatAt(P p,P u,double h){
 car.x=p.X;car.y=p.Y;car.speed=0.;car.heading=atan2(u.Y,u.X);lastZ=h;
}
struct CurbJourney{int a;double s;int b;double t,len;};
CurbJourney recordedRide(int id){
 static constexpr CurbJourney routes[]={
 #include "CurbRoutes.inl"
 };
 static_assert(UE_ARRAY_COUNT(routes)==26);
 return routes[id];
}
bool redWalk(){
 // Representative point inside OSM way 445160403. Look down the plaza, along its long axis.
 P centre(-4908.404,2521.593),u=P(-.216,.976).GetSafeNormal();
 if(!jump(centre,-1))return false;
 car.walking=true;first=aerial=false;headView=true;tilt=-.07;orbit=0.;
 for(double shift:{0.,2.,-2.,5.,-5.,10.,-10.,15.,-15.}){
  P p=centre+u*shift;
  if(!redPlaza(p)||!free(p,.31)||!free(p+u*2.,.31)||hitsDock(p,.32))continue;
  bool deck=false;seatAt(p,u,surface(p,deck,true));locate();bustle(0.);footfall(0.);camera(0.);
  UE_LOG(LogTemp,Display,TEXT("RED_ROAD %.3f %.3f"),p.X,p.Y);return true;
 }
 car.walking=headView=false;return false;
}
bool startRide(int id){
 if(id<0||id>=26)return false;
 auto j=recordedRide(id);
 auto via=network.connect({j.a,j.s},{j.b,j.t});
 auto path=network.trace(via,j.s,j.t);
 if(FMath::Abs(path.length()-j.len)>.08)return false;
 auto origin=path.at(0.);
 if(!jump(pt(origin.p),-1))return false;
 hideCab();hideHero();endJob();clearRoute();makeScooter();hideScooter();endVenue();
 runId=id;ridePath=MoveTemp(path);runPhase=RunPhase::Brief;
 first=cabRequested=headView=zoomed=aerial=map=hide=false;car.walking=true;parked=P(1.e6,1.e6);
 legTime=tripSeconds=orbit=tilt=roadS=lastClear=riderNote=scooterWheel=scooterTurn=scooterLean=scooterPitch=steerLook=0.;
 cycleCam=0;serviceBrake=cityGuide=heldLight=yielding=false;integrity=100.;
 seatAt(pt(origin.p),pt(ridePath.heading(0.)),origin.z+.137);
 bool high=false;lastZ=surface(here(),high);
 if(specialRun())makeVenue();
 runScore(false);
 if(dateIndex<0)pulseHour(2970);
 scootView(0.);
 if(!checking)riderLine(0);
 return true;
}
void endRide(){
 P goal=ridePath.track.empty()?here():pt(ridePath.at(roadS).p);
 runPhase=RunPhase::Free;hideScooter();hideHero();endVenue();headView=false;
 car.walking=false;cycleCam=0;armReach=0.;hide=false;
 if(!jump(goal,-1))jump(stops[12].point,12);
 camera(0.);
}
void scootView(double dt){
 P p=here(),u(cos(car.heading),sin(car.heading));
 bool deck=false;
 scooterPitch=FMath::Clamp(atan2(surface(p+u*.59,deck)-surface(p-u*.61,deck),1.2),-.23,.23);
 scootPose(true,p,lastZ,car.heading);
 details(p);showKerb(p);cycleStands(p);lightStreet();
 bool intro=runPhase==RunPhase::Brief;
 double ang=car.heading+steerLook+(intro?-1.98-.61*FMath::SmoothStep(0.,5.,legTime):cycleCam==2?1.32:PI);
 P behind(cos(ang),sin(ang));
 double pull=intro?3.98:cycleCam==2?3.69:4.09+FMath::Abs(car.speed)*.044;
 for(double a=.88;a<pull;a+=.19)if(!free(p+behind*a,.18,true)){pull=FMath::Max(.65,a-.23);break;}
 V eye=pos(p+behind*pull,lastZ+(intro?1.13+.35*sin(legTime*.66):cycleCam==2?1.16:2.07+.3*tilt));
 V target=pos(p+u*(intro?.025:cycleCam==2?.28:1.93),lastZ+(intro?.91:1.04)+tilt);
 if(cycleCam==1){
  eye=pos(p+u*.096,lastZ+1.598);
  target=eye+V(cos(car.heading+steerLook),sin(car.heading+steerLook),tilt-.17+scooterPitch*.6)*9.;
 }
 eye.Z=FMath::Max(eye.Z,terrain(P(eye.X,eye.Y))+.45);
 skylineView(eye,target,intro?66.:cycleCam==1?84.:cycleCam==2?54.:70.+.46*FMath::Abs(car.speed));
}
double redGap()const{
 for(const auto& pole:ridePath.stops){
  double gap=pole.s-roadS;
  if(gap<-.4||gap>45.)continue;
  if(observedLight(pole.group,pole.phase)!=SeoulRoads::Lamp::Green)return FMath::Max(0.,gap);
 }
 return 1.e5;
}
double laneHazard(P f,double z)const{
 double nearest=99.;
 auto consider=[&](P q,double fore,double radius){
  P delta=q-here();double x=delta|f;
  if(x>0&&x<nearest+fore&&FMath::Abs(cross(delta,f))<radius)nearest=FMath::Max(.0,x-fore);
 };
 for(const auto& m:traffic)if(m.live&&FMath::Abs(m.z-z)<2.2)consider(m.point,3.42,1.38);
 for(auto& w:walkers)if(w.live)consider(w.p,1.18,.77);
 for(auto& w:commuters)if(w.live)consider(w.p,1.15,.78);
 return nearest;
}
void rideStep(double dt,double gas,double turn,bool brake,bool follow){
 P p=here();auto arc=ridePath.nearest(xy(p),FMath::Max(0.,roadS-55.),roadS+72.);
 double offset=sqrt(arc.score);
 if(offset>14.)arc=ridePath.nearest(xy(p));
 offset=sqrt(arc.score);roadS=arc.s;
 cityGuide=follow&&offset<1.85;heldLight=yielding=false;
 if(follow&&!cityGuide)riderFlash(TEXT("Return to route    R"));
 double distance=ridePath.length()-roadS;
 double velocity=car.speed;
 bool wet=dateIndex>=0&&archive[dateIndex].wet();
 double adhesion=wet?.72:1.;
 double theta=car.heading,aimTurn=turn*.55/(1.+velocity*velocity*.007);
 double gap=offset<3.?redGap():1.e5;
 P f(cos(theta),sin(theta));
 if(cityGuide){
  P h=pt(ridePath.heading(roadS)),l=pt(ridePath.heading(roadS+10.));
  double bend=FMath::Abs(atan2(cross(h,l),h|l));
  double limit=FMath::Min(11.7,network.links[ridePath.at(roadS).id].speed*.95);
  double goalSpeed=FMath::Min(limit/(1.+.97*bend),sqrt(7.6*adhesion*FMath::Max(0.,distance-.14)));
  gas=FMath::Clamp((goalSpeed-velocity)*1.43,-1.,1.);
  aimTurn=FMath::Clamp(atan2(cross(f,h),f|h)*.81,-.46,.46);
 }
 scooterTurn+=FMath::Clamp(aimTurn-scooterTurn,-dt*2.84,dt*2.84);
 double hazard=FMath::Min(laneHazard(f,lastZ),stopBeforeStripes(p,f,lastZ,velocity));
 if(busBlock(p+f*2.1,.68))hazard=0.;
 if(gap<velocity*velocity/(12.*adhesion)+.71||hazard<velocity*velocity/(12.*adhesion)+.66){
  brake=true;heldLight=gap<=hazard;yielding=!heldLight;
 }
 double drag=.14+.006*velocity*velocity;
 double torque=gas>0.?gas*5.1-9.81*sin(scooterPitch):gas*8.13*adhesion;
 double accel=brake?-8.5*adhesion:torque-drag;
 double next=FMath::Clamp(velocity+dt*accel,0.,wet?13.:16.);
 double travel=FMath::Min(next*dt,FMath::Min(gap,hazard));
 double yaw=next*tan(scooterTurn)/1.20;
 P q=p+P(cos(theta+dt*yaw*.5),sin(theta+dt*yaw*.5))*travel;
 double nextYaw=theta+yaw*dt;
 if(cityGuide&&travel>0.){
  travel=FMath::Min(travel,distance);
  double nextS=roadS+travel;
  q=p+(pt(ridePath.at(nextS).p)-p)*FMath::Clamp(travel/FMath::Max(.001,(pt(ridePath.at(nextS).p)-p).Size()),0.,1.);
  P h=pt(ridePath.heading(nextS));nextYaw=atan2(h.Y,h.X);
  yaw=FMath::UnwindRadians(nextYaw-theta)/dt;
  if(distance<.24)next=0.;
 }
 bool deck=false;double h=surface(q,deck);
 bool clear=within(q)&&FMath::Abs(h-lastZ)<.56;
 for(double a:{-.45,0.,.47}){
  P probe=q+P(cos(nextYaw),sin(nextYaw))*a;
  if(!free(probe,.242,deck)||(!deck&&hitsDock(probe,.24)))clear=false;
 }
 if(clear){
  car.x=q.X;car.y=q.Y;lastZ=h;car.heading=nextYaw;scooterWheel+=travel/.276;
  lastClear=roadS;
 }else{
  if(velocity>1.8){integrity=FMath::Max(0.,integrity-7.);riderFlash(TEXT("Impact    -7 condition"));}
  next=0.;riderFlash(TEXT("Obstruction   /   Steer around or R to recover"));
 }
 if(!cityGuide&&velocity>7.&&FMath::Abs(yaw)*velocity>6.)integrity=FMath::Max(0.,integrity-7.*dt);
 serviceBrake=brake||gas<-.23;car.speed=next;
 scooterLean+=FMath::Clamp(-atan(next*yaw/9.81)-scooterLean,-2.35*dt,2.35*dt);
 scooterLean=FMath::Clamp(scooterLean,-.46,.46);
}
void recoverRide(){
 for(double stepBack:{0.,2.,4.,7.,11.,18.,26.,45.,90.,1000.}){
  double s=FMath::Max(0.,lastClear-stepBack);
  P q=pt(ridePath.at(s).p);bool deck=false;double h=surface(q,deck);
  if(free(q,.4,deck)&&!busBlock(q,.84)){
   seatAt(q,pt(ridePath.heading(s)),h);roadS=s;scooterTurn=scooterLean=0.;
   integrity=FMath::Max(0.,integrity-4.);riderFlash(TEXT("Recovered   /   -4 condition"));return;
  }
 }
}
