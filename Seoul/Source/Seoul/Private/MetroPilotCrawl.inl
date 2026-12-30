// Low-speed negotiation of a pinched merge. A line-of-sight distance
// alone does not describe a turning car. Roll candidates through the same
// steering and engine, keeping each nearby vehicle in its occupied space.
// This chooses an aim point. Only the ordinary drive() loop moves the car.
struct PilotCrawl{
 double start=-1.,shift=0.,nextTry=0.,expire=0.,holdThrough=3.6;
 bool slots[38]{};
 bool active()const{return start>=0.;}
 double offset(double along)const{
  if(!active())return 0.;
  double fraction=std::clamp((along-start-holdThrough)/4.2,0.,1.);
  return shift*(1.-fraction*fraction*(3.-2.*fraction));
 }
};
PilotCrawl pilotCrawl;
bool fixedDuringCrawl(int index)const{
 if(!pilotCrawl.active()||index<0||index>coachSlot||!pilotCrawl.slots[index])return false;
 if(index==coachSlot)return service>=0&&trip.velocity<.03&&coachWaiting>2.;
 return index<traffic.Num()&&traffic[index].live&&traffic[index].stationary>2.&&
        traffic[index].speed<.03&&traffic[index].easeBack<=0.;
}
bool laneRoomForCrawl(SeoulRoads::XY position,double s)const{
 using namespace SeoulRoads;
 // Find supporting pavement only on this route. Never borrow another
 // street at a bridge or cross the centre line of a two-way approach.
 for(double d:{0.,-2.,2.,-5.,5.,-8.,8.}){
  auto p=gps.at(s+d);int k=p.id;
  if(k<0)continue;
  const auto& link=network.links[k];
  if(link.flags&(Network::gradedFlag|Network::coveredFlag|Network::busOnlyFlag|2))continue;
  auto delta=position-network.nodes[link.a].p,fwd=network.dir(k);
  double along=delta.dot(fwd),across=fwd.det(delta);
  if(along<-.42||along>link.len+.42)continue;
  if(const auto* profile=network.profileFor(k)){
   auto limits=profile->at(k==profile->approach?along:link.len-along);
   across-=k==profile->approach?limits.middle:-limits.middle;
  }
  if(std::abs(across)>link.width*.5-1.07)continue;
  if(!(link.flags&8)&&link.width>=5.8&&across<.71)continue;
  return true;
 }
 return false;
}
// Inside a marked turn the guide can temporarily lie outside the two
// straight lane envelopes. Allow only the original steering target in that
// corner, never a lateral detour across an opposing lane.
bool onGuidedTurn(SeoulRoads::XY position,double s)const{
 const auto pose=gps.at(s);
 if(pose.id<0||(pose.p-position).size2()>1.35*1.35)return false;
 const auto& link=network.links[pose.id];
 if(link.flags&(SeoulRoads::Network::gradedFlag|SeoulRoads::Network::coveredFlag|
                SeoulRoads::Network::busOnlyFlag|2))return false;
 for(const auto& cue:gps.cues){
  if(cue.s<s-8.)continue;
  if(cue.s>s+8.)break;
  if(FMath::Abs(cue.angle)>.70&&FMath::Abs(cue.angle)<2.45)return true;
 }
 return false;
}
void testCrawl(){
 for(int j=0;j<driverSlot&&j<traffic.Num();j++)if(holdsForMotor(j))return;
 const double now=pilotControl.duration;
 bool moving=pilotCrawl.active();
 if(moving&&(gpsS>pilotCrawl.start+pilotCrawl.holdThrough+4.3||now>pilotCrawl.expire||car.speed>1.72)){
  pilotCrawl={};return;
 }
 if(now<pilotCrawl.nextTry||(!moving&&
      (driverWaiting<7.5||car.speed>.09||!pilotYielding)))return;
 const auto old=pilotCrawl;
 pilotCrawl={};pilotCrawl.nextTry=now+2.2;
 if(gpsS+13.>gps.length()||(!laneRoomForCrawl(xy(here()),gpsS)&&!onGuidedTurn(xy(here()),gpsS)))return;
 // The clearance test can refine a conservative hold for a stationary
 // body. Any rolling traffic retains its normal, predictive priority.
 int nearby[38],count=0;
 for(int j=0;j<traffic.Num()&&j<driverSlot;j++){
  const auto& m=traffic[j];
  if(!m.live||!SeoulFlow::sameSurface(lastZ-.137,m.z)||(m.point-here()).SizeSquared()>17.*17.)continue;
  if(!moving&&SeoulFlow::queuedAtSignal(personalSpace(here(),P(cos(car.heading),sin(car.heading))),footprint(m),m.waitFor))return;
  if(m.stationary>3.&&m.speed<.02&&m.easeBack<=0.)nearby[count++]=j;
  else if((m.point-here()).SizeSquared()<9.*9.&&m.speed>.14)return;
 }
 double holdThrough=3.6;
 if(service>=0&&FMath::Abs(lastZ-busZ)<2.7&&(busP-here()).SizeSquared()<19.*19.){
  if(trip.velocity>.025||coachWaiting<3.)return;
  nearby[count++]=coachSlot;
  // An offset that clears the back of a bus can steer straight back
  // into its front corner. Hold the passing line beside the full body
  // and test the return as well, including the car's rear overhang.
  // A moving coach immediately resumes normal predictive priority.
  const P forward(cos(car.heading),sin(car.heading));
  const double ahead=(busP-here())|forward;
  if((forward|busU)>.87&&ahead> -5.&&ahead<10.&&
     FMath::Abs(cross(forward,busP-here()))<4.9)
   holdThrough=FMath::Max(holdThrough,ahead+5.38+CityFleet::chassis[personal.model].length+.45);
 }
 if(!count)return;
 SeoulFlow::Body bodies[38];
 double minimum[38];
 auto present=personalSpace(here(),P(cos(car.heading),sin(car.heading)));
 for(int i=0;i<count;i++){
  int slot=nearby[i];
  bodies[i]=slot==coachSlot?SeoulFlow::Body{xy(busP),xy(busU),5.38,1.33}:footprint(traffic[slot]);
  double gap=present.gap(bodies[i]);
  if(gap<.08)return;
  minimum[i]=FMath::Min(.22,gap);
 }
 // Validate the entire pull-around, including the return to lane. Do not
 // start just because the first metre is clear. Treat the rare pinch below
 // 22 cm as an opportunity only for increasing clearance.
 auto canFollow=[&](PilotCrawl& candidate){
  Hongdae::Motion motion=car;
  auto preview=pilotControl;
  SeoulPilot::Sensors quiet;quiet.ceiling=1.16;
  for(int trialFrame=0;trialFrame<95+int((candidate.holdThrough-3.6)*9.);trialFrame++){
   double dt=.12;
   auto action=preview.command(motion,gps,quiet,dt,candidate.offset(preview.s));
   if(preview.offPath||preview.arrived||action.brake)return false;
   CityFleet::tune(personal.model,motion,action);
   motion.Step(dt,action,[](double,double){return true;});
   P point(motion.x,motion.y),axis(cos(motion.heading),sin(motion.heading));
   auto shape=personalSpace(point,axis);
   for(int i=0;i<count;i++){
    if(shape.gap(bodies[i])<minimum[i]-1.e-6)return false;
   }
   if((!laneRoomForCrawl(shape.p,preview.s)&&(candidate.shift!=0.||!onGuidedTurn(shape.p,preview.s)))||preview.errorM>1.71){
    if(measureCosts&&driverWaiting<24.&&candidate.shift==0.)UE_LOG(LogTemp,Display,TEXT("PILOT_CRAWL_LANE edge=%d lane=%.3f,%.3f s=%.2f error=%.2f"),pilotControl.edge,point.X,point.Y,preview.s,preview.errorM);
    return false;
   }
   if(!within(point)||!tiles.Contains(cell(point))||reserved(point,shape.length,axis)||
      hitsDock(point,.92)||islandOverlap(point,shape.length,axis))return false;
   double z=terrain(point)+.137;
   if(!roadClear(point,.97,z,false)||!roadClear(point+axis*1.49,.9,z,false)||
      !roadClear(point-axis*1.49,.9,z,false))return false;
   for(auto* group:{&commuters,&walkers})for(const auto& w:*group)if(w.live){
    P delta=w.p-point;
    if(FMath::Abs(delta|axis)<3.1&&FMath::Abs(cross(axis,delta))<1.52)return false;
   }
   if(preview.s>=candidate.start+candidate.holdThrough+5.9&&preview.s>=gpsS+2.25)return true;
  }
  return false;
 };
 for(double shift:{0.,.32,-.32,.61,-.61,.94,-.94,1.21,-1.21}){
  PilotCrawl chosen;
  chosen.start=moving?old.start:gpsS;
  chosen.holdThrough=moving?old.holdThrough:holdThrough;
  chosen.shift=moving?old.shift:shift;
  chosen.nextTry=now+.30;chosen.expire=moving?old.expire:now+11.4+chosen.holdThrough;
  if(canFollow(chosen)){
   for(int i=0;i<count;i++)chosen.slots[nearby[i]]=true;
   pilotCrawl=chosen;
   if(!moving&&measureCosts)UE_LOG(LogTemp,Display,TEXT("PILOT_CRAWL edge=%d offset=%.2f s=%.1f hold=%.1f"),pilotControl.edge,shift,gpsS,chosen.holdThrough);
   return;
  }
  if(moving)break;
 }
}
