// Check modelled bridge landings at the actual wheel-contact surface.
// Track the game car every 0.85 m across every lane, including split tiles.
bool landingReview=false;
void checkLandings(){
 if(stage==99)return;
 auto invalid=[&](const TCHAR* reason){
  UE_LOG(LogTemp,Error,TEXT("LANDING_FAIL at=%d %s"),pilotCursor,reason);
  stage=99;FPlatformMisc::RequestExit(false);
 };
 if(!stage){
  if(!pilotLoad()){invalid(TEXT("network"));return;}
  pilotFleet=true;car.walking=false;
  TSet<int> raisedNodes;
  for(const auto& row:SeoulLevels::shifts)raisedNodes.Add(row.id);
  for(int id=0;id<int(network.links.size());id++){
   const auto& link=network.links[id];
   if(!network.activeLink(id)||!pilotRules.accepts(network,id)||
      !(raisedNodes.Contains(link.a)||raisedNodes.Contains(link.b)))continue;
   pilotIndex.Add(id);
  }
  auto keyOf=[&](int id){return cell(pt(network.nodes[network.links[id].a].p));};
  pilotIndex.Sort([&](int a,int c){
   auto x=keyOf(a),y=keyOf(c);
   if(x.X!=y.X)return x.X<y.X;
   if(x.Y!=y.Y)return x.Y<y.Y;
   return a<c;
  });
  bendRows=TEXT("link,way,bridge,lane,poses,obstructed,support_m,step_m,tracking_m,east,south\n");
  pilotClock=FPlatformTime::Seconds();stage=1;
 }
 for(int n=0;n<19&&pilotCursor<pilotIndex.Num();++n){
  const auto id=pilotIndex[pilotCursor++];
  const auto& edge=network.links[id];const auto dir=network.dir(id);
  const auto& start=network.nodes[edge.a];
  int count=edge.flags&8?edge.lanes:FMath::Max(1,edge.lanes/2);
  const int cuts=FMath::Max(1,FMath::CeilToInt(edge.len/.85));
  for(int lane=0;lane<count;lane++){
   double trackZ=0.,priorZ=0.,worstStep=0.,worstMatch=0.,worstTrack=0.;
   P peak(0.,0.);int stopped=0;
   const double across=edge.width*((lane+.5)/count-(edge.flags&8?.5:0.))*(edge.flags&8?1.:.5);
   for(int j=0;j<=cuts;j++){
    const double s=edge.len*j/cuts;
    const P p=pt(start.p+dir*s+dir.right()*across);
    if(!tiles.Contains(cell(p))||j==0){
     if(!available.Contains(cell(p))){++bendMissing;break;}
     if(!pilotStream(p)){invalid(TEXT("stream"));return;}
    }
    car.x=p.X;car.y=p.Y;car.heading=atan2(dir.y,dir.x);
    const double physical=motorHeight(p,id,network.zAt(id,s))+.137;
    bool onDeck=false;
    lastZ=physical;
    const double seat=surface(p,onDeck);
    const bool blocked=!roadClear(p,.92,seat,onDeck);
    double match=FMath::Abs(physical-seat);
    if(match>worstMatch||(!stopped&&blocked)){peak=p;}
    worstMatch=FMath::Max(worstMatch,match);
    if(blocked&&stopped++==0){
     int block=-1,tx=0,ty=0;
     for(const auto& item:tiles){
      if(const auto* ids=item.Value.boundsIndex.Find(item.Value.bin(p)))for(int i:*ids){
       const auto& b=item.Value.blocks[i];
       if(b.special!=2&&b.hit(p,.92,onDeck)){tx=item.Key.X;ty=item.Key.Y;block=i;}
      }
     }
     auto layer=layerAt(p,seat,1.12,.86);
     UE_LOG(LogTemp,Display,TEXT("LANDING_STRIP %d k=%d strip=%d way=%llu half=%.3f distance=%.3f dz=%.3f confined=%d lamp=%d"),
      id,layer.road?int(layer.road->kind):-1,layer.strip,layer.road?uint64(layer.road->way):0ULL,layer.half,layer.distance,seat-.137-layer.level,
      int(confined(layer)),int(elevatedLamp(p,.92,seat)));
     UE_LOG(LogTemp,Display,TEXT("LANDING_CONTACT %d.%d %.2f %.2f z=%.2f ground=%.2f deck=%d edge=%d rail=%d pier=%d island=%d open=%d tower=%d column=%d block=%d_%d_%d"),
      id,lane,p.X,p.Y,seat,terrain(p),int(onDeck),int(edgeHit(p,.92,seat)),int(railwayHit(p,.92,seat)),int(bridgeSolid(p,.92,seat)),int(forkCushion(p,.92,seat)),int(free(p,.92,onDeck,seat)),int(JamsilEntrance::contains(p,.92)),int(hitsColumn(p,.92)),tx,ty,block);
    }
    if(j>0){
     lastZ=trackZ;
     bool aboard=false;
     trackZ=surface(p,aboard);
     worstStep=FMath::Max(worstStep,FMath::Abs(physical-priorZ));
     worstTrack=FMath::Max(worstTrack,FMath::Abs(trackZ-physical));
    }else trackZ=seat;
    priorZ=physical;
    ++bendPoses;
   }
   bendRows+=FString::Printf(TEXT("%d,%llu,%d,%d,%d,%d,%.4f,%.4f,%.4f,%.3f,%.3f\n"),
    id,uint64(edge.way),int(bool(edge.flags&2)),lane,cuts+1,stopped,worstMatch,worstStep,worstTrack,peak.X,peak.Y);
   bendPairs++;
   if(stopped)++bendFailures;
   if(worstMatch>.3)++bendFit;
  }
 }
 if(pilotCursor<pilotIndex.Num())return;
 if(!FFileHelper::SaveStringToFile(bendRows,*(review/TEXT("Landings.csv")),FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM)){
  invalid(TEXT("output"));return;
 }
 UE_LOG(LogTemp,Display,TEXT("LANDING_RESULT links=%d lanes=%d samples=%d conflicts=%d support=%d absent=%d elapsed=%.2f"),
  pilotIndex.Num(),bendPairs,bendPoses,bendFailures,bendFit,bendMissing,FPlatformTime::Seconds()-pilotClock);
 stage=99;FPlatformMisc::RequestExit(false);
}
