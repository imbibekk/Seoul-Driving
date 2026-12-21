// Visit real bus positions, including sites without a drivable route.
// Traversal is grouped by tile to exercise city streaming without repeated cold loads.
bool callReview=false;
struct ReviewCall {int route,ordinal,node;P pos;};
TArray<ReviewCall> probes;
int passedCalls=0,waypointChecks=0,terminalChecks=0;
void checkBusCalls(){
 if(stage==99)return;
 if(!stage){
  pulseHour(3056);
  int32 stride=1;
  FParse::Value(FCommandLine::Get(),TEXT("Stride="),stride);
  int32 filter=-1;
  FParse::Value(FCommandLine::Get(),TEXT("BusPlace="),filter);
  FString filterList;
  FParse::Value(FCommandLine::Get(),TEXT("FilterNodes="),filterList);
  if(!filterList.IsEmpty())filterList=TEXT("+")+filterList+TEXT("+");
  if(FParse::Param(FCommandLine::Get(),TEXT("CheckBoardingIds"))){
   int validCalls=0;
   for(int i=0;i<busSheets.Num();i++){
    const auto& sheet=busSheets[i];
    for(int j=0;j<sheet.calls.Num();j++){
     const auto& row=sheet.calls[j];
     bool supported=coachBySequence(sheet.number,row.seq);
     if(supported!=row.street()||(supported&&(selectedSheet!=i||selectedCall!=j))){
      UE_LOG(LogTemp,Warning,TEXT("BOARD_ERR route %d seq %d"),sheet.number,row.seq);
     }else if(supported)++validCalls;
    }
   }
   UE_LOG(LogTemp,Display,TEXT("ROUTES_VALID %d"),validCalls);
  }
  TSet<int> visited;
  for(int i=0;i<busSheets.Num();i++){
   const auto& calls=busSheets[i].calls;
   for(int j=0;j<calls.Num();j++){
    const auto& at=calls[j];
    if(visited.Contains(at.node)||(filter!=-1&&filter!=at.node))continue;
    if(!filterList.IsEmpty()&&!filterList.Contains(FString::Printf(TEXT("+%d+"),at.node)))continue;
    visited.Add(at.node);probes.Add({i,j,at.node,at.point});
   }
  }
  probes.Sort([](const ReviewCall& a,const ReviewCall& b){
   int i=FMath::FloorToInt(a.pos.Y/500.),j=FMath::FloorToInt(b.pos.Y/500.);
   if(i!=j)return i<j;
   return i%2?a.pos.X<b.pos.X:a.pos.X>b.pos.X;
  });
  if(stride>1){
   TArray<ReviewCall> subset;
   for(int i=0;i<probes.Num();i+=stride)subset.Add(probes[i]);
   probes=MoveTemp(subset);
  }
  UE_LOG(LogTemp,Display,TEXT("BOARD_COUNT %d"),probes.Num());
  stage=1;
 }
 if(shot>=probes.Num()){
  UE_LOG(LogTemp,Display,TEXT("BOARD_END visits %d pass %d street %d ferry %d virtual %d"),shot,passedCalls,passedCalls-terminalChecks-waypointChecks,terminalChecks,waypointChecks);
  stage=99;FPlatformMisc::RequestExit(false);return;
 }
 const auto& probe=probes[shot++];
 const auto& call=busSheets[probe.route].calls[probe.ordinal];
 if(!call.street()){
  bool safe=call.leg<0&&!cityExit(false,0,&call);
  if(call.terminal()){
   int k=pierFor(call.node);
   safe=safe&&k>=0&&launchAtPier(k,k<4?1:-1)&&onBoat&&channelGap(here())>0&&
    (here()-call.point).Size()<800.;
   if(onBoat){
    boatTick(.35,1.,0.);safe=safe&&channelGap(here())>0;
    dock();
   }
   if(safe){
    const auto& land=pierBus(k);
    safe=land.street()&&cityExit(false,0,&land)&&car.walking&&(here()-land.point).Size()<31.;
   }
   if(safe)++terminalChecks;
  }else{
   for(const auto& l:lines)if((l.from==call.node||l.to==call.node)&&l.passenger())safe=false;
   if(safe)++waypointChecks;
  }
  if(safe){
   ++passedCalls;
   UE_LOG(LogTemp,Display,TEXT("BOARD_OK %d %d %s"),shot,call.node,call.terminal()?TEXT("ferry"):TEXT("waypoint"));
  }else UE_LOG(LogTemp,Warning,TEXT("BOARD_ERR %d node %d access category"),shot,call.node);
  return;
 }
 bool ok=cityExit(false,0,&call);
 double offset=(here()-call.point).Size();P start=here();bool arrived=ok;
 if(ok){
  Hongdae::Input walk;walk.drive=1.;
  for(int i=0;i<11;i++)drive(.033,walk);
  ok=car.walking&&(here()-start).Size()>.22&&offset<31.&&free(start,.3);
 }
 if(ok){
  ++passedCalls;
  UE_LOG(LogTemp,Display,TEXT("BOARD_OK %d %d %.2f %.2f %.2f"),shot,call.node,offset,start.X,start.Y);
 }else UE_LOG(LogTemp,Warning,TEXT("BOARD_ERR %d node %d seq %d offset %.1f ready %d clear %d walking %d stride %.2f"),shot,call.node,call.seq,offset,int(arrived),int(free(start,.30)),int(car.walking),(here()-start).Size());
 if(shot%25==0&&GEngine)GEngine->ForceGarbageCollection(false);
}
