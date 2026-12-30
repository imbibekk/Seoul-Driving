int railTest=0;
void inspectTrains(double dt){
 if(stage==9)return;
 auto fail=[&](const TCHAR* why){UE_LOG(LogTemp,Error,TEXT("RAIL_FAIL %s %d shot %d"),why,railTest,shot);stage=9;FPlatformMisc::RequestExit(false);};
 bool preview=FParse::Param(FCommandLine::Get(),TEXT("RailPreview"));
 const bool campusOnly=FParse::Param(FCommandLine::Get(),TEXT("CampusPair"));
 if(campusOnly&&departures.Num()!=22){fail(TEXT("missing station 209"));return;}
 if(railTest>=(campusOnly?2:preview?3:departures.Num())){UE_LOG(LogTemp,Display,TEXT("RAIL_OK %d %s"),railTest,*review);stage=9;FPlatformMisc::RequestExit(false);return;}
 if(!stage&&!railTest){
  railMenu=true;stage=4;clock=0;return;
 }
 clock+=dt;
 if(stage==4){
  if(clock<1.55)return;
  FScreenshotRequest::RequestScreenshot(review/TEXT("Elevated.png"),false,false);stage=5;return;
 }
 if(stage==5){if(FScreenshotRequest::IsScreenshotRequested())return;railMenu=false;stage=0;}
 if(!stage){
  int samples[]={0,10,16};railSelection=campusOnly?20+railTest:preview?samples[railTest]:railTest;
  illuminate((railTest+1)%3);
  if(!catchTrain()||!onTrain||riderInfo.doors<.99){fail(TEXT("board"));return;}
  stage=1;shot=0;clock=0;return;
 }
 auto& d=departures[railSelection];auto& r=tracks[d.line];
 auto capture=[&](){return review/FString::Printf(TEXT("Rail_%02d_%d.png"),railSelection,shot);};
 if(stage==2){
  if(FScreenshotRequest::IsScreenshotRequested()||IFileManager::Get().FileSize(*capture())<2100){
   if(clock>30.)fail(TEXT("screen"));return;
  }
  if(++shot==8){
   UE_LOG(LogTemp,Display,TEXT("RAIL_ARRIVAL %d line %d metres %.2f seconds %.2f stop %d"),railSelection,r.line,r.leg(d.from,d.way),railTime-r.departure(d.from,d.way)-1.68,riderInfo.from);
   alight();if(onTrain||!free(here(),.75,true)){fail(TEXT("leave"));return;}
   railTest++;stage=0;return;
  }
  stage=1;clock=0;
 }
 if(stage==3){
  if(clock<(shot?.14:.63))return;
  FScreenshotRequest::RequestScreenshot(capture(),false,false);stage=2;clock=0;return;
 }
 double sectionLength=r.leg(d.from,d.way);
 const int views[]={0,6,1,3,2,4,5,0};const double ratios[]={0.,0.,.11,.23,.34,.55,.78,1.};
 for(int k=0;k<24;k++){
  if(shot)railCameraTick(.125);
  if(!onTrain||riderInfo.speed>20.001||(riderInfo.speed>0.&&riderInfo.doors>.001)||stockLine!=d.line){fail(TEXT("motion"));return;}
  if(railTime-r.departure(d.from,d.way)>200.){fail(TEXT("timeout"));return;}
  if(shot==1?riderInfo.stopAge>=3.2:shot==7?(riderInfo.from==d.from+d.way&&riderInfo.doors>.99):riderInfo.into>=sectionLength*ratios[shot]){
   railView=views[shot];railCameraTick(0);
   UE_LOG(LogTemp,Display,TEXT("RAIL_SHOT %d %d s %.3f speed %.2f doors %.2f"),railSelection,shot,riderInfo.s,riderInfo.speed,riderInfo.doors);
   stage=3;clock=0;return;
  }
 }
}
void recordTrains(double dt){
 if(stage==9||FScreenshotRequest::IsScreenshotRequested())return;
 constexpr double delta=1./24.;
 struct RailCut{int id,view,light,frames;double seconds;};
 const RailCut cuts[]={{0,0,1,68,1.68},{0,6,1,99,1.68},{0,0,1,110,7.},{0,4,1,120,42.},{0,1,1,108,56.},{0,2,1,96,57.},{10,3,0,96,31.},{0,0,0,120,57.},{16,4,2,108,42.},{16,0,1,118,77.2}};
 constexpr int num=sizeof(cuts)/sizeof(cuts[0]);
 if(railTest>=num){
  if(FFileHelper::SaveArrayToFile(pcm,*(review/TEXT("Street.pcm")))){
   UE_LOG(LogTemp,Display,TEXT("RAIL_FILM_OK frames %d %s"),frame,*review);
  }
  stage=9;FPlatformMisc::RequestExit(false);return;
 }
 auto& cut=cuts[railTest];
 if(!stage){
  railSelection=cut.id;illuminate(cut.light);
  if(!catchTrain()){stage=9;FPlatformMisc::RequestExit(false);return;}
  railView=cut.view;railTime+=cut.seconds-1.68;opposingClock+=cut.seconds-1.68;
  hide=true;railCameraTick(0.);stream(here(),true);clock=0;stage=1;return;
 }
 if(stage==1){clock+=dt;if(clock<1.4)return;stage=2;}
 railCameraTick(delta);
 int16 samples[1000];streetSound(samples,1000,0.,false);
 pcm.Append(reinterpret_cast<uint8*>(samples),sizeof(samples));
 FScreenshotRequest::RequestScreenshot(review/FString::Printf(TEXT("Street_%04d.png"),++frame),false,false);
 if(++shot==cut.frames){UE_LOG(LogTemp,Display,TEXT("RAIL_CUT %d %d"),railTest,frame);railTest++;shot=0;stage=0;}
}
