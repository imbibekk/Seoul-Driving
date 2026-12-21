// A paired fixed-camera check across a 38 m trim refresh and four recorded hours.
 void lightStudyTick(double dt){
  static constexpr int hours[]={2967,2967,2971,4196,2973};
  int group=shot/5,view=shot%5,town=group==0?25:group-1;
  auto failStudy=[&](const TCHAR* why){UE_LOG(LogTemp,Error,TEXT("STUDY_FAILED %d %s"),shot,why);FPlatformMisc::RequestExit(false);};
  if(group>25||(group>0&&FParse::Param(FCommandLine::Get(),TEXT("QuickStudy")))){
   UE_LOG(LogTemp,Display,TEXT("STUDY_OK %d %d %s"),shot,litTiles,*review);FPlatformMisc::RequestExit(false);return;
  }
  FString file=review/FString::Printf(TEXT("Study_%02d_%d.png"),town,view);clock+=dt;
  if(stage==0){
   if(!view){
    aerial=false;first=false;hide=true;
    if(!jump(stops[town].point,town)){failStudy(TEXT("Travel"));return;}
   }
   if(view!=1){
    pulseHour(hours[view]);
    for(int n=0;n<52;n++){bustle(.033);footfall(.033);}
    camera(0);rainField(.01);waterTick(.01);skyGrade(.01);
   }
   if(view==0){
    P previous=here()-P(cos(car.heading),sin(car.heading))*38.15;
    focus=P(1.e8,1.e8);details(previous);
   }
   if(view==1){
    details(here());
    if((focus-here()).Size()>.01){failStudy(TEXT("Detail refresh"));return;}
   }
   if(missingLight||litTiles==0||!tiles.Contains(cell(here()))){failStudy(TEXT("Transport"));return;}
   if(view==3){
    TArray<uint8> preview;
    for(int n=0;n<35;n++){
     int16 outSamples[2048];stereoStreet(outSamples,1024,.11,false);
     preview.Append(reinterpret_cast<uint8*>(outSamples),sizeof(outSamples));
    }
    if(!FFileHelper::SaveArrayToFile(preview,*(file+TEXT(".pcm")))){failStudy(TEXT("Audio"));return;}
   }
   int beamCount=0;for(auto* lamp:beams)if(lamp->IsVisible()&&lamp->CastShadows)++beamCount;
   UE_LOG(LogTemp,Display,TEXT("STUDY_FRAME %d %d %d %.2f %.2f %d %d %d %d"),town,view,hours[view],car.x,car.y,foundScraps,beamCount,tiles.Num(),litTiles);
   stage=1;clock=0;ticks=0;
  }else if(stage==1&&++ticks>=(view==1?10:view==0?32:19)){
   UE_LOG(LogTemp,Display,TEXT("SKY_TIMING %d %d %d %.3f"),town,view,ticks,1000.*clock/ticks);
   FScreenshotRequest::RequestScreenshot(file,false,false);stage=2;clock=0;
  }else if(stage==2&&!FScreenshotRequest::IsScreenshotRequested()&&IFileManager::Get().FileSize(*file)>4096){
   ++shot;stage=0;clock=0;
  }else if(clock>45.)failStudy(TEXT("Timeout"));
 }
