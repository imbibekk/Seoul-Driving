// Drive the surface selectors at every mapped positive-layer crossing in
// Decks.csv, after the tunnel, approach, street and bridge corrections.
// The survey does not change either route topology or gameplay.
bool spanReview=false;
void checkSpanPairs(){
 if(stage==99)return;
 struct SpanPair{int top,low;uint64 bridge,street;double x,y;};
 static constexpr SpanPair pairs[]={
  #include "MetroSpanPairs.inl"
 };
 auto stopTest=[&](const TCHAR* reason){
  UE_LOG(LogTemp,Error,TEXT("SPAN_FAIL row=%d %s"),pilotCursor,reason);
  stage=99;FPlatformMisc::RequestExit(false);
 };
 if(!stage){
  if(!pilotLoad()){stopTest(TEXT("network"));return;}
  pilotFleet=true;car.walking=false;
  for(int i=0;i<int(UE_ARRAY_COUNT(pairs));++i)pilotIndex.Add(i);
  pilotIndex.Sort([&](int a,int c){
   const auto x=cell(P(pairs[a].x,pairs[a].y)),y=cell(P(pairs[c].x,pairs[c].y));
   if(x.X!=y.X)return x.X<y.X;
   if(x.Y!=y.Y)return x.Y<y.Y;
   return a<c;
  });
  bendRows=TEXT("upper,lower,in_city,center_m,lanes,samples,minimum_m,blocks,mismatch\n");
  pilotClock=FPlatformTime::Seconds();stage=1;
 }
 for(int n=0;n<16&&pilotCursor<pilotIndex.Num();++n){
  auto pair=pairs[pilotIndex[pilotCursor++]];
  const int originalLower=pair.low;
  // Bongwon. The catalogue predates the cut profiles. The two old
  // straight chords are forbidden to drivers (Clearance bit). Require
  // their permitted same-way replacements within 5 cm of the crossing.
  if(pair.top==114739&&(originalLower==687901||originalLower==687902)){
   pair.low=originalLower==687901?685217:685303;
   if(!pilotRules.accepts(network,pair.low)||pilotRules.accepts(network,originalLower)||
      !(pilotRules.properties[originalLower]&SeoulPilot::Clearance)||
      !(network.links[pair.low].flags&SeoulRoads::Network::gradedFlag)||
      network.links[originalLower].way!=pair.street){
    stopTest(TEXT("Bongwon alignment"));return;
   }
  }
  if(pair.top<0||pair.low<0||FMath::Max(pair.top,pair.low)>=int(network.links.size())){
   stopTest(TEXT("ids"));return;
  }
  const auto& upper=network.links[pair.top];const auto& lower=network.links[pair.low];
  const P a=pt(network.nodes[upper.a].p),c=pt(network.nodes[lower.a].p);
  const auto u=pt(network.dir(pair.top)),v=pt(network.dir(pair.low));
  const double sine=cross(u,v);
  if(upper.way!=pair.bridge||lower.way!=pair.street||!(upper.flags&2)||(lower.flags&2)||FMath::Abs(sine)<.001){
   stopTest(TEXT("source"));return;
  }
  const P centre=a+u*(cross(c-a,v)/sine);
  // The Naruteo-ro approach moved by 28 cm in the later network fit.
  if((centre-P(pair.x,pair.y)).Size()>(pair.top==466352?.32:pair.low!=originalLower?.05:.03)){stopTest(TEXT("intersection"));return;}
  if(!available.Contains(cell(centre))){
   bendRows+=FString::Printf(TEXT("%d,%d,0,,0,0,,0,0\n"),pair.top,originalLower);
   ++bendMissing;continue;
  }
  if(!pilotStream(centre)){stopTest(TEXT("tile"));return;}
  auto datum=[&](int id,P where){
   const auto& e=network.links[id];
   const auto origin=pt(network.nodes[e.a].p);
   // Lower roads may have a surveyed vertical profile in the middle of
   // a long link. Use the same interpolator as an approaching vehicle.
   const double s=FMath::Clamp((where-origin)|pt(network.dir(id)),0.,double(e.len));
   return motorHeight(where,id,network.zAt(id,s));
  };
  double difference=datum(pair.top,centre)-datum(pair.low,centre),least=difference;
  int blocked=0,supportMiss=0,supportCount=0,lanes=0;
  auto pass=[&](int id,P start,P forward){
   const auto& edge=network.links[id];
   const P side(-forward.Y,forward.X);
   const double where=(centre-start)|forward;
   const int count=FMath::Max(1,int(edge.lanes));
   for(int lane=0;lane<count;++lane){
    ++lanes;
    bool occupied=false,changed=false;
    const double q=((lane+.5)/count-.5)*edge.width;
    for(double offset:{-1.5,-.75,0.,.75,1.5}){
     P at=start+forward*FMath::Clamp(where+offset,0.,double(edge.len))+side*q;
     double height=datum(id,at);
     car.x=at.X;car.y=at.Y;car.heading=atan2(forward.Y,forward.X);
     lastZ=height+.137;
     bool deck=false;
     const double h=surface(at,deck);
     const bool stopped=!roadClear(at,.92,h,deck);
     const bool missed=FMath::Abs(lastZ-h)>.30||(id==pair.top&&!deck);
     if((stopped&&!occupied)||(missed&&!changed)){
      auto support=layerAt(at,h,1.12,.86);
      UE_LOG(LogTemp,Display,TEXT("SPAN_CONFLICT pair=%d/%d edge=%d lane=%d east=%.3f south=%.3f z=%.3f diff=%.3f deck=%d blocked=%d missed=%d rail=%d pier=%d solid=%d land=%d cut=%d support=%llu"),
       pair.top,pair.low,id,lane,at.X,at.Y,h,h-lastZ,int(deck),int(stopped),int(missed),int(edgeHit(at,.92,h)),
       int(bridgeSolid(at,.92,h)),int(!free(at,.92,deck)),int(!free(at,.92,false)),int(levels.aboveCut(xy(at),h-.137,.92)),uint64(support.road?support.road->way:0));
     }
     if(stopped&&!deck){
      for(auto& item:tiles){
       const auto& part=item.Value;
       for(P pole:part.streetPiers)if((pole-at).Size()<2.)UE_LOG(LogTemp,Display,TEXT("SPAN_PIER edge=%d at=%.3f,%.3f"),id,pole.X,pole.Y);
       for(V f:part.publicFixtures)if((P(f.X,f.Y)-at).Size()<.92+f.Z)UE_LOG(LogTemp,Display,TEXT("SPAN_FIXTURE edge=%d at=%.3f,%.3f"),id,f.X,f.Y);
       for(auto& pole:part.alley)if((pole.at-at).Size()<1.72)UE_LOG(LogTemp,Display,TEXT("SPAN_WIRE edge=%d at=%.3f,%.3f"),id,pole.at.X,pole.at.Y);
       if(blockedByCar(part,at,.92))UE_LOG(LogTemp,Display,TEXT("SPAN_PARKED edge=%d"),id);
      }
      if(const auto* part=tiles.Find(cell(at)))
       UE_LOG(LogTemp,Display,TEXT("SPAN_SURFACE edge=%d type=%d tree=%d shelter=%d column=%d screen=%d fixture=%d fence=%d"),
        id,part->type(at),int(trunkHit(at,.92)),int(shelterHit(at,.92)),int(hitsColumn(at,.92)),int(nearScreen(at,.92)),int(siteObstacle(at,.92)),int(timberFence(at,.92)));
     }
     occupied|=stopped;changed|=missed;
     // Only compare overlapping pavement. When the lane spills beyond
     // the far curb or end of one span, the neighbour has its own grade.
     const auto& other=network.links[id==pair.top?pair.low:pair.top];
     const auto d=at-pt(network.nodes[other.a].p),dir=id==pair.top?v:u;
     if((d|dir)>=0.&&(d|dir)<=other.len&&FMath::Abs(cross(dir,d))<=other.width*.5)
      least=FMath::Min(least,datum(pair.top,at)-datum(pair.low,at));
     supportCount++;
    }
    blocked+=int(occupied);supportMiss+=int(changed);
   }
  };
  pass(pair.top,a,u);pass(pair.low,c,v);
  ++bendPairs;bendPoses+=supportCount;bendFailures+=blocked;bendFit+=supportMiss;
  bendRows+=FString::Printf(TEXT("%d,%d,1,%.3f,%d,%d,%.3f,%d,%d\n"),
     pair.top,originalLower,difference,lanes,supportCount,least,blocked,supportMiss);
  if(pair.low!=originalLower)UE_LOG(LogTemp,Display,TEXT("SPAN_ALIGNED way=%llu source=%d road=%d gap=%.3f blocks=%d diff=%d"),pair.street,originalLower,pair.low,least,blocked,supportMiss);
 }
 if(pilotCursor<pilotIndex.Num())return;
 if(!FFileHelper::SaveStringToFile(bendRows,*(review/TEXT("Spans.csv")),FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM)){
  stopTest(TEXT("output"));return;
 }
 UE_LOG(LogTemp,Display,TEXT("SPAN_RESULT pairs=%d samples=%d blocks=%d support=%d outside=%d tiles=%d seconds=%.1f"),
   bendPairs,bendPoses,bendFailures,bendFit,bendMissing,pilotTiles,FPlatformTime::Seconds()-pilotClock);
 stage=99;FPlatformMisc::RequestExit(false);
}
