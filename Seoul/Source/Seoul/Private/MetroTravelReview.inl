TArray<int> cityDestinations;
int exitSuccess=0,areaSuccess=0;
void travelCheck(){
 if(stage==99||FScreenshotRequest::IsScreenshotRequested())return;
 if(!stage){
  pulseHour(3056);
  int hub=closestPlatform(P(0.,0.));
  int checkedPlans=0;
  originStation=hub;
  for(int i:{0,1,2,3,4,5,6,7,8,9,10,11}){
   int h=int((FDateTime(2025,i+1,1)-FDateTime(2025,1,1)).GetTotalHours());
   loadFieldHours(h);
   if(trafficStart!=h||trafficBytes==0)UE_LOG(LogTemp,Error,TEXT("TRAVEL_ERR traffic %d"),i);
  }
  loadFieldHours(moment);
  for(int access:{1*1440+8*60+7,3*1440+12*60,4*1440+23*60+32,364*1440+23*60+59,0}){
   replayMinute=access;
   for(int i=0;i<platforms.Num();i++)if(platforms[i].town>=0&&i!=hub){
    arriveStation=i;planCity();int previous=tripStart,cursor=hub;
    bool valid=!cityPlan.IsEmpty()&&tripEnd-tripStart<14*3600;
    for(const auto& stageLeg:metroSteps){
     const auto& item=cityLegs[stageLeg.arc];
     if(stageLeg.depart<previous||stageLeg.arrive<=stageLeg.depart||cursor!=item.a)valid=false;
     cursor=item.b;previous=stageLeg.arrive;
    }
    if(!valid||previous!=tripEnd||cursor!=i){UE_LOG(LogTemp,Error,TEXT("TRAVEL_ERR itinerary %d at %d"),i,access);}
    else ++checkedPlans;
   }
  }
  UE_LOG(LogTemp,Display,TEXT("TRAVEL_PLANS %d across 5 clocks"),checkedPlans);
  replayMinute=moment*60;
  TArray<int> todo;
  for(int i=0;i<platforms.Num();i++)if(platforms[i].town>=0){
   arriveStation=i;planCity();if(i!=hub&&cityPlan.IsEmpty())UE_LOG(LogTemp,Error,TEXT("TRAVEL_ERR disconnected %d"),i);
   todo.Add(i);
  }
  for(int i=0;i<fieldAreas.Num();i++)if(!fieldAreas[i].access.IsEmpty())todo.Add(1000+i);
  auto point=[&](int i){return i>=1000?fieldAreas[i-1000].access[0]:platforms[i].doors[0];};
  P previous=here();
  while(!todo.IsEmpty()){
   int ix=0;double distance=1.e17;
   for(int j=0;j<todo.Num();j++){
    double score=(point(todo[j])-previous).SizeSquared();
    if(score<distance){ix=j;distance=score;}
   }
   previous=point(todo[ix]);cityDestinations.Add(todo[ix]);todo.RemoveAtSwap(ix);
  }
  stage=1;
 }
 if(shot>=cityDestinations.Num()){
  UE_LOG(LogTemp,Display,TEXT("TRAVEL_END exits %d areas %d %s"),exitSuccess,areaSuccess,*review);
  stage=99;FPlatformMisc::RequestExit(false);return;
 }
 int value=cityDestinations[shot++],ix=value%1000;
 bool area=value>=1000;
 bool success=cityExit(area,ix);
 if(!success){UE_LOG(LogTemp,Error,TEXT("TRAVEL_ERR entrance %d"),value);return;}
 P start=here();Hongdae::Input walk;walk.drive=1.;
 for(int i=0;i<11;i++)drive(.033,walk);
 double mapStep=(here()-start).Size();
 double nearest=1.e9;
 for(P q:(area?fieldAreas[ix].access:platforms[ix].doors))nearest=FMath::Min(nearest,(q-start).Size());
 if(!car.walking||mapStep<.22||(area&&!fieldAreas[ix].contains(start))||!free(start,.30)){
  UE_LOG(LogTemp,Error,TEXT("TRAVEL_ERR exit %d offset %.2f step %.2f"),value,nearest,mapStep);return;
 }
 if(area)areaSuccess++;else exitSuccess++;
 UE_LOG(LogTemp,Display,TEXT("TRAVEL_OK %d %.2f %.2f %.2f step %.2f"),value,start.X,start.Y,nearest,mapStep);
 if((shot%20)==0&&GEngine)GEngine->ForceGarbageCollection(false);
}
