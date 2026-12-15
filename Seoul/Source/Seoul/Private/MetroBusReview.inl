double busElapsed=0;
int tripIndex=0;
void inspectBus(double dt){
 using namespace SeoulBus;
 const int ids[]={4269,1281,103};
 auto fail=[&](const TCHAR* why){
  UE_LOG(LogTemp,Error,TEXT("BUS_FAIL %s %d shot %d state %d s %.2f t %.2f"),why,service,shot,int(trip.phase),trip.along,busElapsed);
  stage=9;FPlatformMisc::RequestExit(false);
 };
 if(stage==9)return;
 if(!stage&&!tripIndex){
  findLine=TEXT("02137");searchBus();busIndex=matches.IndexOfByKey(4269);
  if(busIndex<0){fail(TEXT("number search"));return;}
  schedule=true;clock=0;stage=6;return;
 }
 if(stage==6){
  clock+=dt;if(clock<1.4)return;
  FScreenshotRequest::RequestScreenshot(review/TEXT("Finder.png"),false,false);stage=7;return;
 }
 if(stage==7){if(FScreenshotRequest::IsScreenshotRequested())return;schedule=false;stage=0;}
 if(tripIndex==3){
  UE_LOG(LogTemp,Display,TEXT("BUS_OK %s"),*review);stage=9;FPlatformMisc::RequestExit(false);return;
 }
 if(!stage){
  if(lines.Num()!=4340||!waitBus(ids[tripIndex])){fail(TEXT("stop"));return;}
  illuminate((tripIndex+1)%3);signalClock=0;busElapsed=0;shot=0;stage=1;clock=0;
  rideTick(0);return;
 }
 auto capture=[&](){return review/FString::Printf(TEXT("Bus_%d_%d.png"),tripIndex,shot);};
 clock+=dt;
 if(stage==2){
  if(!FScreenshotRequest::IsScreenshotRequested()&&IFileManager::Get().FileSize(*capture())>2100){
   if(++shot==7){
    if(riding||!car.walking||trip.count!=(tripIndex==2?2:1)||!free(here(),.23)){fail(TEXT("alighting"));return;}
    UE_LOG(LogTemp,Display,TEXT("BUS_STOP %d stops %d metres %.1f time %.1f"),lines[service].line,trip.count,trip.travel,busElapsed);
    tripIndex++;stage=0;
   }else stage=1;
   clock=0;
  }else if(clock>12.)fail(TEXT("capture"));
  return;
 }
 if(stage==3){
  if(clock<.38)return;
  stage=2;clock=0;FScreenshotRequest::RequestScreenshot(capture(),false,false);return;
 }
 if(shot==0&&clock<.5)return;
 for(int j=0;j<12;j++){
  constexpr double delta=1./20.;
  if(shot==2&&!riding&&!boardBus()){fail(TEXT("boarding"));return;}
  if(shot==4&&tripIndex==1&&!trip.bell)boardBus();
  viewBus=shot==2?1:shot==3?0:shot==4?2:3;
  rideTick(delta);busElapsed+=delta;
  if(service<0||busElapsed>245.){fail(TEXT("lost"));return;}
  if(trip.doors()>.01&&trip.velocity>.001){fail(TEXT("door"));return;}
  bool take=shot==0?trip.first-trip.along<8.:shot==1?trip.phase==Pickup&&trip.dwell>1.52:
   shot==2?trip.phase==Running&&trip.along-trip.first>14.:
   shot==3?trip.along-trip.first>(trip.last-trip.first)*.41:
   shot==4?trip.along-trip.first>(trip.last-trip.first)*.7:
   shot==5?trip.last-trip.along<27.&&trip.count==(tripIndex==2?1:0):!riding;
  if(take){
   UE_LOG(LogTemp,Display,TEXT("BUS_SHOT %d %d idx %d s %.2f time %.2f"),tripIndex,shot,service,trip.along,busElapsed);
   stage=3;clock=0;return;
  }
 }
}
void recordBus(double dt){
 if(stage==9||FScreenshotRequest::IsScreenshotRequested())return;
 constexpr double delta=1./24.;
 auto finish=[&](bool ok){
  if(ok&&FFileHelper::SaveArrayToFile(pcm,*(review/TEXT("Street.pcm")))){
   UE_LOG(LogTemp,Display,TEXT("BUS_FILM_OK frames %d %s"),frame,*review);
  }else {UE_LOG(LogTemp,Error,TEXT("BUS_FILM_FAIL %d"),frame);}
  stage=9;FPlatformMisc::RequestExit(false);
 };
 if(!stage){
  if(!waitBus(4269)){finish(false);return;}
  hide=true;illuminate(1);signalClock=0.;rideTick(0.);stage=1;clock=0;return;
 }
 if(stage==1){clock+=dt;if(clock<1.8)return;stage=2;clock=0;}
 for(int n=0;n<10;n++){
  if(service<0||busElapsed>166.){finish(false);return;}
  if(trip.phase==SeoulBus::Pickup&&trip.dwell>2.87&&!riding&&!boardBus()){finish(false);return;}
  double dist=trip.along-trip.first,remain=trip.last-trip.along;
  viewBus=dist<48.?1:dist<212.?0:remain>64.?2:3;
  rideTick(delta);busElapsed+=delta;
  if(trip.phase==SeoulBus::Drop&&trip.dwell>3.67){finish(true);return;}
  bool show=dist<50.||(dist>121.&&dist<210.)||(dist>290.&&dist<339.)||remain<62.;
  if(trip.phase==SeoulBus::Running&&trip.velocity<.4)clock+=delta;else clock=0;
  int16 samples[1000];streetSound(samples,1000,0.,false);
  if(!show||clock>1.05)continue;
  pcm.Append(reinterpret_cast<uint8*>(samples),sizeof(samples));
  FString file=review/FString::Printf(TEXT("Street_%04d.png"),++frame);
  FScreenshotRequest::RequestScreenshot(file,false,false);return;
 }
}
