// A static, citywide screening pass for the game lane network.
// Unlike the replay tool, this is not a trip. Report narrow sections as
// candidates. A parking gate, bus bay or private driveway can be genuine.
#include "MetroLaneSpace.inl"
bool streetScan=false;
void scanStreets(){
 if(stage==99)return;
 auto scanStop=[&](const TCHAR* why){
  UE_LOG(LogTemp,Error,TEXT("STREET_SCAN_FAIL %d %s"),pilotCursor,why);
  stage=99;FPlatformMisc::RequestExit(false);
 };
 if(!stage){
  if(!pilotLoad()){scanStop(TEXT("load"));return;}
  // Reproduce clearance data only in this isolated measurement run.
  if(!laneSpace&&FParse::Param(FCommandLine::Get(),TEXT("AlleyProbe")))
   for(const auto& fit:SeoulAlleys::fits)pilotRules.bands.erase(fit.id);
  pilotFleet=true;car.walking=false;
  struct ByTile{int64 key;int edge;};
  TArray<ByTile> todo;
  for(int id=0;id<int(network.links.size());id++){
   if(!network.activeLink(id)||!pilotRules.accepts(network,id))continue;
   const auto& edge=network.links[id];
   if(edge.len<.16||(alleyWidths&&!SeoulAlleys::converted(edge)))continue;
   auto a=pt(network.nodes[edge.a].p),c=pt(network.nodes[edge.b].p);
   const auto p=(a+c)*.5;
   const auto k=cell(p);
   int64 key=int64(k.X*128+k.Y)*65536+128*FMath::FloorToInt(p.X/125.)+FMath::FloorToInt(p.Y/125.);
   todo.Add({key,id});
  }
  todo.Sort([](const ByTile& a,const ByTile& b){return a.key<b.key||(a.key==b.key&&a.edge<b.edge);});
  pilotIndex.Reserve(todo.Num());
  for(const auto& x:todo)pilotIndex.Add(x.edge);
  bendRows.Reserve(todo.Num()*72);
  bendRows=TEXT("link,way,gu,flags,lanes,width_m,length_m,samples,tight,closed,longest_m,reason,tile_x,tile_y,block,x,y,z,district\n");
  if(laneSpace)bendRows=TEXT("link,way,gu,flags,lane,count,width_m,from_m,to_m,length_m,reason,tile_x,tile_y,block,x,y,z,district\n");
  pilotClock=FPlatformTime::Seconds();stage=1;
 }
 for(int flow=0;flow<330&&pilotCursor<pilotIndex.Num();flow++){
  const int id=pilotIndex[pilotCursor++];
  const auto& edge=network.links[id];
  auto a=pt(network.nodes[edge.a].p),c=pt(network.nodes[edge.b].p),centre=(a+c)*.5;
  int region=-1;
  for(int i=0;i<25;i++)if(inside(centre,regions[i])){region=i;break;}
  if(region<0){++bendMissing;continue;}
  if(alleyWidths){
   if(!measureAlley(id,region)){scanStop(TEXT("alley tile"));return;}
   continue;
  }
  if(laneSpace){scanLaneSpace(id,region);continue;}
  auto dir=network.dir(id);auto side=dir.right();
  const int count=FMath::Max(1,FMath::CeilToInt(edge.len/.235));
  const double strideM=edge.len/count;
  int tight=0,closed=0,longest=0,run=0,block=-1;
  double loAt=edge.len,hiAt=0.;
  constexpr double body=.92;
  P worstSpot=centre;double focusZ=0.;FIntPoint tile(0,0);
  const TCHAR* why=TEXT("clear");
  // Centre of each interval. Turns at either node have their own test.
  for(int j=0;j<count;j++){
   double s=(j+.5)*strideM;
   const auto at=pilotRules.position(network,id,s);
   P p=pt(at);
   if(!available.Contains(cell(p))){scanStop(TEXT("district gap"));return;}
   if(!pilotStream(p)){scanStop(TEXT("tile"));return;}
   ++bendPoses;
   auto contactAt=[&](P q){
    return motorHeight(q,id,network.zAt(id,s))+.137;
   };
   const double seat=contactAt(p);
   const bool upper=(edge.flags&2)||(spanGround.approach(id)&&seat>terrain(p)+.61);
   if(roadClear(p,body,seat,upper)){run=0;continue;}
   ++tight;
   loAt=FMath::Min(loAt,s);hiAt=FMath::Max(hiAt,s);
   // Could the same vehicle pass to either side inside the legal half?
   const double nominal=(at-network.nodes[edge.a].p).dot(side);
   const double lo=(edge.flags&8)||edge.lanes<=1?-edge.width*.5+body:body;
   const double hi=edge.width*.5-body;
   bool open=false;
   for(double off=lo;off<hi+.44;off+=.44){
    auto q=pt(at+side*(FMath::Min(hi,off)-nominal));
    if(roadClear(q,body,contactAt(q),upper)){open=true;break;}
   }
   if(open){
    if(!closed){worstSpot=p;focusZ=seat;why=TEXT("offset");}
    run=0;continue;
   }
   ++closed;
   if(++run<=longest)continue;
   longest=run;worstSpot=p;focusZ=seat;
   block=-1;tile=cell(p);why=TEXT("fixture");
   if(edgeHit(p,body,seat))why=TEXT("barrier");
   else if(bridgeSolid(p,body,seat)||hitsColumn(p,body))why=TEXT("column");
   else if(nearScreen(p,body)||samilObstacle(p,body,seat))why=TEXT("screen");
   else if(railwayHit(p,body,seat))why=TEXT("rail");
   else if(!upper&&trunkHit(p,body))why=TEXT("tree");
   else if(!upper&&tiles.Contains(tile)&&tiles.FindChecked(tile).type(p)==2)why=TEXT("water");
   else if(free(p,body,upper,seat))why=TEXT("level");
   else{
    for(const auto& item:tiles){
     if(!upper&&blockedByCar(item.Value,p,body))why=TEXT("parked");
     if(const auto* list=item.Value.boundsIndex.Find(item.Value.bin(p)))for(int b:*list){
      const auto& site=item.Value.blocks[b];
      if(site.special==2||!site.hit(p,body,upper))continue;
      block=b;tile=item.Key;why=TEXT("building");break;
     }
     if(block>=0)break;
    }
   }
  }
  if(tight){
   ++bendFit;
   // Probe a single smooth, legal line for the entire approach. This
   // reports possible fixes only. A tight point still fails the review.
   // Never remove a physical object or change a carriageway during QA.
   const int fine=FMath::CeilToInt(edge.len/.30);
   const double begin=FMath::Max(0.,loAt-strideM*.5);
   const double end=FMath::Min(edge.len,hiAt+strideM*.5);
   double candidate=0.,envelope=0.;
   for(double margin:{.08,.03,0.}){
    if(candidate!=0.)break;
    const double padding=body+margin;
    for(int trialIndex=1;trialIndex<=168;trialIndex++){
     const double delta=((trialIndex+1)/2)*.05*(trialIndex%2?-1.:1.);
     const double offset=network.lateral(id)+delta;
     if(offset<((edge.flags&8)||edge.lanes<=1?-edge.width*.5+padding:padding)||
        offset>edge.width*.5-padding)continue;
     bool safe=true;
     auto clearAt=[&](double s){
      const auto base=network.laneAt(id,s);
      const double prior=(pilotRules.position(network,id,s)-base).dot(side);
      const double alternative=delta*pilotRules.taper(FMath::Max(begin-s,s-end),delta);
      const auto q=pt(base+side*(FMath::Abs(prior)>FMath::Abs(alternative)?prior:alternative));
      if(!tiles.Contains(cell(q))&&!pilotStream(q))return false;
      const double h=motorHeight(q,id,network.zAt(id,s))+.137;
      return roadClear(q,padding,h,(edge.flags&2)||(spanGround.approach(id)&&h>terrain(q)+.61));
     };
     for(int j=0;j<fine&&safe;j++)safe=clearAt((j+.5)*edge.len/fine);
     for(int j=0;j<count&&safe;j++)safe=clearAt((j+.5)*strideM);
     if(safe){candidate=delta;envelope=margin;break;}
    }
   }
   UE_LOG(LogTemp,Display,TEXT("STREET_FIT %d %llu %.3f %.3f %.3f %.2f %d %.3f %.3f %.3f"),id,uint64(edge.way),
    begin,end,candidate,envelope,pilotRules.bands.count(id)?1:0,worstSpot.X,worstSpot.Y,focusZ);
  }
  if(tight&&FParse::Param(FCommandLine::Get(),TEXT("StreetOffsets"))){
   // Record free centres in 5 cm increments on the current carriageway.
   // Sample the full length to protect existing steering at the other end.
   const int fine=FMath::CeilToInt(edge.len/.15);
   for(int j=0;j<count+fine;j++){
    const double s=j<count?(j+.5)*strideM:(j-count+.5)*edge.len/fine;
    const auto base=network.laneAt(id,s);
    const auto now=pilotRules.position(network,id,s);
    const double nominal=network.lateral(id);
    const double lo=(edge.flags&8)||edge.lanes<=1?-edge.width*.5+body:body;
    const double hi=edge.width*.5-body;
    const double seat=motorHeight(pt(now),id,network.zAt(id,s))+.137;
    const bool upper=(edge.flags&2)||(spanGround.approach(id)&&seat>terrain(pt(now))+.61);
    P p=pt(now);
    const TCHAR* hit=TEXT("free");
    if(!roadClear(p,body,seat,upper)){
     hit=pilotObstacle(p,body,upper,seat);
     if(edgeHit(p,body,seat))hit=TEXT("barrier");
     else if(bridgeSolid(p,body,seat)||hitsColumn(p,body))hit=TEXT("column");
     else if(nearScreen(p,body)||samilObstacle(p,body,seat))hit=TEXT("screen");
     else if(railwayHit(p,body,seat))hit=TEXT("rail");
     else if(!upper&&trunkHit(p,body))hit=TEXT("tree");
     else if(!upper&&tiles.Contains(cell(p))&&tiles.FindChecked(cell(p)).type(p)==2)hit=TEXT("water");
     else for(const auto& item:tiles){
      if(!upper&&blockedByCar(item.Value,p,body))hit=TEXT("parked");
      if(const auto* list=item.Value.boundsIndex.Find(item.Value.bin(p)))for(int idx:*list){
       const auto& site=item.Value.blocks[idx];
       if(site.special!=2&&site.hit(p,body,upper)){hit=TEXT("building");break;}
      }
     }
    }
    FString samples;const int low=FMath::CeilToInt((lo-nominal)*20.-.00001);
    for(int k=low;k<=(hi-nominal)*20.+.00001;++k){
     auto q=pt(base+side*(k*.05));
     double h=motorHeight(q,id,network.zAt(id,s))+.137;
     int fit=0;
     if(roadClear(q,body,h,upper)){
      fit=1;
      for(double extra:{.03,.08,.12}){
       if(!roadClear(q,body+extra,h,upper))break;
       ++fit;
      }
     }
     samples.AppendChar(TCHAR('0'+fit));
    }
    if(!roadClear(p,body,seat,upper)||!roadClear(pt(base),body,motorHeight(pt(base),id,network.zAt(id,s))+.137,upper)){
     const P q=roadClear(p,body,seat,upper)?pt(base):p;
     const double qz=motorHeight(q,id,network.zAt(id,s))+.137;
     const auto* reason=pilotObstacle(q,body,upper,qz);
     const auto sub=layerAt(q,qz,1.12,.86);
     UE_LOG(LogTemp,Display,TEXT("STREET_OBSTACLE %d %.3f %.3f %.3f %.2f %s upper=%d edge=%d overCut=%d alcove=%d pole=%d layer=%d road=%llu"),
      id,s,q.X,q.Y,qz,reason,int(upper),int(edgeHit(q,body,qz)),int(levels.aboveCut(xy(q),qz-.137,body)),
      int(siteObstacle(q,body)),int(elevatedLamp(q,body,qz)),sub.strip,sub.road?uint64(sub.road->way):0ULL);
     for(const auto& part:tiles){
      const auto& patch=part.Value;
      if(const auto* list=patch.boundsIndex.Find(patch.bin(q)))for(int idx:*list){
       const auto& blockRef=patch.blocks[idx];
       if(blockRef.special==2||!blockRef.hit(q,body,upper))continue;
       UE_LOG(LogTemp,Display,TEXT("STREET_OUTLINE %d %d %d %d %.1f %.1f %.1f %.1f %.2f %.2f"),
        id,part.Key.X,part.Key.Y,idx,blockRef.lo.X,blockRef.lo.Y,blockRef.hi.X,blockRef.hi.Y,blockRef.datum,blockRef.top);
      }
      if(!upper)for(const auto& post:patch.alley)if((q-post.at).SizeSquared()<3.61)
       UE_LOG(LogTemp,Display,TEXT("STREET_POLE %d %.2f %.2f %d"),id,post.at.X,post.at.Y,post.seed);
     }
    }
    UE_LOG(LogTemp,Display,TEXT("STREET_LATERAL %d %.4f %.3f %s %d %s"),id,s,(now-base).dot(side),hit,low,*samples);
   }
  }
  if(closed)++bendFailures;
  bendRows+=FString::Printf(TEXT("%d,%llu,%d,%d,%d,%.2f,%.3f,%d,%d,%d,%.3f,%s,%d,%d,%d,%.3f,%.3f,%.3f,%s\n"),
   id,uint64(edge.way),region,int(edge.flags),int(edge.lanes),edge.width,edge.len,count,tight,closed,longest*strideM,why,tile.X,tile.Y,block,worstSpot.X,worstSpot.Y,focusZ,*stops[region].name);
  if(pilotCursor%50000==0)UE_LOG(LogTemp,Display,TEXT("STREET_SCAN_AT %d / %d samples=%d"),pilotCursor,pilotIndex.Num(),bendPoses);
 }
 if(pilotCursor<pilotIndex.Num())return;
 if(alleyWidths){
  int districtsCovered=0;
  for(int n:laneSpaceDistricts)districtsCovered+=int(n>0);
  if(districtsCovered!=25||!FFileHelper::SaveArrayToFile(alleySamples,*(review/TEXT("Widths.bin")))){
   scanStop(TEXT("alley measurements"));return;
  }
  UE_LOG(LogTemp,Display,TEXT("ALLEY_WIDTHS_RESULT districts=%d segments=%d metres=%.3f samples=%d"),
    districtsCovered,laneSpaceTrips,laneSpaceMetres,bendPoses);
  stage=99;FPlatformMisc::RequestExit(false);return;
 }
 if(laneSpace){
  if(!reportLaneSpace()){scanStop(TEXT("lane coverage"));return;}
  stage=99;FPlatformMisc::RequestExit(false);return;
 }
 if(!FFileHelper::SaveStringToFile(bendRows,*(review/TEXT("StreetScan.csv")),FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM)){
  scanStop(TEXT("write"));return;
 }
 UE_LOG(LogTemp,Display,TEXT("STREET_SCAN_RESULT checked=%d outside=%d samples=%d tight=%d closed=%d elapsed=%.1f"),
  pilotIndex.Num()-bendMissing,bendMissing,bendPoses,bendFit,bendFailures,FPlatformTime::Seconds()-pilotClock);
 stage=99;FPlatformMisc::RequestExit(false);
}
