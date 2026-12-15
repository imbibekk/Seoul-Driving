// Automated play uses ordinary throttle, braking, steering and collision checks.
// Replay is deterministic at 24 simulation steps per second.
 int urban=-1;
 double waits=0.,totalYaw=0.;
 bool runReview=false,runCapture=false;
 int ticks=0,nextPhoto=0;
 double runMetres=0,trialLength=0;
 FIntPoint startCell;
 void trial(double dt){
  auto fail=[&](const TCHAR* why){
   UE_LOG(LogTemp,Error,TEXT("DRIVE_CHECK_FAILED %s tick %d s %.2f metres %.2f pos %.2f %.2f z %.2f"),why,ticks,gpsS,runMetres,car.x,car.y,lastZ);
   stage=9;FPlatformMisc::RequestExit(false);
  };
  if(stage==9)return;
  clock+=dt;
  if(stage==0){
   if(!guide(stops[26].point,stops[26].name)||gps.length()<5000.){fail(TEXT("GPS"));return;}
   camera(0);bustle(0);footfall(0);stage=1;clock=0;return;
  }
  if(stage==1){
   if(clock<1.45)return;
   FScreenshotRequest::RequestScreenshot(review/TEXT("Guide.png"),false,false);stage=2;clock=0;return;
  }
  if(stage==2){
   if(FScreenshotRequest::IsScreenshotRequested())return;
   map=true;stage=3;clock=0;return;
  }
  if(stage==3){
   if(clock<.4)return;
   FScreenshotRequest::RequestScreenshot(review/TEXT("Route.png"),false,false);stage=4;clock=0;return;
  }
  if(stage==4){
   if(FScreenshotRequest::IsScreenshotRequested())return;
   map=false;
   FParse::Value(FCommandLine::Get(),TEXT("Urban="),urban);
   int launch=urban<0?27:urban;
   if(launch>31||!jump(stops[launch].point,launch)||!beginRun()){fail(TEXT("start"));return;}
   UE_LOG(LogTemp,Display,TEXT("DRIVE_ROUTE turns %d stops %d"),int(gps.cues.size()),int(gps.stops.size()));
   initial=here();startCell=cell(initial);trialLength=gps.length();
   UE_LOG(LogTemp,Display,TEXT("DRIVE_START route %.2f x %.2f y %.2f"),trialLength,car.x,car.y);
   camera(0);bustle(0);footfall(0);stage=5;clock=0;return;
  }
  if(stage==5&&clock<1.)return;
  if(FScreenshotRequest::IsScreenshotRequested())return;
  stage=6;
  if(journeys>0&&nextPhoto==4){
   if(runMetres<trialLength-13.||car.speed>.6||(urban<0&&(startCell==cell(here())||runMetres<390.))){fail(TEXT("end"));return;}
   if(runCapture&&!FFileHelper::SaveArrayToFile(pcm,*(review/TEXT("Drive.pcm")))){fail(TEXT("audio"));return;}
   UE_LOG(LogTemp,Display,TEXT("DRIVE_MOTION angular degrees %.1f stopped %.1f"),totalYaw*180/PI,waits);
   UE_LOG(LogTemp,Display,TEXT("DRIVE_CHECK_OK distance %.2f speed %.2f transitions %d frames %d %s"),runMetres,car.speed,passes,ticks,*review);
   stage=9;FPlatformMisc::RequestExit(false);return;
  }
  for(int t=0;t<(runCapture?1:5);t++){
   if(!race||++ticks>4200){fail(TEXT("timeout"));return;}
   constexpr double delta=1./24.;
   Hongdae::Input input;
   XY look=gps.at(gpsS+FMath::Max(7.,car.speed*1.16)).p-xy(here());
   double aim=std::remainder(atan2(look.y,look.x)-car.heading,2.*PI);
   input.turn=FMath::Clamp(aim*1.44,-1.,1.);
   double remaining=gps.length()-gpsS;
   double pace=FMath::Min(10.6,SeoulRoads::safeVelocity(remaining,4.,4.6));
   if(urban>=0){
    pace=FMath::Min(pace,8.7);
    for(auto cue:gps.cues)if(cue.s>gpsS-7.&&cue.s<gpsS+13.)pace=FMath::Min(pace,4.8);
    for(auto red:gps.stops)if(red.s>gpsS&&red.s<gpsS+40.){
     if(SeoulRoads::lamp(signalClock,red.group,red.phase)!=SeoulRoads::Lamp::Green)
      pace=FMath::Min(pace,SeoulRoads::safeVelocity(red.s-gpsS,5.2,3.2));
     break;
    }
    P facing(cos(car.heading),sin(car.heading));
    for(auto& other:traffic)if(other.live&&FMath::Abs(other.z-lastZ)<2.){
     P d=other.point-here();
     if((d|facing)>0&&FMath::Abs(cross(facing,d))<2.23)pace=FMath::Min(pace,SeoulRoads::safeVelocity(d|facing,6.,3.2));
    }
   }
   if(remaining<4.8)pace=0;
   input.brake=car.speed>pace+.2||pace<.25;
   input.drive=!input.brake?FMath::Clamp((pace-car.speed)*1.34+.18,0.,1.):0.;
   P prior=here();double lastHeading=car.heading;drive(delta,input);totalYaw+=FMath::Abs(lastHeading-car.heading);if(car.speed<.1)waits+=delta;
   runMetres+=(here()-prior).Size();
   if(!stream(here())){fail(TEXT("stream"));return;}
   navigator(delta);bustle(delta);footfall(delta);notice-=delta;
   if(runCapture){
    int16 samples[1000];cabin.render(samples,1000,car.speed,input.drive,input.brake,false,trafficMix(),false);
    pcm.Append(reinterpret_cast<uint8*>(samples),sizeof(samples));
   }
   if(ticks%120==0)UE_LOG(LogTemp,Display,TEXT("DRIVE_PROGRESS %d %.2f %.2f %.2f"),ticks,gpsS,runMetres,car.speed);
   bool milestone=(nextPhoto==0&&ticks>=26)||(nextPhoto==1&&checkpoint==1)||(nextPhoto==2&&checkpoint==2)||(nextPhoto==3&&journeys>0);
   if(milestone||runCapture){
    camera(delta);
    FString file=runCapture?FString::Printf(TEXT("Run_%04d.png"),ticks):FString::Printf(TEXT("Step_%d.png"),nextPhoto);
    if(milestone)nextPhoto++;
    FScreenshotRequest::RequestScreenshot(review/file,false,false);return;
   }
  }
  camera(dt);
 }
