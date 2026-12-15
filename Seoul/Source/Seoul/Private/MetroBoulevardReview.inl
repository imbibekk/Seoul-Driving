void streetCheck(double dt){
 if(stage==9||FScreenshotRequest::IsScreenshotRequested())return;
 auto fail=[&](const TCHAR* msgText){UE_LOG(LogTemp,Error,TEXT("BOULEVARD_FAIL site %d %s"),blvdSample,msgText);stage=9;FPlatformMisc::RequestExit(false);};
 if(FParse::Param(FCommandLine::Get(),TEXT("RecordedLimits"))){
  struct Probe{double x,y;int posted;};
  const Probe tests[]={{6645.,3411.6,10},{4014.955,10026.95,25},{3071.24,6781.84,35},
     {-7969.53,12109.74,45},{2365.205,10910.96,55},{7262.93,-4241.43,65},{12018.455,-4670.545,75}};
  if(blvdSample==UE_ARRAY_COUNT(tests)){
   UE_LOG(LogTemp,Display,TEXT("SPEED_CHECK_OK %d %s"),blvdSample,*review);
   stage=9;FPlatformMisc::RequestExit(false);return;
  }
  const Probe& t=tests[blvdSample];
  if(!stage){
   if(!jump(P(t.x,t.y),-1)){fail(TEXT("road unavailable"));return;}
   if(roadLimit!=t.posted){UE_LOG(LogTemp,Error,TEXT("SPEED_MISMATCH read %d expected %d"),roadLimit,t.posted);fail(TEXT("matching"));return;}
   assistLimit=true;hide=false;notice=0;
   // Test steady throttle in the posted segment. The two longest checks start at rest.
   car.speed=t.posted==10||t.posted==45?0.:t.posted/3.6-.8;
   Hongdae::Input pedal;pedal.drive=1.;
   for(int tick=0;tick<160;tick++){
    drive(.025,pedal);
    if(roadLimit!=t.posted||car.speed*3.6>t.posted+.05){fail(TEXT("excess"));return;}
    if(tick>34&&car.speed*3.6>t.posted-.01)break;
   }
   if(car.speed*3.6<t.posted-.06){fail(TEXT("speed not reached"));return;}
   UE_LOG(LogTemp,Display,TEXT("SUPPORT_REVIEW checked %d shifted %d clear %d"),dryLocations,shiftedLocations,clearSpans);
   UE_LOG(LogTemp,Display,TEXT("SPEED_SAMPLE %d measured %.4f x %.3f y %.3f"),roadLimit,car.speed*3.6,car.x,car.y);
   camera(0);clock=0;stage=1;return;
  }
  clock+=dt;if(clock<1.)return;
  FScreenshotRequest::RequestScreenshot(review/FString::Printf(TEXT("Speed_%02d.png"),t.posted),false,false);
  blvdSample++;stage=0;return;
 }
 bool shortSet=FParse::Param(FCommandLine::Get(),TEXT("QuickStreets"));
 const int sequence[]={25,29,30,9,21,16,27,0,6,23,19,17,22,24,3,11,26,31,1,2,4,5,7,8,10,12,13,14,15,18,20,28};
 if(blvdSample>=(shortSet?6:32)){
  if(!oldPaint&&stage!=6&&stage!=7){
   if(!jump(stops[25].point,25)||roadLimit!=50){fail(TEXT("limit"));return;}
   illuminate(1);assistLimit=true;hide=false;notice=0;
   Hongdae::Input pedal;pedal.drive=1.;
   for(int k=0;k<110;k++){drive(.04,pedal);if(roadLimit!=50||car.speed*3.6>50.05){fail(TEXT("hold"));return;}}
   if(car.speed*3.6<49.8){fail(TEXT("speed"));return;}
   camera(0);UE_LOG(LogTemp,Display,TEXT("BOULEVARD_LIMIT %.4f"),car.speed*3.6);
   clock=0;stage=6;return;
  }
  if(stage==6){
   clock+=dt;if(clock<1.38)return;
   FScreenshotRequest::RequestScreenshot(review/TEXT("Limiter.png"),false,false);stage=7;return;
  }
  UE_LOG(LogTemp,Display,TEXT("BOULEVARD_OK %d legacy %d %s"),blvdSample,int(oldPaint),*review);stage=9;FPlatformMisc::RequestExit(false);return;
 }
 int n=sequence[blvdSample];
 auto snap=[&](){return review/FString::Printf(TEXT("Street_%02d_%d.png"),n,shot);};
 if(!stage){
  hide=true;shot=0;aerial=false;first=false;illuminate(1);
  if(!jump(stops[n].point,n)){fail(TEXT("spawn"));return;}
  if(!free(here(),.72,true)){fail(TEXT("space"));return;}
  for(int k=0;k<10;k++)bustle(.05);
  camera(0);
  UE_LOG(LogTemp,Display,TEXT("BOULEVARD_SITE %d x %.3f y %.3f angle %.5f limit %d"),n,car.x,car.y,car.heading,roadLimit);
  stage=1;clock=0;return;
 }
 clock+=dt;
 if(stage==2){
  if(IFileManager::Get().FileSize(*snap())<16384){if(clock>12.)fail(TEXT("capture"));return;}
  if(++shot>=(blvdSample<8?4:1)){blvdSample++;stage=0;return;}
  illuminate(shot==1?0:shot==2?2:1);camera(0);stage=1;clock=0;
  if(shot==3){
   P u(cos(car.heading),sin(car.heading));
   V eye=pos(here()-u*4.,lastZ+13.5),look=pos(here()+u*6.7,lastZ+.15);
   owner->Eye->SetWorldLocationAndRotation(eye*100.,(look-eye).Rotation());
  }
  return;
 }
 if(clock<(shot?.48:1.18))return;
 FScreenshotRequest::RequestScreenshot(snap(),false,false);clock=0;stage=2;
}

void streetFilm(double dt){
 if(stage==9||FScreenshotRequest::IsScreenshotRequested())return;
 struct StreetCut{int site,light,view,frames;double start;};
 const StreetCut cuts[]={{25,1,0,112,4.},{25,0,1,92,7.},{16,1,0,87,2.},{29,1,0,104,6.},{30,2,1,92,4.},{27,0,2,102,9.},{9,1,3,94,5.},{25,2,4,96,7.},{29,2,1,109,7.},{30,1,0,108,5.}};
 constexpr double stepTime=1./24.;
 if(blvdSample>=int(sizeof(cuts)/sizeof(cuts[0]))){
  if(FFileHelper::SaveArrayToFile(pcm,*(review/TEXT("Street.pcm")))){
   UE_LOG(LogTemp,Display,TEXT("BOULEVARD_FILM_OK frames %d %s"),frame,*review);
  }
  stage=9;FPlatformMisc::RequestExit(false);return;
 }
 auto& clip=cuts[blvdSample];
 if(!stage){
  hide=true;first=clip.view==1;aerial=false;illuminate(clip.light);
  if(!jump(stops[clip.site].point,clip.site)){stage=9;FPlatformMisc::RequestExit(false);return;}
  first=clip.view==1;
  initial=here();car.speed=clip.start;assistLimit=true;camera(0);stage=1;clock=0;
  for(int i=0;i<14;i++)bustle(.04);
  return;
 }
 if(stage==1){clock+=dt;if(clock<1.45)return;stage=2;}
 Hongdae::Input pedal;pedal.drive=clip.site==16?.24:.53;
 drive(stepTime,pedal);stream(here());bustle(stepTime);footfall(stepTime);camera(stepTime);
 if(clip.view>1){
  P f(cos(car.heading),sin(car.heading)),v(-f.Y,f.X);
  double fraction=double(shot)/clip.frames;
  V eye=pos(here()-f*7.52+v*(2.2-3.6*fraction),lastZ+3.28),target=pos(here()+f*3.,lastZ+.43);
  if(clip.view==2){eye=pos(here()-f*8.22-v*3.9,lastZ+5.6+fraction*4.5);target=pos(here()+f*8.,lastZ+1.);}
  if(clip.view==3){eye=pos(here()-f*5.9-v*(2.92-fraction),lastZ+.828);target=pos(here()+f*3.,lastZ+.68);}
  if(clip.view==4){eye=pos(here()-f*5.1+v*1.3,lastZ+14.6-fraction*6.2);target=pos(here()+f*5.,lastZ+1.);}
  owner->Eye->SetWorldLocationAndRotation(eye*100.,(target-eye).Rotation());owner->Eye->SetFieldOfView(clip.view==3?60:69);
 }
 int16 samples[1000];streetSound(samples,1000,pedal.drive,driverBrake);
 pcm.Append(reinterpret_cast<uint8*>(samples),sizeof(samples));
 FScreenshotRequest::RequestScreenshot(review/FString::Printf(TEXT("Street_%04d.png"),++frame),false,false);
 if(++shot==clip.frames){UE_LOG(LogTemp,Display,TEXT("BLVD_CUT %d %d %.1f"),blvdSample,frame,(here()-initial).Size());blvdSample++;shot=0;stage=0;}
}
