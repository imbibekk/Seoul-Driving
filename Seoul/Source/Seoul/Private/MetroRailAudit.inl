// Check the actual track arrays after merging the extensions, including
// seams in the covered approaches. Distances here are model clearances.
bool railAudit=false;
void inspectRailContinuity(){
 if(stage==99)return;
 stage=99;
 auto fail=[](const TCHAR* reason){
  UE_LOG(LogTemp,Error,TEXT("RAIL_CONTINUITY_FAIL %s"),reason);
  FPlatformMisc::RequestExit(false);
 };
 if(!namsanActive||tracks.Num()!=3||departures.Num()!=22||!pilotLoad()){fail(TEXT("graph"));return;}
 int supports=0,stations=0,trainSamples=0,passages=0,bridges=0,collisions=0;
 double sideMin=1000.,headMin=1000.,fastest=0.,maxRate=0.;
 for(int line=0;line<tracks.Num();line++){
  const auto& r=tracks[line];
  if(!r.through||r.arc.Num()!=r.points.Num()||r.sectionSeconds.Num()!=r.last()||r.sectionMetres.Num()!=r.last()){
   fail(TEXT("segments"));return;
  }
  for(int i=1;i<r.arc.Num();i++){
   double run=r.arc[i]-r.arc[i-1];
   if(run<.1||FMath::Abs(run-(r.points[i]-r.points[i-1]).Size2D())>.0002){
    fail(TEXT("chainage"));return;
   }
  }
  if(line==1){
   int bents=0,tests=0;
   for(const auto& q:r.supports)if(q.Y==-5.47&&q.Z==5.47){
    ++bents;
    for(double y:{q.Y,q.Z}){
     const auto v=r.point(q.X,y,0.);
     if(v.Z-terrain(P(v.X,v.Y))<6.21){fail(TEXT("pier height"));return;}
     const auto p=xy(P(v.X,v.Y));
     network.around(p,19.,[&](int id){
      const auto& e=network.links[id];
      if(e.len<.02||!network.activeLink(id))return;
      const auto u=network.dir(id),delta=p-network.nodes[e.a].p;
      const double margin=(delta-u*FMath::Clamp(delta.dot(u),0.,e.len)).length()-e.width*.5;
      if(margin<1.65){
       if(++collisions<=15)UE_LOG(LogTemp,Display,TEXT("RIVER_PIER_FAIL s=%.2f side=%.2f road=%d margin=%.2f"),q.X,y,id,margin);
      }
      ++tests;
     });
    }
   }
   if(bents!=26||!tests){fail(TEXT("river supports"));return;}
   UE_LOG(LogTemp,Display,TEXT("RIVER_COLUMNS count=%d roadProbes=%d"),bents*2,tests);
  }
  for(int k=0;k<r.stations.Num();++k){
   const auto& stop=r.stations[k];
   const auto& fit=SeoulPlatforms::decks[(line==0?0:line==1?7:10)+k];
   if(fit.index!=k||fit.line!=line||FMath::Abs(stop.half-fit.half)>.001||
      FMath::Abs(stop.s-fit.s)>.001){fail(TEXT("platform binding"));return;}
   const bool river=line==1;
   double gapMin=1.e6,move=0.;int deckProbes=0;
   for(double x=-stop.half;x<stop.half+.25;x+=.25){
    const double arc=stop.s+FMath::Min(x,stop.half);
    const V seat=r.at(arc);
    if(fit.wayA)move=FMath::Max(move,FMath::Abs(seat.Z-fit.z));
    const auto root=xy(P(seat.X,seat.Y));
    network.around(root,15.,[&](int id){
     const auto& e=network.links[id];
     if(!network.activeLink(id)||e.len<.02||e.flags&1)return;
     const auto u=network.dir(id),offset=root-network.nodes[e.a].p;
     const double along=FMath::Clamp(offset.dot(u),0.,e.len);
     const double margin=(offset-u*along).length()-e.width*.5;
     if(margin>10.09)return;
     const double drop=river&&margin<=9.33?4.88:1.74;
     const double gap=seat.Z-drop-network.zAt(id,along);
     gapMin=FMath::Min(gapMin,gap);++deckProbes;
     if(gap<5.46){
      if(++collisions<=15)UE_LOG(LogTemp,Display,TEXT("PLATFORM_OBSTRUCTION name=%s road=%d side=%.3f height=%.3f"),*stop.latin,id,margin,gap);
     }
    });
   }
   if(move>.016||stop.half<ElevatedRail::spacing*ElevatedRail::cars*.5+4.){
    fail(TEXT("boarding plane"));return;
   }
   UE_LOG(LogTemp,Display,TEXT("PLATFORM_CHECK line=%d index=%d mapped=%d metres=%.3f move=%.3f gradeError=%.5f probes=%d minGap=%.3f name=%s"),
    line,k,int(fit.wayA!=0),stop.half*2.,stop.s-fit.pin,move,deckProbes,deckProbes?gapMin:-1.,*stop.latin);
  }
  for(int way:{1,-1}){
   double duration=railCircuit(r,way);
   auto last=ambientTrain(r,0.,way);
   bool run=false;
   double time=0.;
   int visited=1;
   for(int j=1;j<=FMath::CeilToInt(duration*48.);j++){
    const double sec=FMath::Min(duration,j/48.);
    const auto pose=ambientTrain(r,sec,way);
    const double distance=(pose.s-last.s)*way;
    if(distance<-.002){
     auto inside=[&](double s){
      for(int unit=0;unit<ElevatedRail::cars;unit++)
       if(!r.underCover(ElevatedRail::centre(s,way,unit)))return false;
      return true;
     };
     if(!inside(pose.s)||!inside(last.s)){fail(TEXT("visible reset"));return;}
     ++passages;
    }else{
     if(FMath::Abs(distance-.5*(last.speed+pose.speed)*(sec-time))>.003){
      fail(TEXT("travel"));return;
     }
     if(sec-time>1.e-6)maxRate=FMath::Max(maxRate,FMath::Abs(last.speed-pose.speed)/(sec-time));
    }
    if(pose.speed>.0001&&pose.doors>.001){fail(TEXT("door"));return;}
    fastest=FMath::Max(fastest,pose.speed);
    if(pose.speed>1.)run=true;
    if(run&&pose.doors>.9&&sec<duration-.5){++visited;run=false;}
    ++trainSamples;last=pose;time=sec;
   }
   if(visited!=r.stations.Num()){fail(TEXT("stops"));return;}
   stations+=visited;
  }
  for(int end=0;end<2;end++){
   const int way=end?1:-1;
   const double from=r.join[end],length=end?r.arc.Last()-from:from-r.arc[0];
   const auto& record=SeoulRailEnds::endRuns[line*2+end];
   int readings=0;
   auto measure=[&](P p,double top,bool pier){
    auto root=xy(p);
    network.around(root,7.,[&](int id){
     const auto& e=network.links[id];
     if(!network.activeLink(id)||e.len<.02||e.flags&1)return;
     const auto u=network.dir(id),offset=root-network.nodes[e.a].p;
     const double along=FMath::Clamp(offset.dot(u),0.,e.len);
     const double margin=(offset-u*along).length()-e.width*.5;
     if(pier)sideMin=FMath::Min(sideMin,margin);
     if(margin>(pier?1.65:5.28))return;
     double seat=network.zAt(id,along);
     const double gap=top-seat;
     if(!pier){++bridges;headMin=FMath::Min(headMin,gap);}
     if(pier||gap<7.22){
      if(++collisions<=15)UE_LOG(LogTemp,Display,TEXT("RAIL_OBSTRUCTION extension=%d road=%d margin=%.2f gap=%.3f pillar=%d"),record.index,id,margin,gap,int(pier));
     }
    });
   };
   for(int j=0;j<record.bents;j++){
    const auto& pier=record.columns[j];++supports;
    for(double side:{pier.y,pier.z}){
     V q=r.point(from+way*pier.x,way*side,0.);
     measure(P(q.X,q.Y),q.Z,true);if(pier.y==pier.z)break;
    }
   }
   for(double at=0.;at<=length+.35;at+=.35){
    const double s=from+way*FMath::Min(length,at);
    measure(r.groundAt(s),r.at(s).Z,false);++readings;
   }
   UE_LOG(LogTemp,Display,TEXT("RAIL_COVERAGE extension=%d points=%d supports=%d length=%.2f samples=%d"),record.index,record.points,record.bents,length,readings);
  }
 }
 UE_LOG(LogTemp,Display,TEXT("RAIL_CLEARANCE supports=%d stations=%d positions=%d resets=%d roadTests=%d obstructions=%d side=%.3f vertical=%.3f vmax=%.3f amax=%.3f"),
  supports,stations,trainSamples,passages,bridges,collisions,sideMin,headMin,fastest,maxRate);
 if(collisions||supports!=99||stations!=28||passages!=6||bridges<1000||fastest>20.001||maxRate>1.061){
  fail(TEXT("totals"));return;
 }
 UE_LOG(LogTemp,Display,TEXT("RAIL_CONTINUITY_OK"));
 FPlatformMisc::RequestExit(false);
}
