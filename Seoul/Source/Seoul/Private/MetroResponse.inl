// Start at a measured point on an existing visitor route. Keep the route
// and its elevation so the road below a viaduct cannot catch the player.
bool locateDrive(double at,bool recovery=false){
 if(!routing()||!FMath::IsFinite(at)||at<0.||at>=gps.length()-3.)return false;
 const auto sample=gps.at(at);
 const auto dir=gps.heading(at);
 const P p=planar(sample.p);
 if(recovery){
  if((p-here()).SizeSquared()>30.*30.||!tiles.Contains(cell(p))||!routeLevel(sample,here(),lastZ))return false;
 }else if(!stream(p,true))return false;
 const double previous=lastZ;
 lastZ=sample.z+.137;
 bool upper=false;
 const double h=surface(p,upper);
 P along=planar(dir);
 // Probe only. An unsuccessful recovery must not change any live state.
 const double error=FMath::Abs(h-lastZ);
 lastZ=previous;
 if(error>1.||!within(p)||!roadClear(p,.92,h,upper)||
    !roadClear(p+along*1.49,.85,h,upper)||!roadClear(p-along*1.49,.85,h,upper)){
  if(!recovery)stream(here(),true);
  return false;
 }
 if(recovery){
  if(!upper&&(hitsDock(p,.89)||islandOverlap(p,CityFleet::chassis[personal.model].length,along)||!openForSpawn(p)))return false;
  if(FMath::Abs(h-busZ)<2.7&&busCarContact(p,along,1.))return false;
  const auto body=personalSpace(p,along);
  for(const auto& m:traffic)if(m.live&&SeoulFlow::sameSurface(h-.137,m.z)&&body.gap(footprint(m))<1.)return false;
  if(nearCommuter(p,4.))return false;
  for(const auto& w:walkers)if(w.live&&(w.p-p).SizeSquared()<16.)return false;
  grants[driverSlot]={};intents[driverSlot]={};reservationIn=0.;driverWaiting=0.;
  offRoute=0.;
 }
 car.x=p.X;car.y=p.Y;car.heading=atan2(dir.y,dir.x);
 car.steer=car.speed=0.;lastZ=h;gpsS=at;parked=p;parkYaw=car.heading;
 locate();if(!recovery){resetPeople();resetZebras();}readLimit();camera(0.f);
 UE_LOG(LogTemp,Display,TEXT("DRIVE_START s=%.2f xy=%.2f,%.2f z=%.2f"),at,car.x,car.y,h);
 return true;
}
bool recoverDrive(){
 if(!routing()||race||job.live()||car.walking||aerial||riding||withBus||pilotMode!=PilotMode::Human||
    FMath::Abs(car.speed)>.5||taxi.state!=SeoulTaxi::Free)return false;
 // Never advance through a queue. Try the route behind us on the same level.
 for(double back=3.;back<=24.&&gpsS>=back;back+=3.)if(locateDrive(gpsS-back,true))return true;
 return false;
}
bool responseReview=false;
int reviewFrames=0;
double reviewClock=0.,reviewTimer=0.,reviewStart=0.;
void responseControls(Hongdae::Input& keys,double delta){
 double now=FPlatformTime::Seconds();
 if(reviewFrames>0)UE_LOG(LogTemp,Display,TEXT("RESPONSE %d %.3f %.3f %.3f %.3f %.3f %s"),
   reviewFrames,(now-reviewTimer)*1000.,reviewClock,gpsS,car.speed,car.heading,lastDriveBlock);
 reviewTimer=now;
 ++reviewFrames;
 keys={};
 if(reviewFrames==12&&FParse::Param(FCommandLine::Get(),TEXT("RecoveryCheck"))){
  const double before=gpsS;
  if(!recoverDrive()||gpsS>=before||car.speed!=0.||!routing()){
   UE_LOG(LogTemp,Error,TEXT("RECOVERY_FAIL"));FPlatformMisc::RequestExit(false);return;
  }
  UE_LOG(LogTemp,Display,TEXT("RECOVERY_OK back=%.2f"),before-gpsS);
 }
 if(reviewFrames<=15){reviewStart=gpsS;return;}
 reviewClock+=FMath::Min(delta,.15);
 keys.drive=1.;
 const double look=FMath::Clamp(3.+car.speed*.46,4.,12.);
 const auto deltaXY=planar(gps.at(gpsS+look).p)-here();
 const double diff=std::remainder(atan2(deltaXY.Y,deltaXY.X)-car.heading,2.*PI);
 keys.turn=FMath::Clamp(atan(2.*car.wheelbase*sin(diff)/look)/FMath::Min(.52,atan(car.wheelbase*car.lateralLimit/FMath::Max(1.,car.speed*car.speed))),-1.,1.);
 if(gpsS>reviewStart+163.||reviewClock>20.||reviewFrames>2400){
  UE_LOG(LogTemp,Display,TEXT("RESPONSE_END moved=%.2f elapsed=%.3f"),gpsS-reviewStart,reviewClock);
  FPlatformMisc::RequestExit(false);
 }
}
