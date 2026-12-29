bool checkingStops=false;
int boardedSites=0,shownPoles=0;
void stopReview(){
 if(stage==99||FScreenshotRequest::IsScreenshotRequested())return;
 if(shot>=25&&shot<=27){
  if(!stage){
   int hour=shot==25?3067:shot==26?4196:3056;
   pulseHour(hour);hide=true;
   if(shot==27){
    retireBus();withBus=riding=false;
    if(!redWalk()){UE_LOG(LogTemp,Error,TEXT("COMMUTE_ERR walk"));shot++;return;}
   }else if(!commute(15)){UE_LOG(LogTemp,Error,TEXT("COMMUTE_ERR evening"));shot++;return;}
   hide=true;ticks=0;stage=5;
   return;
  }
  rideTick(.031);waterTick(.031);skyGrade(.031);rainField(.031);leafFall(.031);
  if(++ticks==44){
   if(shot==26){
    UE_LOG(LogTemp,Display,TEXT("COMMUTE_RAIN %d %d"),streaks,rings);
    if(!archive[dateIndex].wet()||!veil->IsVisible()||streaks<1)UE_LOG(LogTemp,Error,TEXT("COMMUTE_ERR rain"));
   }
   FScreenshotRequest::RequestScreenshot(review/FString::Printf(TEXT("Extra_%d.png"),shot),false,false);
   shot++;stage=0;
  }
  return;
 }
 if(shot>=28){
  UE_LOG(LogTemp,Display,TEXT("COMMUTE_END %d masts %d %s"),boardedSites,shownPoles,*review);
  stage=99;FPlatformMisc::RequestExit(false);return;
 }
 auto fail=[&](const TCHAR* what){
  UE_LOG(LogTemp,Error,TEXT("COMMUTE_ERR %d %s time %.2f service %d"),shot,what,clock,service);
  stage=0;shot++;
 };
 auto snap=[&](const TCHAR* scene){
  FScreenshotRequest::RequestScreenshot(review/FString::Printf(TEXT("Bus_%02d_%s.png"),shot,scene),false,false);
 };
 if(!stage){
  pulseHour(3056);signalClock=0.;
  if(!commute(shot)){fail(TEXT("start"));return;}
  if(!statsByNode.Contains(lines[service].from)){fail(TEXT("station"));return;}
  int item=statsByNode[lines[service].from];
  auto& boarding=stopStats[item];
  int count=0;
  for(int i=0;i<16;i++)if(awaiting[i].live&&waitingSite[i]==item)++count;
  UE_LOG(LogTemp,Display,TEXT("COMMUTE_GEOMETRY %d %d %d %.3f"),shot,int(boarding.median),int(islandOverlap(here(),.28,P::ZeroVector)),platformFloor(here(),terrain(here())+.137)-terrain(here()));
  UE_LOG(LogTemp,Display,TEXT("COMMUTE_LINE %d %d %d"),shot,lineVolume,int(extraBoarder));
  UE_LOG(LogTemp,Display,TEXT("COMMUTE_SITE %d %d %d %d %d %d %d %d %d %d %d"),shot,boarding.node,boarding.ars,lines[service].line,stopFlow(item,moment,0),stopFlow(item,moment,1),stopFlow(item,moment+19,0),count,waitingCount,actualMasts,actualHeads);
  shownPoles+=actualMasts;hide=false;stage=1;ticks=0;clock=0.;return;
 }
 ++ticks;
 if(stage==1){
  rideTick(.034);clock+=.034;
  if(ticks==21){snap(TEXT("Wait"));stage=2;ticks=0;}
  return;
 }
 if(stage==2){
  for(int k=0;k<10;k++){
   double delta=.05;clock+=delta;
   bustle(delta);fastDuty=k%5!=0;footfall(delta);fastDuty=false;
   if(service<0||clock>86.){fail(TEXT("approach"));return;}
   if(trip.phase==SeoulBus::Pickup&&trip.dwell>1.6){
    auto activity=trip.exchange;
    if(activity.boardPerHour!=lineVolume||activity.boardPerHour<0||FMath::Abs(trip.duration-activity.pickup())>.001){fail(TEXT("demand"));return;}
    UE_LOG(LogTemp,Display,TEXT("COMMUTE_EXCHANGE district=%d line=%d board=%d exits=%d pickup=%.2f drop=%.2f"),shot,lines[service].line,activity.boardPerHour,activity.exitAtStopPerHour,trip.duration,activity.drop());
    if(trip.velocity>.001||trip.doors()<.97||!boardBus()){fail(TEXT("board"));return;}
    stage=3;ticks=0;viewBus=2;hide=true;break;
   }
  }
  camera(.05);return;
 }
 if(stage==3){
  rideTick(.038);
  if(ticks==18){
   if(!riding||!trip.aboard){fail(TEXT("ride"));return;}
   snap(TEXT("Window"));stage=4;ticks=0;
  }
  return;
 }
 if(stage==4){
  for(int j=0;j<12;j++){
   bustle(.05);fastDuty=true;footfall(.05);fastDuty=false;
   if(!riding||service<0||(trip.doors()>.02&&trip.velocity>.001)){fail(TEXT("departure"));return;}
   if(trip.phase==SeoulBus::Running&&trip.travel>trip.first-FMath::Max(0.,trip.first-23.)+.05){
    if(extraBoarder&&(!companion.mesh->IsVisible()||(companion.p-rider.p).Size()<.65)){fail(TEXT("aisle"));return;}
    ++boardedSites;shot++;stage=0;return;
   }
  }
  if(ticks>125)fail(TEXT("depart"));

 }
}
