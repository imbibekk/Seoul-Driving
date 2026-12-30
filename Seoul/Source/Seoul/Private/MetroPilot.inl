// Inside FMetroScene. Only opt-in local sessions or the dedicated static audit use these tools.
SeoulPilot::Rules pilotRules;
SeoulPilot::Catalog pilotCatalog;
TUniquePtr<SeoulPilot::Destination> pilotPlan;
SeoulPilot::Controller pilotControl;
bool pilotAudit=false,alleyActive=false;
bool pilotLoadRules(){
 if(!pilotRules.properties.empty())return true;
 Bytes rulesFile;
 if(!rulesFile.load(TEXT("PilotRules.bin"))||!pilotRules.load(network,rulesFile.b.GetData(),rulesFile.b.Num()))return false;
 if(!pilotSpace){
  Bytes masks;
  if(!masks.load(TEXT("PilotTraffic.bin"))||size_t(masks.b.Num())!=network.links.size())return false;
  for(uint8 value:masks.b)if(value>63)return false;
  pilotRules.trafficMasks.assign(masks.b.GetData(),masks.b.GetData()+masks.b.Num());
  if(!FParse::Param(FCommandLine::Get(),TEXT("PriorSamil"))){
   if(!levels.augment(SeoulSamil::surfaceData,sizeof(SeoulSamil::surfaceData),true))return false;
   if(!levels.augment(SeoulSamil::parkData,sizeof(SeoulSamil::parkData),true))return false;
   if(!SeoulSamil::connect(network,pilotRules))return false;
   if(!FParse::Param(FCommandLine::Get(),TEXT("PriorSinwol"))){
    if(!SeoulSinwol::connect(network,pilotRules,levels))return false;
    sinwolActive=true;
    if(!FParse::Param(FCommandLine::Get(),TEXT("PriorSeoripul"))){
     if(!SeoulSeoripul::connect(network,pilotRules,levels))return false;
     seoripulActive=true;
     if(!FParse::Param(FCommandLine::Get(),TEXT("PriorNamsan"))){
      const bool contours=!previousGyo&&!(spanReview&&FParse::Param(FCommandLine::Get(),TEXT("BaseContours")));
      const bool alleys=!FParse::Param(FCommandLine::Get(),TEXT("BaseAlleys"));
      const bool fitTurns=!(bendReview&&FParse::Param(FCommandLine::Get(),TEXT("OriginalCorners")));
      if(!SeoulNamsan::connect(network,pilotRules,levels,!previousGyo,contours,alleys,fitTurns))return false;
      alleyActive=alleys&&!previousGyo;
      if(contours)spanGround.build(network);
      gyoActive=!previousGyo;
      namsanActive=true;
     }
    }
   }
   levels.prepareLandings([&](SeoulRoads::XY p){return sampledTerrain(P(p.x,p.y));});
   samilActive=true;
   UE_LOG(LogTemp,Display,TEXT("SAMIL_LOADED edges=%d levels=%d"),int(network.links.size()),int(levels.strips.size()));
  }
 }
 return true;
}
bool pilotLoad(){
 if(pilotPlan)return true;
 Bytes points;
 if(!pilotLoadRules())return false;
 if(pilotSpace)return true;
 if(!points.load(TEXT("PilotStarts.bin"))||!pilotCatalog.load(network,pilotRules,points.b.GetData(),points.b.Num()))return false;
 auto plan=MakeUnique<SeoulPilot::Destination>(network,pilotRules);
 if(!plan->plan(pilotCatalog.goal))return false;
 pilotPlan=MoveTemp(plan);
 return true;
}
bool pilotPath(const SeoulPilot::Destination& plan,SeoulRoads::Fix from,const FString& label){
 auto edges=plan.route(from);
 if(edges.empty())return false;
 if(pilotAudit||pilotCommute)UE_LOG(LogTemp,Display,TEXT("PILOT_PATH %d %llu %d"),pilotAudit?pilotRow:demoStart,static_cast<unsigned long long>(SeoulPilot::itineraryKey(edges)),int(edges.size()));
 auto route=pilotRules.trace(network,edges,from.s,plan.end.s);
 clearRoute();gps=MoveTemp(route);destination=label;hints=SeoulRoads::guidance(network,gps);
 pilotControl.begin(network,gps);
 return true;
}

// Static sweeps reuse fully built collision tiles. The active neighborhood includes
// the same 480 m overlap as play. Retain no rendered street meshes or NPCs.
TMap<FIntPoint,Tile> pilotCache;
TMap<FIntPoint,TArray<StopMarker>> pilotIslands;
P pilotLoaded=P(1.e7,1.e7);
int32 pilotInterventions=0;
double previousIntervention=-100.;
int32 pilotRow=0,pilotEnd=0,pilotStep=1,pilotHalt=0,pilotAttempts=0;
double pilotRise=0.,pilotSampleAt=0.,pilotClock=0.;
int pilotSeams=0,pilotTiles=0,pilotPrevious=-1,pilotEdge=-1;
bool pilotTrace=false;
TUniquePtr<FArchive> pilotRecorder;
int64 sampleTotal=0;
void pilotRecord(){
 if(!pilotRecorder)return;
 auto scaled=[](double value){return uint16(FMath::Clamp(FMath::RoundToInt(value),0,65535));};
 // Local, little-endian telemetry. One sample every four metres, plus
 // the stationary start and actual finish. No reference positions.
 struct Reading{int32 origin,edge;float x,y,z;uint16 speed,error;};
 static_assert(sizeof(Reading)==24);
 int k=pilotEdge>=0?pilotEdge:pilotCatalog.points[pilotRow].road.id;
 Reading logReading{pilotRow,k,float(car.x),float(car.y),float(lastZ),scaled(car.speed*100.),scaled(FMath::Abs(pilotControl.errorM)*1000.)};
 pilotRecorder->Serialize(&logReading,sizeof(logReading));++sampleTotal;
}
TArray<int32> pilotCases;
bool pilotStream(P p){
 if((p-pilotLoaded).SizeSquared()<24.*24.)return true;
 pilotLoaded=p;
 FIntPoint middle=cell(p);TSet<FIntPoint> need;
 for(int j=-1;j<=1;j++)for(int i=-1;i<=1;i++){
  auto k=middle+FIntPoint(i,j);
  if(available.Contains(k)&&(p-P((k.X+.5)*K,(k.Y+.5)*K)).GetAbsMax()<980.)need.Add(k);
 }
 if(!need.Contains(middle))return false;
 bool changed=false;
 for(auto it=tiles.CreateIterator();it;++it)if(!need.Contains(it.Key())){
  pilotCache.Add(it.Key(),MoveTemp(it.Value()));it.RemoveCurrent();changed=true;
 }
 for(auto k:need){
  if(tiles.Contains(k))continue;
  changed=true;
  if(auto* kept=pilotCache.Find(k)){
   tiles.Add(k,MoveTemp(*kept));pilotCache.Remove(k);
  }else{
   if(!build(k)||(!stands.Contains(k)&&!middleDistance(k,true,false)))return false;
   if(++pilotTiles%12==0&&GEngine)GEngine->ForceGarbageCollection(false);
  }
 }
 dockCollisions(p);
 if(changed){
  localStops.Reset();
  for(auto& entry:tiles){
   const auto& t=entry.Value;
   if(!pilotIslands.Contains(entry.Key)){
    Builder scratchKit(pos(t.origin,0.));int before=localStops.Num();
    for(const auto& sign:t.signs)if(!sign.coffee&&!sign.level){
     const auto* observed=stopLookup.Find(stopKey(sign.p));
     if(pilotFleet||(observed&&stopStats[*observed].median))shelter(scratchKit,sign,t);
    }
    auto& list=pilotIslands.Add(entry.Key);
    for(int i=before;i<localStops.Num();i++)list.Add(localStops[i]);
   }else localStops.Append(pilotIslands.FindChecked(entry.Key));
  }
 }
 return true;
}
bool pilotSpawn(int index,bool live){
 if(index<0||index>=int(pilotCatalog.points.size()))return false;
 const auto& a=pilotCatalog.points[index].road;
 XY lane=pilotRules.position(network,a.id,a.s),dir=network.dir(a.id);
 if(live){
  if(!jump(pt(lane),-1))return false;
  showKeys=false;headView=false;first=false;hide=false;orbit=tilt=0.;
 }else if(!pilotStream(pt(lane)))return false;
 car=Hongdae::Motion{};car.metropolitan=true;
 car.x=lane.x;car.y=lane.y;car.heading=atan2(dir.y,dir.x);
 lastZ=network.zAt(a.id,a.s)+.137;
 bool deck=false;lastZ=surface(here(),deck);readLimit();
 if(live){locate();camera(0.);}
 pilotEdge=a.id;pilotPrevious=-1;
 P u=pt(dir);double nose=personal.model==2?1.17:1.49;
 if(!within(here())||!roadClear(here(),.92,lastZ,deck)||!roadClear(here()+u*nose,.85,lastZ,deck)||
    !roadClear(here()-u*nose,.85,lastZ,deck)||(!deck&&(hitsDock(here(),.89)||islandOverlap(here(),CityFleet::chassis[personal.model].length,u))))return false;
 return true;
}
const TCHAR* pilotObstacle(P p,double r,bool deck,double h)const{
 if(!within(p))return TEXT("boundary");
 if(!tiles.Contains(cell(p)))return TEXT("unloaded");
 if(!deck&&tiles.FindChecked(cell(p)).type(p)==2)return TEXT("water");
 if(!deck&&trunkHit(p,r))return TEXT("tree");
 if(!deck&&hitsDock(p,r))return TEXT("rack_or_post");
 if(!deck&&timberFence(p,r))return TEXT("fence");
 if(!courtFloor(p,r))return TEXT("court");
 if(hitsColumn(p,r))return TEXT("rail");
 if(cornerBlocked(p,r)||(!deck&&plazaBlocked(p,r)))return TEXT("plaza");
 for(const auto& entry:tiles){
  const auto& t=entry.Value;
  if(!deck&&blockedByCar(t,p,r))return TEXT("parked");
  if(!deck)for(V q:t.publicFixtures)if((P(q.X,q.Y)-p).SizeSquared()<FMath::Square(r+q.Z))return TEXT("fixture");
  if(!deck)for(P q:t.streetPiers)if((p-q).SizeSquared()<FMath::Square(1.06+r))return TEXT("roadpier");
  if(const auto* list=t.boundsIndex.Find(t.bin(p)))for(int i:*list){
   auto& b=t.blocks[i];if(b.special==2||(b.palace&&gatePass(entry.Key,i,p,r)))continue;
   if(b.hit(p,r,deck))return TEXT("building");
  }
 }
 if(!free(p,r,deck))return TEXT("pole_or_landmark");
 if(!roadClear(p,r,h,deck))return TEXT("wall");
 return TEXT("ok");
}
void pilotEndRun(const TCHAR* result){
 if(pilotRecorder&&pilotEdge>=0)pilotRecord();
 P pin=pt(network.laneAt(pilotCatalog.goal.id,pilotCatalog.goal.s));
 int id=pilotEdge;
 UE_LOG(LogTemp,Display,TEXT("PILOT_ROW %d %s %d %d %lld %.3f %.3f %.3f %.4f %.3f %.3f %.3f %.3f %.3f %.3f %d %.2f %d"),
  pilotRow,result,id,pilotPrevious,id<0?-1LL:(long long)network.links[id].way,car.x,car.y,lastZ,car.heading,pilotControl.s,
  gps.length(),pilotControl.metres,pilotControl.peak,(here()-pin).Size(),pilotRise,pilotSeams,pilotControl.duration,pilotTiles);
 UE_LOG(LogTemp,Display,TEXT("PILOT_INTERVENTIONS %d %d"),pilotRow,pilotInterventions);
 if(pilotControl.peak>1.75){
  UE_LOG(LogTemp,Display,TEXT("PILOT_DRIFT %d %d %.3f %.3f %.3f %.3f"),pilotRow,pilotControl.peakEdge,pilotControl.peakS,
    pilotControl.peakPoint.x,pilotControl.peakPoint.y,pilotControl.peak);
 }
 if(FCString::Strcmp(result,TEXT("arrived"))&&FCString::Strcmp(result,TEXT("local"))){
  P f(cos(car.heading),sin(car.heading));P ahead=here()+f*.08;
  bool deck=false;double h=surface(ahead,deck);
  for(double d:{-1.49,0.,1.49}){
   P p=ahead+f*d;double r=d==0?.92:.85;
   auto layer=layerAt(p,h,2.,2.);
   UE_LOG(LogTemp,Display,TEXT("PILOT_CONTACT %d %.2f %.3f %.3f %.3f %.3f deck=%d strip=%d clear=%d free=%d tree=%d rail=%d pier=%d island=%d water=%d bbox=%d why=%s"),
    pilotRow,d,p.X,p.Y,h,terrain(p),int(deck),layer.strip,int(roadClear(p,r,h,deck)),int(free(p,r,deck)),int(trunkHit(p,r)),
    int(hitsColumn(p,r)),int(hitsDock(p,r)),int(islandOverlap(p,2.37,f)),int(tiles.Contains(cell(p))&&tiles.FindChecked(cell(p)).type(p)==2),int(within(p)),pilotObstacle(p,r,deck,h));
  }
 }
 ++pilotAttempts;stage=1;
 if(pilotCases.IsEmpty())pilotRow+=pilotStep;
 else pilotRow=pilotCases.IsValidIndex(pilotAttempts)?pilotCases[pilotAttempts]:pilotEnd;
 if(pilotRow>=pilotEnd){
  if(pilotRecorder){
   bool ok=pilotRecorder->Close()&&!pilotRecorder->IsError();pilotRecorder.Reset();
   UE_LOG(LogTemp,Display,TEXT("PILOT_SAMPLES %d %lld"),int(ok),static_cast<long long>(sampleTotal));
   if(!ok){stage=99;FPlatformMisc::RequestExit(false);return;}
  }
  UE_LOG(LogTemp,Display,TEXT("PILOT_END %d tiles=%d wall=%.2f"),pilotAttempts,pilotTiles,FPlatformTime::Seconds()-pilotClock);
  stage=99;FPlatformMisc::RequestExit(false);
 }
}
void pilotSweep(){
 if(stage==99)return;
 if(!stage){
  pilotClock=FPlatformTime::Seconds();
  bool valid=pilotLoad();
  pilotEnd=int(pilotCatalog.points.size());
  FParse::Value(FCommandLine::Get(),TEXT("PilotFrom="),pilotRow);
  FParse::Value(FCommandLine::Get(),TEXT("PilotTo="),pilotEnd);
  FParse::Value(FCommandLine::Get(),TEXT("PilotStride="),pilotStep);
  FString picks;
  if(FParse::Value(FCommandLine::Get(),TEXT("PilotCases="),picks)){
   TArray<FString> items;picks.ParseIntoArray(items,TEXT("+"),false);
   if(items.IsEmpty()||items.Num()>int(pilotCatalog.points.size())||pilotStep!=1)valid=false;
   for(const auto& item:items){
    int i=FCString::Atoi(*item);
    if(!valid||FString::FromInt(i)!=item||i<pilotRow||i>=pilotEnd||(!pilotCases.IsEmpty()&&pilotCases.Last()>=i)){valid=false;break;}
    pilotCases.Add(i);
   }
   if(valid)pilotRow=pilotCases[0];
  }
  pilotTrace=FParse::Param(FCommandLine::Get(),TEXT("PilotTrace"));
  if(!valid||pilotRow<0||pilotEnd>int(pilotCatalog.points.size())||pilotRow>=pilotEnd||pilotStep<1||pilotStep>100000){
   UE_LOG(LogTemp,Error,TEXT("PILOT_INVALID_INPUT"));stage=99;FPlatformMisc::RequestExit(false);return;
  }
  if(FParse::Param(FCommandLine::Get(),TEXT("PilotSamples"))){
   // Use a new sibling of the isolated log file. This path is supplied
   // only on an explicit audit launch, never accepted via game commands.
   FString fullLog;
   if(FParse::Value(FCommandLine::Get(),TEXT("abslog="),fullLog)&&FPaths::GetCleanFilename(fullLog)==TEXT("Engine.log"))
    pilotRecorder.Reset(IFileManager::Get().CreateFileWriter(*(FPaths::GetPath(fullLog)/TEXT("Vehicle.bin")),FILEWRITE_NoReplaceExisting));
   if(!pilotRecorder){UE_LOG(LogTemp,Error,TEXT("PILOT_RECORD_OPEN"));stage=99;FPlatformMisc::RequestExit(false);return;}
   int32 signature=0x31435053,bytes=24;
   *pilotRecorder<<signature<<bytes;
  }
  pulseHour(3056);stage=1;
  UE_LOG(LogTemp,Display,TEXT("PILOT_BEGIN %d %d %d"),pilotRow,pilotEnd,pilotStep);
 }
 if(stage==1){
  pilotInterventions=0;previousIntervention=-100.;
  pilotHalt=pilotSeams=0;pilotRise=pilotSampleAt=0.;pilotEdge=pilotPrevious=-1;
  clearRoute();pilotControl={};pilotLoaded=P(1.e7,1.e7);
  if(!pilotSpawn(pilotRow,false)){pilotEndRun(TEXT("spawn"));return;}
  if(!pilotPath(*pilotPlan,pilotCatalog.points[pilotRow].road,TEXT("Yonsei Main Gate"))){pilotEndRun(TEXT("no_route"));return;}
  if(pilotRecorder){pilotRecord();pilotSampleAt=4.;}
  if(gps.length()<2.5){pilotEndRun(TEXT("local"));return;}
  stage=2;
 }
 constexpr double dt=.08;
 for(int j=0;j<1000;j++){
  if(!pilotStream(here())){pilotEndRun(TEXT("stream"));return;}
  auto keys=pilotControl.command(car,gps,{},dt);
  if(pilotControl.edge>=0&&pilotControl.edge!=pilotEdge){pilotPrevious=pilotEdge;pilotEdge=pilotControl.edge;}
  if(pilotControl.offPath){pilotEndRun(TEXT("off_path"));return;}
  if(pilotControl.arrived){
   bool layerOK=routeLevel(gps.track.back(),here(),lastZ);
   bool travelOK=pilotControl.metres+4.>=.95*gps.length();
   pilotEndRun(!layerOK?TEXT("wrong_level"):travelOK?TEXT("arrived"):TEXT("short"));return;
  }
  double prev=lastZ,speed=car.speed;P before=here();
  drive(dt,keys);
  // A guard can reject part of a step while the car continues moving.
  // Count every such frame, also on journeys that reach their destination.
  if(FCString::Strcmp(lastDriveBlock,TEXT("none"))!=0){
   ++pilotInterventions;
   if(pilotControl.metres-previousIntervention>2.){
    previousIntervention=pilotControl.metres;
    P axis(cos(car.heading),sin(car.heading));
    bool deck=false;double level=surface(here(),deck);
    UE_LOG(LogTemp,Display,TEXT("PILOT_INTERVENTION %d %d %.3f %.3f %.3f %.3f %.3f %s %s %s %s"),
     pilotRow,pilotEdge,car.x,car.y,car.heading,pilotControl.s,speed,lastDriveBlock,
     pilotObstacle(here()+axis*1.50,.85,deck,level),pilotObstacle(here(),.92,deck,level),pilotObstacle(here()-axis*1.49,.85,deck,level));
   }
  }
  double moved=(here()-before).Size();pilotControl.metres+=moved;
  pilotRise=FMath::Max(pilotRise,FMath::Abs(lastZ-prev));
  if(cell(here())!=cell(before))++pilotSeams;
  pilotHalt=moved<.0001?pilotHalt+1:0;
  if((pilotTrace||pilotRecorder)&&pilotControl.metres>=pilotSampleAt){
   if(pilotRecorder)pilotRecord();
   if(pilotTrace)UE_LOG(LogTemp,Display,TEXT("PILOT_POINT %d %.3f %.3f %.3f %.3f %.3f %d %.2f"),pilotRow,pilotControl.metres,car.x,car.y,lastZ,car.speed,pilotEdge,pilotControl.errorM);
   pilotSampleAt+=4.;
  }
  if(pilotHalt>16){pilotEndRun(TEXT("blocked"));return;}
  if(pilotControl.duration>80.+gps.length()*.52){pilotEndRun(TEXT("timeout"));return;}
 }
}
