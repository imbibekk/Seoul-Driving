// Area statistics select the list. The game supplies every approach, turn,
// lane and visual. A preview does not replace the player's route on cancel.
struct VisitorPlace {
 int index,edge;
 double x,y;
 const TCHAR *label,*district,*area;
 int rank;
 double growth;
};
inline static constexpr VisitorPlace visitorPlaces[]={
 #include "MetroVisitorData.inl"
};
static constexpr int visitorCount=sizeof(visitorPlaces)/sizeof(visitorPlaces[0]);
struct VisitorOrigin {
 int index,edge;
 double x,y,approachX,approachY;
 const TCHAR* label;
};
inline static constexpr VisitorOrigin visitorOrigins[]={
 #include "MetroVisitorOrigins.inl"
};
static constexpr int originCount=sizeof(visitorOrigins)/sizeof(visitorOrigins[0]);
int32 visitorFrom=-1;
P visitorSource{0.,0.};
bool visitorMenu=false;
int visitorPick=0,visitorShot=0;
int32 visitorFrame=0;
bool previewDriving=false;
static_assert(UE_ARRAY_COUNT(SeoulDongs::goals)==visitorCount);
static_assert(UE_ARRAY_COUNT(SeoulDongs::starts)==originCount);
Route visitorPath;
uint64 visitorHash=0;
bool visitorAvailable()const{
 return pilotAvailable()&&pilotMode==PilotMode::Human&&pilotDir.IsEmpty()&&!race&&
  !transitMap&&!dispatch&&!schedule&&!railMenu&&!riverBoard&&!onBoat&&!dutyMode&&
  taxi.state==SeoulTaxi::Free&&rental<0&&bayIndex<0&&heightSlot<0&&!originalRoutes;
}
// Reverse the trip by planning anew. One-way streets, median turns and
// inbound stopping lanes make reversing a list of track points invalid.
bool visitorReturn=false;
bool reverseVisitor(){
 if(!namsanActive||!pilotPlan||visitorFrom<0||visitorFrom>=originCount)return false;
 const auto& stop=visitorOrigins[visitorFrom];
 const auto& place=visitorPlaces[visitorPick];
 if(stop.index>=int(pilotCatalog.points.size())||place.index>=int(pilotCatalog.points.size()))return false;
 const auto& departure=pilotCatalog.points[place.index];
 const auto& landmark=pilotCatalog.points[stop.index];
 if(departure.road.id!=place.edge||landmark.road.id!=stop.edge||
    (landmark.pin-XY{stop.x,stop.y}).length()>.01)return false;
 const auto from=departure.road;
 visitorSource=pt(pilotRules.position(network,from.id,from.s));
 auto to=SeoulArrival::inbound(*pilotPlan,pilotCatalog,stop.index);
 if(to.id<0)return false;
 if(!pilotAlternate)pilotAlternate=MakeUnique<SeoulPilot::Destination>(network,pilotRules,pilotPlan.Get());
 if(pilotAlternateIndex!=stop.index){
  pilotAlternateIndex=-1;
  if(!pilotAlternate->plan(to))return false;
  pilotAlternateIndex=stop.index;
 }
 auto edges=pilotAlternate->route(from);
 if(edges.empty())return false;
 auto candidate=pilotRules.trace(network,edges,from.s,to.s);
 if(candidate.track.size()<2||candidate.length()<6.||
    (candidate.track.front().p-xy(visitorSource)).length()>1.||
    (candidate.track.back().p-pilotRules.position(network,to.id,to.s)).length()>1.)return false;
 visitorHash=SeoulPilot::itineraryKey(edges);visitorPath=MoveTemp(candidate);
 return true;
}
bool reviewReturns(){
 if(!namsanActive||!pilotLoad())return false;
 int failures=0;
 for(int district=0;district<originCount;district++)for(int place=0;place<visitorCount;place++){
  visitorFrom=district;visitorReturn=true;
  if(!visitorPreview(place)){++failures;continue;}
  auto signature=visitorHash;
  if(!visitorChoose(false))return false;
  const auto& arrival=visitorOrigins[district];
  if(destination!=arrival.label||pilotGoal!=arrival.index||visitorMenu||
     (visitorSource-pt(gps.track.front().p)).Size()>1.)return false;
  UE_LOG(LogTemp,Display,TEXT("RETURN_NAV district=%d place=%d origin=%d goal=%d hash=%llu metres=%.3f east=%.3f south=%.3f"),
       district,place+1,visitorPlaces[place].index,arrival.index,static_cast<unsigned long long>(signature),gps.length(),marker().X,marker().Y);
 }
 return failures==0;
}
bool visitorPreview(int index){
 visitorPath=Route{};visitorHash=0;
 if(index<0||index>=visitorCount)return false;
 visitorPick=index;visitorSource=here();
 if(!pilotLoad()||!pilotPlan)return false;
 if(visitorReturn)return reverseVisitor();
 const auto& item=visitorPlaces[index];
 if(item.index>=int(pilotCatalog.points.size()))return false;
 const auto& goal=pilotCatalog.points[item.index];
 if(goal.road.id!=item.edge||(goal.pin-XY{item.x,item.y}).length()>.003)return false;
 // Use the same tie-break for the origin lane as the full traffic test.
 auto from=pilotPlan->snap(xy(here()),24.,{cos(car.heading),sin(car.heading)},lastZ);
 if(visitorFrom>=0){
  if(visitorFrom>=originCount)return false;
  const auto& anchor=visitorOrigins[visitorFrom];
  if(anchor.index>=int(pilotCatalog.points.size()))return false;
  const auto& origin=pilotCatalog.points[anchor.index];
  if(origin.road.id!=anchor.edge||(origin.pin-XY{anchor.x,anchor.y}).length()>.01)return false;
  from=origin.road;visitorSource=pt(pilotRules.position(network,from.id,from.s));
  if((visitorSource-P(anchor.approachX,anchor.approachY)).Size()>1.)return false;
 }else if(pilotOrigin>=0&&pilotOrigin<int(pilotCatalog.points.size())){
  const auto born=pilotCatalog.points[pilotOrigin].road;
  if((pilotRules.position(network,born.id,born.s)-xy(here())).length()<.25&&
      network.dir(born.id).dot({cos(car.heading),sin(car.heading)})>.98)from=born;
 }
 if(from.id<0)return false;
 // A partial reverse search may only be reused for its own start and goal.
 pilotAlternateIndex=-1;
 if(!pilotAlternate)pilotAlternate=MakeUnique<SeoulPilot::Destination>(network,pilotRules,pilotPlan.Get());
 bool campus=item.index==1;
 if(!campus&&!pilotAlternate->plan(goal.road,from.id))return false;
 const auto& chosen=campus?*pilotPlan:areaArrival(*pilotAlternate,item.index,from);
 auto edges=chosen.route(from);
 if(edges.empty())return false;
 auto candidate=pilotRules.trace(network,edges,from.s,chosen.end.s);
 if(candidate.track.size()<2||candidate.length()<6.||
    (candidate.track.back().p-goal.pin).length()>55.)return false;
 visitorHash=SeoulPilot::itineraryKey(edges);visitorPath=MoveTemp(candidate);
 return true;
}
void visitorDismiss(){
 visitorMenu=false;visitorReturn=false;visitorPath=Route{};visitorHash=0;
}
bool visitorChoose(bool placeCar=true){
 if(visitorPath.track.size()<2)return false;
 const auto& item=visitorPlaces[visitorPick];
 if(visitorFrom>=0&&placeCar){
  pilotOrigin=visitorReturn?item.index:visitorOrigins[visitorFrom].index;
  if(!pilotSpawn(pilotOrigin,true)){visitorDismiss();flash(TEXT("Start lane unavailable"));return false;}
  parked=here();parkYaw=car.heading;
 }
 clearRoute();gps=MoveTemp(visitorPath);
 destination=visitorReturn?visitorOrigins[visitorFrom].label:item.label;
 hints=SeoulRoads::guidance(network,gps);
 pilotGoal=visitorReturn?visitorOrigins[visitorFrom].index:item.index;pilotTarget=marker();
 visitorDismiss();hide=false;showKeys=false;
 flash(FString::Printf(TEXT("%s    /    %.1f km"),*destination,gps.length()*.001),3.);
 return true;
}
bool visitorStart(int oneBased,bool previewOnly){
 if(oneBased<1||oneBased>visitorCount||!visitorAvailable()||!pilotLoad()||!pilotPlan)return false;
 visitorFrom=0;
 visitorReturn=namsanActive&&FParse::Param(FCommandLine::Get(),TEXT("VisitorReturn"));
 FParse::Value(FCommandLine::Get(),TEXT("VisitorOrigin="),visitorFrom);
 if(visitorFrom<0||visitorFrom>=originCount)return false;
 if(!visitorPreview(oneBased-1))return false;
 if(previewOnly){visitorMenu=true;return true;}
 return visitorChoose();
}
void visitorInput(APlayerController* pc){
 auto pressVisitor=[pc](FKey k){return pc->WasInputKeyJustPressed(k);};
 if(pressVisitor(EKeys::Escape)||pressVisitor(EKeys::F8)){visitorDismiss();return;}
 int chosen=visitorPick;
 int prior=visitorFrom;
 const bool swapRoute=namsanActive&&pressVisitor(EKeys::R);
 if(swapRoute){
  if(visitorFrom<0)visitorFrom=0;
  visitorReturn=!visitorReturn;
 }
 if(pressVisitor(EKeys::Right))visitorFrom=visitorFrom==originCount-1?(visitorReturn?0:-1):visitorFrom+1;
 if(pressVisitor(EKeys::Left))visitorFrom=visitorFrom<(visitorReturn?1:0)?originCount-1:visitorFrom-1;
 if(pressVisitor(EKeys::Y))chosen=visitorCount-1;
 if(pressVisitor(EKeys::Up)||pressVisitor(EKeys::W))chosen=(chosen+visitorCount-1)%visitorCount;
 if(pressVisitor(EKeys::Down)||pressVisitor(EKeys::S))chosen=(chosen+1)%visitorCount;
 const FKey digits[]={EKeys::One,EKeys::Two,EKeys::Three,EKeys::Four,EKeys::Five,EKeys::Six,EKeys::Seven,EKeys::Eight,EKeys::Nine,EKeys::Zero};
 static_assert(UE_ARRAY_COUNT(digits)+1==visitorCount);
 for(int i=0;i<visitorCount-1;++i)if(pressVisitor(digits[i]))chosen=i;
 if(swapRoute||chosen!=visitorPick||prior!=visitorFrom)visitorPreview(chosen);
 if(pressVisitor(EKeys::Enter))visitorChoose();
}
bool visitorReview(){
 if(FParse::Param(FCommandLine::Get(),TEXT("VisitorReturn")))return reviewReturns();
 if(!visitorStart(1,true))return false;
 if(!visitorChoose())return false;
 double priorLength=gps.length();FString priorLabel=destination;
 if(!visitorPreview(1))return false;
 visitorDismiss();
 if(gps.length()!=priorLength||destination!=priorLabel||visitorMenu)return false;
 bool full=FParse::Param(FCommandLine::Get(),TEXT("AllVisitorOrigins"));
 int bad=0;
 for(visitorFrom=0;visitorFrom<(full?originCount:1);++visitorFrom){
 for(int i=0;i<visitorCount;++i){
  if(!visitorPreview(i)){
   UE_LOG(LogTemp,Error,TEXT("VISITOR_PREVIEW_REJECT from=%d to=%d"),visitorFrom,i+1);++bad;continue;
  }
  uint64 identity=visitorHash;
  if(!visitorChoose(false))return false;
  const auto& item=visitorPlaces[i];
  auto gap=(marker()-P(item.x,item.y)).Size();
  const auto startGap=(visitorSource-pt(gps.track.front().p)).Size();
  UE_LOG(LogTemp,Display,TEXT("VISITOR_NAV from=%d route=%d index=%d hash=%llu metres=%.3f pin=%.3f origin=%.3f points=%d stops=%d"),
    visitorFrom,i+1,item.index,static_cast<unsigned long long>(identity),gps.length(),gap,startGap,int(gps.track.size()),int(gps.stops.size()));
  if(destination!=item.label||gap>55.||startGap>1.||gps.length()>42000.)return false;
  FString trace=TEXT("east,south,elevation,distance,edge\n");
  double last=-1.;
  for(const auto& q:gps.track){
   if(q.s<=last||!FMath::IsFinite(q.z)||!FMath::IsFinite(q.p.x)||!FMath::IsFinite(q.p.y)||
      q.id<0||q.id>=int(network.links.size()))return false;
   last=q.s;
   trace+=FString::Printf(TEXT("%.3f,%.3f,%.3f,%.3f,%d\n"),q.p.x,q.p.y,q.z,q.s,q.id);
  }
  auto filePath=FPaths::ProjectSavedDir()/FString::Printf(TEXT("Visitor-%02d-%02d.csv"),visitorFrom,i+1);
  if(!FFileHelper::SaveStringToFile(trace,*filePath,FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM))return false;
 }
 }
 return bad==0;
}
void visitorCapture(){
 if(previewDriving){bustle(.033333);footfall(.033333);camera(.033333f);}
 if(++visitorShot==57){
  auto path=FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()/(previewDriving?TEXT("Visitor-drive.png"):TEXT("Visitor-menu.png")));
  UE_LOG(LogTemp,Display,TEXT("VISITOR_CAMERA output=%s"),*path);
  FScreenshotRequest::RequestScreenshot(path,false,false);
 }else if(visitorShot>59&&!FScreenshotRequest::IsScreenshotRequested())FPlatformMisc::RequestExit(false);
}

