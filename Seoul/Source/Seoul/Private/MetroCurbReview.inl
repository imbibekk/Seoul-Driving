bool rideTest=false;
int testDrops=0,stallTicks=0,skylineFrames=0;
double previousS=0.;
void curbReview(double dt){
 if(stage==99||FScreenshotRequest::IsScreenshotRequested())return;
 bool fast=FParse::Param(FCommandLine::Get(),TEXT("FastCurb"));
 if(shot==26&&stage==0){
  endRide();
  if(!startRide(25)){UE_LOG(LogTemp,Error,TEXT("RIDER_FAILED controls"));stage=98;return;}
  curbAction();
  if(parkRide()){UE_LOG(LogTemp,Error,TEXT("RIDER_FAILED premature park"));stage=98;return;}
  P origin=here();double yaw0=car.heading;
  for(int j=0;j<26;j++)rideStep(.02,1.,.18,false,false);
  for(int j=0;j<29;j++)rideStep(.02,0.,0.,true,false);
  if(car.speed>.01||(here()-origin).Size()<.55||FMath::Abs(car.heading-yaw0)<.012)
   UE_LOG(LogTemp,Error,TEXT("RIDER_FAILED manual handling"));
  recoverRide();
  if(integrity!=96.||car.speed>.01)UE_LOG(LogTemp,Error,TEXT("RIDER_FAILED recovery"));
  UE_LOG(LogTemp,Display,TEXT("RIDER_MANUAL %.2f %.2f"),roadS,integrity);
  endRide();pulseHour(2968);hide=true;
  if(!redWalk()){UE_LOG(LogTemp,Error,TEXT("RIDER_FAILED red plaza"));stage=98;return;}
  stage=96;ticks=0;return;
 }
 if(stage==96){
  bustle(.033);footfall(.033);camera(.033);
  if(++ticks==29){
   if(!fast)FScreenshotRequest::RequestScreenshot(review/TEXT("RedRoad.png"),false,false);
   stage=98;
  }
  return;
 }
 if(shot>=26){
  UE_LOG(LogTemp,Display,TEXT("CURB_END %d fixtures %d red %d %s"),testDrops,streetHardware,redStones,*review);
  stage=99;FPlatformMisc::RequestExit(false);return;
 }
 int id=shot?shot-1:25;
 auto fail=[&](const TCHAR* reason){
  UE_LOG(LogTemp,Display,TEXT("RIDER_FAILED %d %s phase %d at %.2f %.2f %.1f of %.1f v %.1f time %.1f light %d traffic %d"),id,reason,int(runPhase),car.x,car.y,roadS,ridePath.length(),car.speed,tripSeconds,int(heldLight),int(yielding));
  stage=0;shot++;endVenue();hideScooter();
 };
 auto capture=[&](const TCHAR* what){
  if(!fast&&id==25&&(runPhase==RunPhase::Ride||atVenue())){
   TArray<uint8> wav;
   double oldPing=dispatchPing;
   for(int i=0;i<48;i++){
    int16 sound[2000];stereoStreet(sound,1000,0.,false);
    wav.Append(reinterpret_cast<uint8*>(sound),sizeof(sound));dispatchPing+=1./24.;
   }
   dispatchPing=oldPing;
   if(!FFileHelper::SaveArrayToFile(wav,*(review/(FString(what)+TEXT(".pcm")))))UE_LOG(LogTemp,Error,TEXT("RIDER_FAILED audio"));
  }
  if(!fast)FScreenshotRequest::RequestScreenshot(review/FString::Printf(TEXT("Run_%02d_%s.png"),id,what),false,false);
 };
 if(!stage){
  if(!startRide(id)){fail(TEXT("start"));return;}
  pulseHour(id==25?2971:id%4==1?4196:id%4==2?2971:2967);
  if(!fast)for(int j=0;j<16;j++){bustle(.05);footfall(.05);}
  riderLine(0);stage=1;clock=0;ticks=stallTicks=skylineFrames=0;previousS=0.;hide=false;
  if(fast){for(auto& q:traffic)if(q.live)q.retire();for(auto& w:walkers)w.live=false;for(auto& w:commuters)w.live=false;}
  return;
 }
 ++ticks;
 if(stage==1){
  legTime=.83;scootView(.04);
  if(!fast&&ticks<22)return;
  capture(TEXT("Intro"));stage=2;ticks=0;return;
 }
 if(stage==2){
  curbAction();if(runPhase!=RunPhase::Ride){fail(TEXT("accept"));return;}
  stage=3;ticks=0;return;
 }
 if(stage==3){
  if(skylineFrames>0){
   scootView(.03);if(--skylineFrames==0)capture(TEXT("Road"));return;
  }
  for(int j=0;j<(fast?310:110);j++){
   double delta=1./50.;tripSeconds+=delta;legTime+=delta;dispatchPing+=delta;
   rideStep(delta,0.,0.,false,true);
   if(j%5==0){
    if(!fast){bustle(.10);fastDuty=j%55!=0;footfall(.10);fastDuty=false;}
    else signalClock+=.1;
   }
   if(j%25==0)stream(here());
   if(roadS-previousS>.3){stallTicks=0;previousS=roadS;}else ++stallTicks;
   if(roadS>ridePath.length()*.49&&!ticks){ticks=1;}
   if(roadS>=ridePath.length()-.285&&car.speed<.9){
    stage=4;ticks=0;break;
   }
   if(stallTicks>1720||tripSeconds>290.){
    for(auto& m:traffic)if(m.live&&(m.point-here()).Size()<10.)UE_LOG(LogTemp,Display,TEXT("BLOCK motor %.1f %.1f %.2f"),m.point.X-car.x,m.point.Y-car.y,m.speed);
    for(auto& w:walkers)if(w.live&&(w.p-here()).Size()<3.)UE_LOG(LogTemp,Display,TEXT("BLOCK person %.1f %.1f"),w.p.X-car.x,w.p.Y-car.y);
    for(auto& w:commuters)if(w.live&&(w.p-here()).Size()<3.)UE_LOG(LogTemp,Display,TEXT("BLOCK zebra %.1f %.1f"),w.p.X-car.x,w.p.Y-car.y);
    fail(TEXT("ride"));return;
   }
  }
  if(!fast&&stage==3&&roadS>ridePath.length()*.41&&skylineFrames==0&&clock==0.){
   skylineFrames=15;clock=1.;
  }
  scootView(.04);return;
 }
 if(stage==4){
  if(!parkRide()){fail(TEXT("park"));return;}
  runWorld(.04);stage=5;ticks=0;return;
 }
 if(stage==5){
  runWorld(.033);
  if(!fast&&ticks<20)return;
  capture(TEXT("Street"));stage=6;ticks=0;return;
 }
 if(stage==7&&!fast&&ticks<=18){
   runWorld(.04);if(ticks==18)capture(TEXT("Stairs"));return;
  }
  if(stage==6||stage==7){
  for(int k=0;k<18;k++){
   tripSeconds+=.02;legTime+=.02;dispatchPing+=.02;
   dismountStep(.02,1.,0.,true);
   if(stageS>footRoute.length()-.073)break;
  }
  runWorld(.05);
  if(ticks>79){fail(TEXT("walk"));return;}
  if(stageS<footRoute.length()-.073)return;
  curbAction();ticks=0;
  if(runPhase==RunPhase::Club){stage=7;return;}
  if(runPhase!=RunPhase::Exchange){fail(TEXT("exchange"));return;}
  stage=8;return;
 }
 if(stage==8){
  legTime+=fast?.25:.0625;runWorld(.05);
  if(runPhase!=RunPhase::Receipt)return;
  if(stars[id]<1||!cargoBox->IsVisible()||(!specialRun()&&(!orderPoint()||!barista.mesh->IsVisible()))){fail(TEXT("receipt"));return;}
  capture(TEXT("Counter"));
  ++testDrops;UE_LOG(LogTemp,Display,TEXT("RIDER_OK %d %.1f %.1f %d stores %d"),id,ridePath.length(),tripSeconds,stars[id],litShops);
  stage=0;shot++;
 }
}
