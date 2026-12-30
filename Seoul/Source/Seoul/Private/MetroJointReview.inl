// Sweep the permitted turn pairs at shifted nodes. A successful straight
// probe can still miss a transverse step at a sharply angled junction.
bool jointReview=false;
void checkJoints(){
 if(stage==99)return;
 auto jointFailure=[&](const TCHAR* why){
  UE_LOG(LogTemp,Error,TEXT("JOINT_FAIL at=%d %s"),pilotCursor,why);
  stage=99;FPlatformMisc::RequestExit(false);
 };
 if(!stage){
  if(!pilotLoad()){jointFailure(TEXT("data"));return;}
  pilotFleet=true;car.walking=false;
  for(int i=0;i<int(network.links.size());i++){
   if(network.activeLink(i)&&pilotRules.accepts(network,i)&&SeoulLevels::lift(network.links[i].b)>0.)
    pilotIndex.Add(i);
  }
  auto grid=[&](int i){return cell(pt(network.nodes[network.links[i].b].p));};
  pilotIndex.Sort([&](int l,int r){
   const auto a=grid(l),c=grid(r);
   if(a.X!=c.X)return a.X<c.X;if(a.Y!=c.Y)return a.Y<c.Y;return l<r;
  });
  bendRows=TEXT("node,incoming,outgoing,samples,max_step_m,edge_m,blocked,east,south,delta_m,index,reason\n");
  pilotClock=FPlatformTime::Seconds();stage=1;
 }
 for(int n=0;n<31&&pilotCursor<pilotIndex.Num();n++){
  const int id=pilotIndex[pilotCursor++];
  const auto& link=network.links[id];const auto& node=network.nodes[link.b];
  if(!pilotStream(pt(node.p))){jointFailure(TEXT("stream"));return;}
  network.outgoing(link.b,[&](int out){
   if(!network.activeLink(out)||!pilotRules.accepts(network,out)||!pilotRules.turn(network,id,out))return;
   const auto& dest=network.links[out];
   const auto path=pilotRules.trace(network,{id,out},0.,dest.len);
   if(path.track.empty()||path.length()<.1){++bendMissing;return;}
   const double lo=FMath::Max(0.,link.len-35.);
   const double hi=FMath::Min(path.length(),link.len+35.);
   if(hi<=lo){++bendMissing;return;}
   const int poses=FMath::Max(1,FMath::CeilToInt((hi-lo)/.37));
   int closed=0,at=-1;
   double largest=0.,depart=0.,finalDelta=0.;P peak(0.,0.);
   const TCHAR* cause=TEXT("clear");
   for(int j=0;j<=poses;j++){
    double along=lo+(hi-lo)*j/poses;
    auto sample=path.at(along);
    const P p=pt(sample.p);
    auto forward=path.heading(along);
    car.x=p.X;car.y=p.Y;car.heading=atan2(forward.y,forward.x);
    const double expected=motorHeight(p,sample.id,sample.z)+.137;
    if(j==0)lastZ=expected;
    bool onboard=false;const double h=surface(p,onboard);
    const bool obstruction=!roadClear(p,.92,h,onboard);
    if(obstruction)++closed;
    double jumpM=FMath::Abs(h-lastZ);
    if((jumpM>.15||FMath::Abs(h-expected)>.24)&&FParse::Param(FCommandLine::Get(),TEXT("TraceJoints"))){
     UE_LOG(LogTemp,Display,TEXT("JOINT_WHEEL node=%d from=%d to=%d p=%.3f,%.3f z=%.3f last=%.3f expected=%.3f ground=%.3f on=%d road=%d"),
      link.b,id,out,p.X,p.Y,h,lastZ,expected,terrain(p)+.137,int(onboard),sample.id);
    }
    if(j&&jumpM>largest){
     largest=jumpM;peak=p;at=sample.id;
     cause=onboard?TEXT("upper"):TEXT("surface");
    }
    depart=FMath::Max(depart,FMath::Abs(h-expected));finalDelta=h-expected;
    lastZ=h;++bendPoses;
   }
   bendRows+=FString::Printf(TEXT("%d,%d,%d,%d,%.4f,%.4f,%d,%.3f,%.3f,%.3f,%d,%s\n"),
    link.b,id,out,poses+1,largest,depart,closed,peak.X,peak.Y,finalDelta,at,cause);
   ++bendPairs;
   if(largest>.85)++bendFailures;
   if(closed)++bendFit;
  });
 }
 if(pilotCursor<pilotIndex.Num())return;
 if(!FFileHelper::SaveStringToFile(bendRows,*(review/TEXT("Joints.csv")),FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM)){
  jointFailure(TEXT("write"));return;
 }
 UE_LOG(LogTemp,Display,TEXT("JOINT_RESULT links=%d pairs=%d samples=%d steps=%d blocked=%d absent=%d elapsed=%.2f"),
  pilotIndex.Num(),bendPairs,bendPoses,bendFailures,bendFit,bendMissing,FPlatformTime::Seconds()-pilotClock);
 stage=99;FPlatformMisc::RequestExit(false);
}
