// Local-only geometry review. Traverse the same roads, collision scenes,
// lane corrections, bus islands and curb reservations as cruising traffic.
bool bendReview=false,verifyTurns=false;
int bendPairs=0,bendPoses=0,bendFailures=0,bendFit=0,bendMissing=0;
FString bendRows;
#include "MetroAlleyTurns.inl"
void checkBends(){
 if(stage==99)return;
 auto failBend=[&](const TCHAR* reason){
  UE_LOG(LogTemp,Error,TEXT("BENDS_FAIL %s"),reason);stage=99;FPlatformMisc::RequestExit(false);
 };
 if(FParse::Param(FCommandLine::Get(),TEXT("AlleyTurns"))){
  if(!pilotLoad()){failBend(TEXT("road data"));return;}
  measureAlleyTurns();return;
 }
 if(!stage){
  if(!pilotLoad()){failBend(TEXT("road data"));return;}
  verifyTurns=FParse::Param(FCommandLine::Get(),TEXT("VerifyBends"));
  pilotFleet=true;
  cruiseRoutes.build(network,pilotRules);
  for(int id=0;id<int(network.links.size());id++){
   const auto& link=network.links[id];
   if(link.len>=15.&&SeoulBend::surface(link)&&cruiseRoutes.has(id))pilotIndex.Add(id);
  }
  pilotIndex.Sort([&](int a,int b){
   auto x=cell(pt(network.nodes[network.links[a].b].p)),y=cell(pt(network.nodes[network.links[b].b].p));
   if(x.X!=y.X)return x.X<y.X;if(x.Y!=y.Y)return x.Y<y.Y;return a<b;
  });
  bendRows=TEXT("from,to,way_in,way_out,east,south,checked,conflict,adjusted,unresolved\n");
  pilotClock=FPlatformTime::Seconds();stage=1;
 }
 for(int n=0;n<360&&pilotCursor<pilotIndex.Num();n++){
  const int a=pilotIndex[pilotCursor++];const auto& approachLink=network.links[a];
  const auto vertex=network.nodes[approachLink.b].p,u=network.dir(a);
  network.outgoing(approachLink.b,[&](int b){
   const auto& outLink=network.links[b];const auto v=network.dir(b);
   if(outLink.len<15.||!SeoulBend::surface(outLink)||u.det(v)<.61||u.dot(v)<-.49||
      !cruiseRoutes.has(b)||!pilotRules.turn(network,a,b))return;
   if(!available.Contains(cell(pt(vertex)))||!pilotStream(pt(vertex))){++bendMissing;return;}
   int tested=0,occupied=0,repaired=0,held=0;
   for(unsigned variant=1;variant<=6;variant++){
    auto path=pilotRules.trace(network,{a,b},0.,outLink.len,variant);
    const double centre=path.nearest(vertex).s;
    if(centre<12.||centre+12.>=path.length())continue;
    const int mask=1<<(variant-1);
    tested|=mask;++bendPoses;
    for(double distance=centre-5.;distance<=centre+5.;distance+=.19){
     if(clearBend(path.at(distance),path.heading(distance)))continue;
     occupied|=mask;
     auto turn=SeoulBend::corner(network,path,distance);
     bool fits=SeoulBend::fit(network,path,turn,0.,[&](const auto& probe,XY axis){return clearBend(probe,axis);});
     if(fits){
      const double start=path.track[turn.first].s,end=path.track[turn.last].s;
      for(double s=start+.048;s<end;s+=.095){
       auto sample=path.at(s);auto axis=path.heading(s);
       for(double d:{-1.31,0.,1.31}){
        P p=pt(sample.p+axis*d);
        if(!roadClear(p,.92,terrain(p)+.137,false))fits=false;
       }
       if(!fits)break;
      }
     }
     if(fits){repaired|=mask;++bendFit;}else{held|=mask;++bendFailures;}
     break;
    }
   }
   if(!tested)return;
   if(verifyTurns){
    const auto* hint=SeoulBend::profile(network,a,b);
    if(int(hint?hint->inspect:0u)!=occupied||int(hint?hint->avoid:0u)!=held){
     failBend(TEXT("stale clearance table"));return;
    }
    for(unsigned variant=1;variant<=6;variant++)if(tested&(1<<(variant-1))){
     bool avoid=(held&int(SeoulBend::bit(variant)))!=0;
     if(SeoulBend::permits(network,a,b,variant)==avoid){failBend(TEXT("variant"));return;}
     if(avoid||!(occupied&int(SeoulBend::bit(variant))))continue;
     auto checkPath=pilotRules.trace(network,{a,b},0.,outLink.len,variant);
     if(!checkBendApproaches(checkPath,variant,0.,0.,checkPath.length())){
      failBend(TEXT("approach"));return;
     }
    }
   }
   ++bendPairs;
   bendRows+=FString::Printf(TEXT("%d,%d,%llu,%llu,%.3f,%.3f,%d,%d,%d,%d\n"),a,b,
    static_cast<unsigned long long>(approachLink.way),static_cast<unsigned long long>(outLink.way),
    vertex.x,vertex.y,tested,occupied,repaired,held);
  });
  if(stage==99)return;
  if(pilotCursor%15000==0)UE_LOG(LogTemp,Display,TEXT("BENDS_PROGRESS %d/%d sites=%d tiles=%d"),pilotCursor,pilotIndex.Num(),bendPairs,pilotTiles);
 }
 if(pilotCursor<pilotIndex.Num())return;
 if(!FFileHelper::SaveStringToFile(bendRows,*(review/TEXT("Bends.csv")),FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM)){
  failBend(TEXT("output"));return;
 }
 UE_LOG(LogTemp,Display,TEXT("BENDS_RESULT pairs=%d poses=%d fit=%d held=%d outside=%d tiles=%d seconds=%.1f"),
   bendPairs,bendPoses,bendFit,bendFailures,bendMissing,pilotTiles,FPlatformTime::Seconds()-pilotClock);
 stage=99;FPlatformMisc::RequestExit(false);
}
