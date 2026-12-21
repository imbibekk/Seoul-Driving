bool travelReview=false;
double fieldStartTime=0.;
#include "MetroTravelReview.inl"
#include "MetroCallReview.inl"
#include "MetroSiteReview.inl"
#include "MetroTourReview.inl"
void fieldCheck(){
 if(stage==99||FScreenshotRequest::IsScreenshotRequested())return;
 if(districtTourReview){checkDistrictTour();return;}
 if(!stage){
  if(shot==17){
   openCity(false);openFerry();stage=1;ticks=0;
  }else if(shot==18){
   ferryTick(0.,true);ferryTick(6.4,false);stage=1;ticks=0;
   if(!ferry.changing(ferryMinute)||(ferryMarker()-ferryPiers[2].point).Size()>1.)UE_LOG(LogTemp,Error,TEXT("FIELD_ERR missed transfer"));
  }else if(shot==19){
   ferryTick(0.,true);transitMap=ferryMap=false;
   if(!ferryArrived||!launchAtPier(focusPier(),-1))UE_LOG(LogTemp,Error,TEXT("FIELD_ERR Jamsil launch"));
   stage=1;ticks=0;
  }else if(shot==20){
   if(onBoat)dock();
   openCity(false);selectCoach();coachJumpTo(273,14015);
   int n=routeCard().calls.Num();
   selectedCall=(selectedCall+n-1)%n;
   metroCentre=selectedBoarding().point;mapFactor=5.6;
   if(!selectedBoarding().waypoint()||selectedBoarding().leg>=0)UE_LOG(LogTemp,Error,TEXT("FIELD_ERR missing virtual stop"));
   stage=1;ticks=0;
  }else if(shot==15){
   openCity(false);openSignals(1813);siteHour=3056;siteSpeed=1;loadFieldHours(siteHour);
   if(!driveToPin())UE_LOG(LogTemp,Error,TEXT("FIELD_ERR selected approach"));
   leaveSignals();transitMap=false;headView=false;stage=1;ticks=0;
  }else if(shot==13||shot==14){
   openCity(false);openSignals(shot==13?1813:1863);
   siteHour=shot==13?3056:3330;loadFieldHours(siteHour);mapFactor=shot==13?3.1:1.;
   siteSpeed=shot==13?1:0;
   const auto& pick=monitored[chosenSite];
   metroCentre=mapFactor>1.?pick.centre:P(0.,1000.);
   if(!pick.speedLinks.IsValidIndex(siteSpeed)||hourValue(pick.speedLinks[siteSpeed],siteHour)<=0.){
    UE_LOG(LogTemp,Error,TEXT("FIELD_ERR road chart %d"),pick.site);
   }else UE_LOG(LogTemp,Display,TEXT("FIELD_CHART %d speed %.2f"),pick.site,hourValue(pick.speedLinks[siteSpeed],siteHour));
   stage=1;ticks=0;
  }else if(shot>=8){
   transitMap=coachMap=false;
   pulseHour(shot==8?4289:shot==9?3330:shot==10?3320:shot==12?3056:8467);
   int id=shot==8?1813:shot==9?2978:shot==10?3763:shot==12?151:3633;
   if(!fieldStart(id))UE_LOG(LogTemp,Error,TEXT("FIELD_ERR alternate scene %d"),id);
   hide=shot==8||shot==11;headView=false;showKeys=false;
   fieldStartTime=FPlatformTime::Seconds();
   stage=1;ticks=0;
  }else if(shot>=5){
   if(shot==5){
    openCity(false);selectCoach();coachJumpTo(273,14015);mapFactor=5.6;
    auto& stop=selectedBoarding();
    UE_LOG(LogTemp,Display,TEXT("FIELD_LINE line %d index %d section %d distance %d fit %d median %d"),
      routeCard().number,stop.leg,stop.section,stop.metres,stop.fitted(),stop.central());
    if(!stop.fitted()||stop.metres!=544||!stop.central())UE_LOG(LogTemp,Error,TEXT("FIELD_ERR route 273"));
   }else if(shot==6){
    transitMap=coachMap=false;
    if(!waitBus(selectedBoarding().leg))UE_LOG(LogTemp,Error,TEXT("FIELD_ERR wait at 14015"));
    headView=false;hide=false;
   }else if(shot==7){
    openCity(false);
    for(int i=0;i<platforms.Num();i++){
     if(platforms[i].name==TEXT("광화문")&&platforms[i].line==5)originStation=i;
     if(platforms[i].name==TEXT("여의도")&&platforms[i].line==9)arriveStation=i;
    }
    replayMinute=128*1440+8*60+15;railDistrict=platforms[arriveStation].town;planCity();
    UE_LOG(LogTemp,Display,TEXT("FIELD_JOURNEY board %d arrive %d planned %d"),firstTrain,tripEnd,cityPlan.Num());
   }
   stage=1;ticks=0;return;
  }
  if(shot>=3&&shot<5){
   openCity(shot==4);if(shot==3){
    arriveStation=closestPlatform(stops[21].point,21);railDistrict=21;planCity();
   }else{
    for(int i=0;i<fieldAreas.Num();i++)if(fieldAreas[i].code==88)zoneChoice=i;
    mapFactor=4.9;metroCentre=fieldAreas[zoneChoice].centre;
   }
   stage=1;ticks=0;return;
  }
  if(shot<3){
  pulseHour(3056);
  if(!fieldStart(shot==0?20386:shot==1?1813:3633)){
   UE_LOG(LogTemp,Error,TEXT("FIELD_ERR spawn %d"),shot);
   FPlatformMisc::RequestExit(false);return;
  }
  hide=false;headView=false;showKeys=false;
  fieldStartTime=FPlatformTime::Seconds();
  stage=1;ticks=0;
  }
 }
 if(onBoat){boatTick(.033,1.,0.);boatCamera(.033);}
 else{bustle(.033);footfall(.033);camera(.033);}
 skyGrade(.033);rainField(.033);leafFall(.033);++ticks;
 if(stage==1&&ticks>=43){
  bool testingSite=!feedFolder.IsEmpty()&&(shot==1||shot==2||shot==9||shot==12);
  if(testingSite&&fieldSite>=0&&monitored[fieldSite].packet.sent==0&&FPlatformTime::Seconds()-fieldStartTime<11.)return;
  if(shot==0&&!feedFolder.IsEmpty()&&(!fieldHits||mailLabel.ids.IsEmpty()||!fieldFresh)&&FPlatformTime::Seconds()-fieldStartTime<28.)return;
  if(shot==12){
   if(testingSite&&governedHolds<1&&FPlatformTime::Seconds()-fieldStartTime<17.)return;
   UE_LOG(LogTemp,Display,TEXT("FIELD_WALK %d linked frames %d held %d started %d occupied"),governedWalks,governedHolds,governedStarts,occupiedFrames);
   if(occupiedFrames>0)UE_LOG(LogTemp,Error,TEXT("FIELD_ERR occupied crossing"));
  }
  if(shot==1||(shot>=8&&shot<=12)){
   auto* at=fieldRoad.Find(fieldEdge);
   UE_LOG(LogTemp,Display,TEXT("FIELD_HOUR %d first %d profile %d reading %.2f"),moment,trafficStart,at?*at:-1,at?hourReading(*at):0.);
   if(trafficBytes==0)UE_LOG(LogTemp,Error,TEXT("FIELD_ERR traffic table"));
  }
  if(shot==15){
   auto* visitedProfile=fieldRoad.Find(fieldEdge);
   UE_LOG(LogTemp,Display,TEXT("FIELD_VISIT %d speed %.2f"),visitedProfile?*visitedProfile:-1,visitedProfile?hourReading(*visitedProfile):0.);
   if(!visitedProfile||*visitedProfile!=99||moment!=3056)UE_LOG(LogTemp,Error,TEXT("FIELD_ERR approach mismatch"));
  }
  int labels=0,paintCount=0,plates=0,blue=0,claims=0;
  for(auto& entry:tiles){
   labels+=entry.Value.paintLabels;paintCount+=entry.Value.paintPaths;plates+=entry.Value.fieldPanels.Num();
   blue+=entry.Value.bluePaths;claims+=entry.Value.busSegments;
  }
  UE_LOG(LogTemp,Display,TEXT("FIELD_PAINT %d labels %d strokes %d plates %d blue %d reservations %d"),shot,labels,paintCount,plates,blue,claims);
  UE_LOG(LogTemp,Display,TEXT("FIELD_GAME %d site %d nearby %d area %d link %d kph %.1f active %d received %d address %d"),
   shot,activeSite(),actualHeads,activeArea(),fieldEdge,directPace(fieldEdge,demand.slot),fieldFresh,fieldServer,mailLabel.ids.Num());
  FScreenshotRequest::RequestScreenshot(review/FString::Printf(TEXT("Crossing_%02d.png"),shot),false,false);
  stage=2;return;
 }
 if(stage==3){
  transitMap=false;stage=0;shot=2;return;
 }
 if(stage==2){
  if(shot==1&&!feedFolder.IsEmpty()){
   int active=-1;
   for(int i=0;i<platforms.Num();i++){
    auto& st=platforms[i];
    if(st.town>=0&&st.reportAt>0&&fieldNow>=st.reportAt&&fieldNow-st.reportAt<87000&&
       (active<0||st.reportAt>platforms[active].reportAt))active=i;
   }
   if(active>=0){
    openCity(false,active);
    UE_LOG(LogTemp,Display,TEXT("FIELD_OBSERVED_LINE %d"),platforms[active].line);
    stage=3;FScreenshotRequest::RequestScreenshot(review/TEXT("Crossing_16.png"),false,false);return;
   }
  }
  if(shot==20&&(!advanceToStreet()||selectedBoarding().leg!=1394))UE_LOG(LogTemp,Error,TEXT("FIELD_ERR passenger stop"));
  if(++shot==16)++shot;
  if(shot<=20){stage=0;return;}
  UE_LOG(LogTemp,Display,TEXT("FIELD_END %d changes %d receives %d  %s"),fieldHits,fieldSwitches,fieldServer,*review);
  stage=99;FPlatformMisc::RequestExit(false);
 }
}
