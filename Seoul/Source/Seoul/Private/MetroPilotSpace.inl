// Sample the staged collision objects across each directed carriageway. Positions are
// measured relative to the surveyed default lane. Rendered roads are never widened.
bool pilotSpace=false,pilotObstacles=false;
TUniquePtr<FArchive> pilotSpaceFile;
TArray<int> pilotIndex;
TArray<uint8> pilotLaneMasks;
int pilotCursor=0,pilotChecked=0,pilotLimited=0;
void pilotClearances(){
 if(stage==99)return;
 if(!stage){
  if(!pilotLoad()){stage=99;FPlatformMisc::RequestExit(false);return;}
  pilotSpaceFile.Reset(IFileManager::Get().CreateFileWriter(*(review/TEXT("RoadSpace.bin"))));
  if(!pilotSpaceFile){stage=99;FPlatformMisc::RequestExit(false);return;}
  pilotObstacles=FParse::Param(FCommandLine::Get(),TEXT("PilotObstacles"));
  pilotClock=FPlatformTime::Seconds();
  int32 header=0x324A4C50,edges=int(network.links.size());
  (*pilotSpaceFile)<<header<<edges;
  pilotLaneMasks.SetNumZeroed(edges);
  for(int k=0;k<edges;k++){
   const auto& e=network.links[k];
   if(e.flags&(SeoulRoads::Network::coveredFlag|SeoulRoads::Network::busOnlyFlag))continue;
   if(pilotRules.properties[k]&(SeoulPilot::Excluded|SeoulPilot::WrongWay|SeoulPilot::Unverified))continue;
   pilotIndex.Add(k);
  }
  // Visit adjacent tiles together, preserving the streaming halo at every sample.
  pilotIndex.Sort([&](int a,int b){
   auto x=cell(pt(network.nodes[network.links[a].a].p)),y=cell(pt(network.nodes[network.links[b].a].p));
   if(x.X!=y.X)return x.X<y.X;if(x.Y!=y.Y)return x.Y<y.Y;return a<b;
  });
  stage=1;
 }
 for(int m=0;m<800&&pilotCursor<pilotIndex.Num();++m){
  int32 k=pilotIndex[pilotCursor++];
  const auto& e=network.links[k];P u=pt(network.dir(k)),side(-u.Y,u.X);
  int samples=int(std::ceil(e.len/.6));
  bool oneWay=e.flags&8,deck=e.flags&2;
  double bound=FMath::Max(0.,e.width*.5-1.12),base=network.lateral(k);
  double lo=oneWay?-bound:FMath::Min(.65,bound);
  int lowerLane=FMath::Max(-31,FMath::CeilToInt((lo-base)*2.-.02));
  int upperLane=FMath::Min(31,FMath::FloorToInt((bound-base)*2.+.02));
  // Narrow two-way streets can have a centre offset smaller than the sampling interval.
  lowerLane=FMath::Min(lowerLane,0);upperLane=FMath::Max(upperLane,0);
  // Lane variants share points on one- and two-lane roads. Evaluate only
  // distinct parallel lines, and stop surveying a line as soon as it fails.
  struct Variant{double delta;unsigned lane;uint8 mask;};
  Variant variants[6]{};int choices=0;
  for(unsigned lane=1;lane<=6;++lane){
   double delta=network.lateral(k,lane)-base;
   if(std::abs(delta)<.01)continue;
   int slot=0;while(slot<choices&&std::abs(variants[slot].delta-delta)>.01)++slot;
   if(slot==choices)variants[choices++]={delta,lane,0};
   variants[slot].mask|=uint8(1u<<(lane-1));
  }
  pilotLaneMasks[k]|=SeoulFlow::opposingMask(network,pilotRules,k);
  bool reported=false;
  for(uint16 j=0;j<samples;j++){
   double at=(double(j)+.5)*e.len/samples;
   P p=pt(network.laneAt(k,at));
   if(!pilotStream(p)){
    UE_LOG(LogTemp,Error,TEXT("PILOT_SPACE_STREAM %d"),k);
    stage=99;FPlatformMisc::RequestExit(false);return;
   }
   double z=network.zAt(k,at)+.137;
   auto clean=[&](P q,double radius){
    return within(q)&&roadClear(q,radius,z,deck)&&
     !busReserve(q,u,1.46)&&(deck||(!hitsDock(q,radius)&&!islandOverlap(q,2.82,u)));
   };
   for(int c=0;c<choices;++c){
    const auto& v=variants[c];
    if(pilotLaneMasks[k]&v.mask)continue;
    P q=pt(network.laneAt(k,at,v.lane));
    if(!within(q)||!roadClear(q,1.12,z,deck)||
       busReserve(q,u,1.51)||(!deck&&(hitsDock(q,1.12)||islandOverlap(q,2.8,u)||clearBay(q))))
     // Once an intermediate lane hits a refuge, do not steer through
     // it to reach an otherwise free variant on the far side.
     for(int l=0;l<choices;l++)if(variants[l].delta*v.delta>0.&&std::abs(variants[l].delta)>=std::abs(v.delta))
      pilotLaneMasks[k]|=variants[l].mask;
   }
   ++pilotChecked;
   // Sweep a wider margin around the centreline on broad roads. The vehicle
   // cuts inside a bend a little, especially where a lane count changes.
   double margin=FMath::Clamp(e.width*.085+.94,1.20,1.56);
   if(clean(p,margin))continue;
   uint64 mask=0;
   for(int n=lowerLane;n<=upperLane;n++)if(n&&clean(p+side*(.5*n),margin-.05))mask|=uint64(1)<<(32+n);
   // Only use a closer clearance when no roomier line exists in this lane group.
   if(!mask&&clean(p,1.12))continue;
   if(!mask)for(int n=lowerLane;n<=upperLane;n++)if(n&&clean(p+side*(.5*n),1.12))mask|=uint64(1)<<(32+n);
   if(!mask&&pilotObstacles&&!reported){
    reported=true;
    const TCHAR* cause=pilotObstacle(p,1.12,deck,z);
    if(busReserve(p,u,1.46))cause=TEXT("bus_lane");
    if(!deck&&islandOverlap(p,2.82,u))cause=TEXT("island");
    UE_LOG(LogTemp,Display,TEXT("PILOT_SPACE_HIT %d %.3f %.3f %s"),k,p.X,p.Y,cause);
   }
   (*pilotSpaceFile)<<k<<j<<mask;
   ++pilotLimited;
  }
 }
 if(pilotCursor>=pilotIndex.Num()){
  bool done=pilotSpaceFile->Close()&&!pilotSpaceFile->IsError();pilotSpaceFile.Reset();
  int applied=0;
  for(int i=0;i<fittedMarks.Num();++i)if(fittedMarks[i])++applied;
  if(!fittedMarks.IsEmpty()){
   done=done&&FFileHelper::SaveArrayToFile(fittedMarks,*(review/TEXT("Painted.bin")));
   UE_LOG(LogTemp,Display,TEXT("PILOT_PAINT applied %d candidates %d"),applied,fittedMarks.Num());
  }
  int merges=0;
  for(auto bits:pilotLaneMasks)if(bits)++merges;
  done=done&&FFileHelper::SaveArrayToFile(pilotLaneMasks,*(review/TEXT("PilotTraffic.bin")));
  UE_LOG(LogTemp,Display,TEXT("PILOT_LANE_HAZARDS %d"),merges);
  UE_LOG(LogTemp,Display,TEXT("PILOT_SPACE %d checked=%d limited=%d tiles=%d seconds=%.2f %s"),int(done),
   pilotChecked,pilotLimited,pilotTiles,FPlatformTime::Seconds()-pilotClock,*review);
  stage=99;FPlatformMisc::RequestExit(false);
 }
}
