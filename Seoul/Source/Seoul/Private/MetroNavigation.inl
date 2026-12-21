// The city challenge uses a finite stretch of actual directed lane geometry.
// Ordinary GPS trips and the challenge share a trace, distance cues and a stop marker.
 Route gps;
 std::vector<SeoulRoads::Guidance> hints;
 FString destination;
 bool race=false;
 int checkpoint=0,journeys=0;
 double gpsS=0,finishTime=0,offRoute=0,hold=0,journeyTime=0;
 void clearRoute(){
  gps=Route{};hints.clear();destination.Empty();race=false;checkpoint=0;gpsS=0;finishTime=0;offRoute=0;hold=0;journeyTime=0;
 }
 bool routing()const{return gps.track.size()>1;}
 void flash(FString text,double duration=2.8){msg=MoveTemp(text);notice=duration;}
 SeoulRoads::Fix fix()const{
  return network.snap(xy(here()),XY{cos(car.heading),sin(car.heading)},100.,lastZ,true);
 }
 bool guide(P target,FString label,bool rerouting=false){
  auto start=fix(),end=network.snap(xy(target),{},135.,-5000.,true);
  if(start.id<0||end.id<0||!within(target)){flash(TEXT("No connected road nearby"));return false;}
  std::vector<int> ids;Route directions;
  if(!originalRoutes&&!car.walking){
   if(!pilotLoad()){flash(TEXT("Verified road data unavailable"));return false;}
   auto a=pilotPlan->snap(xy(here()),24.,{cos(car.heading),sin(car.heading)},lastZ);
   auto b=pilotPlan->snap(xy(target),135.,{},-5000.,true);
   if(a.id>=0&&b.id>=0){
    if((xy(target)-SeoulPilot::campus).length()<12.){
     b=pilotPlan->end;ids=pilotPlan->route(a);
    }else{
     // Reroutes reuse the alternate tree storage and the full city's reverse
     // index. The partial tree cannot be used for a later agent destination.
     pilotAlternateIndex=-1;
     if(!pilotAlternate)pilotAlternate=MakeUnique<SeoulPilot::Destination>(network,pilotRules,pilotPlan.Get());
     if(pilotAlternate->plan(b,a.id))ids=pilotAlternate->route(a);
    }
    if(!ids.empty())directions=pilotRules.trace(network,ids,a.s,b.s);
   }
   if(ids.empty()){
    if(!rerouting)flash(TEXT("No verified route from this lane"));
    return false;
   }
  }else{
   ids=network.connect(start,end,true);
   directions=network.trace(ids,start.s,end.s);
  }
  if(directions.length()<6.){if(!rerouting)flash(TEXT("Choose a destination farther away"));return false;}
  clearRoute();gps=MoveTemp(directions);destination=label;hints=SeoulRoads::guidance(network,gps);
  if(checking)UE_LOG(LogTemp,Display,TEXT("NAV_ROUTE %.1f m via %d arcs"),gps.length(),int(ids.size()));
  if(rerouting)flash(TEXT("Route updated"),1.4);
  return true;
 }
 P marker()const{
  if(!routing())return here();
  double fraction=race?(checkpoint+1)/3.:1.;
  return pt(gps.at(gps.length()*fraction).p);
 }
 bool beginRun(){
  if(car.walking){flash(TEXT("Get in the car to start"));return false;}
  auto start=fix();
  if(start.id<0||start.score>18.){flash(TEXT("Start on a connected road"));return false;}
  double best=1.e12;Route winner;
  // Prefer a sweep ahead with clearance for the player car, including both bumpers.
  for(int j=0;j<32;j++){
   auto seq=network.cruise(start.id,1103u+unsigned(j)*3187u+unsigned(journeys)*79u,470.+start.s);
   auto candidate=network.trace(seq,start.s,network.links[seq.back()].len);
   if(candidate.length()<152.)continue;
   double reach=FMath::Min(460.,candidate.length()-8.);
   int turns=0;double score=0.;
   for(auto& cue:candidate.cues)if(cue.s<reach){turns++;score+=FMath::Abs(cue.angle)*38.;}
   for(double s=0;s<=reach;s+=2.5){
    auto sample=candidate.at(s);
    auto& e=network.links[sample.id];
    P p=pt(sample.p);
    if(!free(p,1.24,e.flags&2)||!within(p)||e.width<4.9){reach=s-7.;break;}
   }
   if(reach<137.)continue;
   score+=FMath::Abs(385.-reach)+turns*8.;
   if(score>=best)continue;
   best=score;
   auto end=candidate.at(reach);
   while(!candidate.track.empty()&&candidate.track.back().s>=reach)candidate.track.pop_back();
   candidate.track.push_back(end);
   std::erase_if(candidate.cues,[&](const auto& v){return v.s>reach;});
   std::erase_if(candidate.stops,[&](const auto& v){return v.s>reach;});
   winner=MoveTemp(candidate);
  }
  if(winner.length()<135.){flash(TEXT("Find a longer clear road"));return false;}
  clearRoute();race=true;gps=MoveTemp(winner);destination=TEXT("CITY RUN");
  finishTime=FMath::CeilToDouble(22.+gps.length()/7.+double(gps.stops.size())*14.);
  flash(TEXT("Pass two gates and stop at the third"),3.);
  if(checking)UE_LOG(LogTemp,Display,TEXT("RUN_STARTED %.2f seconds %.2f m"),finishTime,gps.length());
  return true;
 }
 // Projecting only onto the plan view lets a surface street advance the
 // GPS past a tunnel or a flyover. Use elevation whenever either side is
 // a rebuilt road, with a little room for the grade across a lane change.
 bool routeLevel(const SeoulRoads::Sample& sample,P p,double z)const{
  if(FMath::Abs(z-.137-sample.z)<=2.55)return true;
  if(network.links[sample.id].flags&SeoulRoads::Network::gradedFlag)return false;
  return !layerAt(p,z).road;
 }
 void navigator(double dt){
  if(!routing())return;
  if(race){
   journeyTime+=dt;
   if(journeyTime>finishTime){clearRoute();flash(TEXT("Time up   /   T to retry"));return;}
  }
  auto nearest=gps.nearest(xy(here()),FMath::Max(0.,gpsS-65.),gpsS+164.);
  const bool routeMatched=nearest.id>=0&&nearest.score<32.*32.&&routeLevel(gps.at(nearest.s),here(),lastZ);
  if(routeMatched){gpsS=nearest.s;offRoute=0;}
  else{
   offRoute+=dt;
   if(!race&&offRoute>1.45&&!car.walking){
    offRoute=0;
    guide(pt(gps.track.back().p),destination,true);
   }
  }
  double distance=(marker()-here()).Size();
  if(!race){
   if(routeMatched&&distance<13.&&gpsS>gps.length()-33.&&routeLevel(gps.track.back(),here(),lastZ)){clearRoute();flash(TEXT("Destination reached"));}return;
  }
  if(car.walking||distance>11.||FMath::Abs(lastZ-gps.at(gps.length()*(checkpoint+1)/3.).z)>4.){hold=0;return;}
  if(checkpoint<2){
   checkpoint++;flash(checkpoint==1?TEXT("Gate 1 of 2"):TEXT("Gate 2 of 2   /   Stop at the finish"),1.55);
   if(checking)UE_LOG(LogTemp,Display,TEXT("RUN_GATE %d %.2f"),checkpoint,journeyTime);
   return;
  }
  if(FMath::Abs(car.speed)<.55)hold+=dt;else hold=0;
  if(hold>=.6){
   journeys++;
   if(checking)UE_LOG(LogTemp,Display,TEXT("RUN_COMPLETE %d time %.2f travelled %.2f"),journeys,journeyTime,gpsS);
   flash(FString::Printf(TEXT("Run %d complete    %.1f s"),journeys,journeyTime),5.);
   clearRoute();
  }
 }
