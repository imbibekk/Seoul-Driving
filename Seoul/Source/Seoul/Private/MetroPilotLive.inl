// The host owns a private, one-game mailbox. Every command is checked on the game
// thread. No network listener, console execution, user-supplied paths or key injection.
enum class PilotMode { Human, Route, Pedals, Hold };
PilotMode pilotMode=PilotMode::Human;
FString pilotDir,pilotStatus=TEXT("manual"),pilotLeaseText;
int pilotOrigin=0,pilotGoal=1;
P pilotTarget=P::ZeroVector;
TUniquePtr<SeoulPilot::Destination> pilotAlternate;
int pilotAlternateIndex=-1;
TUniquePtr<SeoulPilot::Destination> areaPlan;
const SeoulPilot::Destination& areaArrival(const SeoulPilot::Destination& usual,int goal,SeoulRoads::Fix from){
 if(!namsanActive)return usual;
 const auto other=SeoulArrival::otherSide(usual,goal);
 if(other.id<0)return usual;
 if(!areaPlan||areaPlan->end.id!=other.id||areaPlan->end.s!=other.s){
  auto fresh=MakeUnique<SeoulPilot::Destination>(network,pilotRules,pilotPlan.Get());
  if(!fresh->plan(other))return usual;
  areaPlan=MoveTemp(fresh);
 }
 return SeoulArrival::preferOther(usual,*areaPlan,from)?*areaPlan:usual;
}
double pilotHeartbeat=0.,pilotCheckAt=0.,pilotUntil=0.,pilotStuck=0.,pilotViewUntil=0.,pilotYaw=0.,pilotPitch=0.;
double pilotWallAt=0.;
Hongdae::Input pilotPedals;
int pilotTrafficStops=0,pilotQueueStops=0;
SeoulFlow::StripeHold driverStripe;
bool pilotStoppedBefore=false,pilotYielding=false;
void setPilotStatus(const TCHAR* status,bool queueHold=false){
 pilotStatus=status;pilotYielding=queueHold;
}
#include "MetroPilotCrawl.inl"
static bool pilotKey(const FString& tag){
 if(tag.Len()!=32)return false;
 for(int i=0;i<32;++i)if(!FChar::IsHexDigit(tag[i]))return false;
 return true;
}
void pilotRelease(const TCHAR* why,bool brake){
 driverStripe={};
 pilotMode=brake?PilotMode::Hold:PilotMode::Human;setPilotStatus(why);
 pilotCrawl={};pilotPedals={};pilotStuck=0.;pilotViewUntil=0.;
}
bool pilotStart(){
 FString nonce;
 if(!FParse::Value(FCommandLine::Get(),TEXT("PilotSession="),nonce))return true;
 if(!pilotKey(nonce)||checking||!pilotLoad())return false;
 FParse::Value(FCommandLine::Get(),TEXT("PilotOrigin="),pilotOrigin);
 if(!pilotSpawn(pilotOrigin,true))return false;
 auto& io=IFileManager::Get();
 auto folder=FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()/TEXT("Pilot")/nonce);
 if(io.DirectoryExists(*folder)||!io.MakeDirectory(*folder,true))return false;
 pilotDir=folder;
 pilotHeartbeat=pilotWallAt=FPlatformTime::Seconds();
 UE_LOG(LogTemp,Display,TEXT("PILOT_READY %s"),*pilotDir);
 return true;
}
bool pilotAvailable()const{
 return !checking&&!car.walking&&!map&&!aerial&&!withBus&&!riding&&!onTrain&&!job.live()&&!touring63&&!atVenue()&&
        passage.slot<0&&runPhase==RunPhase::Free&&!almanac&&!photo;
}
bool pilotRoute(int goal,bool follow){
 if(!pilotAvailable()||!pilotPlan||goal<0||goal>=int(pilotCatalog.points.size()))return false;
 auto hereFix=pilotPlan->snap(xy(here()),12.,{cos(car.heading),sin(car.heading)},lastZ);
 auto born=pilotCatalog.points[pilotOrigin].road;
 if((pilotRules.position(network,born.id,born.s)-xy(here())).length()<.25&&network.dir(born.id).dot({cos(car.heading),sin(car.heading)})>.98)hereFix=born;
 if(hereFix.id<0)return false;
 bool ok=false;
 if(goal==1){
  ok=pilotPath(*pilotPlan,hereFix,TEXT("Yonsei Main Gate"));
 }else{
  auto target=namsanActive?SeoulArrival::inbound(*pilotPlan,pilotCatalog,goal):pilotCatalog.points[goal].road;
  if(target.id<0)return false;
  // Keep one bounded alternate tree and share the incoming-edge index.
  if(!pilotAlternate)pilotAlternate=MakeUnique<SeoulPilot::Destination>(network,pilotRules,pilotPlan.Get());
  if(goal==0&&!namsanActive)target=pilotAlternate->snap(xy(palaceReturn()),30.,{},-5000.,true);
  if(goal!=pilotAlternateIndex){
   if(!pilotAlternate->plan(target))return false;
   pilotAlternateIndex=goal;
  }
  const bool area=pilotCommute&&FParse::Param(FCommandLine::Get(),TEXT("VisitorCases"));
  const auto& chosen=area?areaArrival(*pilotAlternate,goal,hereFix):*pilotAlternate;
  ok=pilotPath(chosen,hereFix,goal==0?TEXT("Gwanghwamun"):TEXT("Selected location"));
 }
 if(!ok)return false;
 pilotTarget=gps.track.empty()?here():pt(gps.track.back().p);
 driverStripe={};pilotCrawl={};pilotGoal=goal;pilotStuck=0.;pilotStoppedBefore=false;pilotTrafficStops=pilotQueueStops=0;
 if(!routing()||gps.length()<2.5){pilotRelease(TEXT("arrived"),true);return true;}
 if(follow){pilotMode=PilotMode::Route;setPilotStatus(TEXT("driving"));}
 else pilotRelease(TEXT("planned"),pilotMode!=PilotMode::Human);
 return true;
}
struct PilotPerception {
 SeoulPilot::Sensors sensors;
 int signal=-1,phase=-1,lamp=-1,cars=0,people=0,stopMark=-1;
 double distance=1.e6;
 bool measured=false;
};
// Once the front axle overhang has cleared the bar, a phase change behind
// the bumper must not strand the car between two closely spaced signals.
// This is also the exact entry test used to record red-light violations.
double leadingStation(double centre)const{
 auto bumper=xy(here())+SeoulRoads::XY{cos(car.heading),sin(car.heading)}*CityFleet::chassis[personal.model].length;
 auto front=gps.nearest(bumper,FMath::Max(0.,centre-.5),centre+7.);
 return front.id>=0?FMath::Max(centre,front.s):centre;
}
// Check the space a coach will need after opening its doors or leaving
// a stop line. Its current body can be clear, yet its nose will enter the
// turn before a car can finish crossing. Wait on the inbound road.
void allowCoachSpace(PilotPerception& sensed,P axis)const{
 if(pilotMode!=PilotMode::Route||service<0||!routing()||FMath::Abs(busZ-lastZ)>2.65||
    (busP-here()).SizeSquared()>42.*42.||((busP-here())|axis)<3.5)return;
 const double facing=axis|busU;
 const bool oncoming=facing<-.81&&
   FMath::Abs(cross(axis,busP-here()))<7.5&&cross(axis,busP-here())<-.55;
 const bool stopped=sensed.lamp==int(SeoulRoads::Lamp::Red)&&sensed.distance<20.&&facing<.35;
 if(!oncoming&&!stopped)return;
 const auto& line=lines[service];
 // A red-light queue should leave room for a long vehicle to cross.
 // With priority traffic approaching from ahead also check a left turn.
 double aim=stopped?FMath::Max(1.,sensed.distance-2.9):0.;
 if(oncoming){
  for(const auto& cue:gps.cues){
   if(cue.s<gpsS-1.)continue;
   if(cue.s>gpsS+19.)break;
   if(cue.angle<-.58&&cue.angle>-2.66)aim=FMath::Max(aim,cue.s-gpsS+2.5);
  }
 }
 if(aim<.65)return;
 double span=FMath::Min(line.path.length()-trip.along,stopped?37.:20.);
 if(span<1.5)return;
 const double spacingCoach=.8;
 const int n=FMath::Min(46,int(span/spacingCoach));
 SeoulFlow::Body predicted[47];
 for(int i=0;i<=n;++i){
  double t=trip.along+i*spacingCoach;
  predicted[i]={xy(line.at(t)),xy(line.axis(t)),5.38,1.33};
 }
 for(double d=.45;d<=aim;d+=.47){
  auto next=gps.at(gpsS+d);
  if(FMath::Abs(next.z-(lastZ-.137))>2.)break;
  auto moving=personalSpace(pt(next.p),pt(gps.heading(gpsS+d)));
  for(int i=1;i<=n;++i){
   const auto& bus=predicted[i];
   if((moving.p-bus.p).size2()>90.||moving.gap(bus)>.4)continue;
   // Stay on the approach only while the other vehicle can pass. A
   // departing coach's rear does not overrule an occupied junction.
   if((bus.p-xy(here())).dot(bus.u)>7.8||moving.u.dot(bus.u)>.69)continue;
   sensed.sensors.limit(FMath::Max(0.,d-.42),SeoulPilot::Sensors::Coach);
   return;
  }
 }
}
void commitApproach(){
 const auto k=pilotControl.enteredStops;
 if(k>=gps.stops.size()||gps.stops[k].s>pilotControl.s+8.)return;
 pilotControl.recordEntry(gps,leadingStation(pilotControl.s),[&](const auto& mark){
  return observedLight(mark.group,mark.phase)==SeoulRoads::Lamp::Red;
 });
}
PilotPerception pilotSense(SeoulFlow::StripeHold* commit=nullptr)const{
 const auto priorStripe=driverStripe;
 if(commit)*commit={};
 using namespace SeoulRoads;
 PilotPerception result;
 P dir(cos(car.heading),sin(car.heading));
 auto& v=result.sensors;
 if(roadLimit>0)v.ceiling=roadLimit/3.6;
 if(pilotCrawl.active())v.ceiling=FMath::Min(v.ceiling,1.16);
 auto mustStop=[&](Lamp shade,double distance){
  return shade==Lamp::Red||(shade==Lamp::Amber&&distance>car.speed*car.speed/13.+car.speed*.16+.28);
 };
 if(pilotMode==PilotMode::Route&&grants[driverSlot].by>=0&&!fixedDuringCrawl(grants[driverSlot].by)){
  const auto& yieldRule=grants[driverSlot];
  v.limit(yieldRule.gap,yieldRule.by==coachSlot?SeoulPilot::Sensors::Coach:SeoulPilot::Sensors::Vehicle);
 }
 if(pilotMode==PilotMode::Route&&car.speed>=5.&&intents[driverSlot].active){
  for(int j=0;j<driverSlot&&j<traffic.Num();++j){
   if(!traffic[j].live)continue;
   v.ceiling=FMath::Min(v.ceiling,SeoulFlow::turningPace(intents[j],intents[driverSlot]));
  }
 }
 double crossingGap=stopBeforeStripes(here(),dir,lastZ,car.speed);
 if(crossingGap<80.)v.limit(crossingGap,SeoulPilot::Sensors::Person);
 if(routing()){
  auto stop=std::lower_bound(gps.stops.begin(),gps.stops.end(),gpsS-.25,[](const auto& a,double b){return a.s<b;});
  if(pilotMode==PilotMode::Route&&stop!=gps.stops.end()&&stop->s<gpsS+8.){
   double front=leadingStation(gpsS);
   while(stop!=gps.stops.end()&&stop->s<=front){
    if(size_t(stop-gps.stops.begin())>=pilotControl.enteredStops&&
       observedLight(stop->group,stop->phase)==Lamp::Red)break;
    ++stop;
   }
  }
  if(stop!=gps.stops.end()){
   auto shade=observedLight(stop->group,stop->phase);
   result.signal=stop->group;result.stopMark=stop->mark;result.phase=stop->phase;result.lamp=int(shade);result.distance=stop->s-gpsS;
   if(auto* slot=byGroup.Find(stop->group))result.measured=!changing.IsEmpty()&&monitored[*slot].blending;
   if(mustStop(shade,result.distance)&&result.distance<82.)
    v.limit(result.distance-SeoulRoads::DriverStop,SeoulPilot::Sensors::Signal);
   else if(auto next=priorStripe.next(*stop,result.distance-SeoulRoads::DriverStop,crossingGap,car.speed);next.held()){
    if(commit)*commit=next;
    // This pedestrian hold is at the traffic light. Queue courtesy
    // must stay disabled even while the light is green.
    v.limit(result.distance-SeoulRoads::DriverStop,SeoulPilot::Sensors::Signal);
   }
   // Short blocks can place the next red bar inside our stopping distance
   // while the nearest light is still green.
   for(auto following=stop+1;following!=gps.stops.end()&&following->s<gpsS+48.;++following){
    double gap=following->s-gpsS;
    auto next=observedLight(following->group,following->phase);
    if(mustStop(next,gap)){
     v.limit(gap-SeoulRoads::DriverStop,SeoulPilot::Sensors::Signal);break;
    }
   }
  }
 }
 if(!routing()||pilotMode==PilotMode::Pedals){
  for(const auto& signal:approaches){
   P delta=signal.bar-here();
   double ahead=delta|dir;
   if(ahead<0.||ahead>=result.distance||(dir|signal.u)<.84||FMath::Abs(cross(dir,delta))>signal.w*.5+.5||
      FMath::Abs(lastZ-signal.z)>2.7)continue;
   auto shade=observedLight(signal.group,signal.phase);
   result.signal=signal.group;result.stopMark=signal.mark;result.phase=signal.phase;result.distance=ahead;result.lamp=int(shade);
   if(mustStop(shade,ahead))
    v.limit(ahead-SeoulRoads::DriverStop,SeoulPilot::Sensors::Signal);
  }
 }
 // A kerb can be inside today's line of sight but outside the turning
 // circle. After a sustained stop predict the same driver, steering rate
 // and tyres at a walking pace. Retain all crossing and signal holds.
 bool canPreview=pilotMode==PilotMode::Route&&routing()&&driverWaiting>2.6&&car.speed<.12;
 TArray<SeoulFlow::Body,TInlineAllocator<80>> slowBend;
 auto crawlClear=[&](P centre,double margin,double side){
  if(!canPreview)return false;
  if(slowBend.IsEmpty()){
   auto preview=pilotControl;
   auto motion=car;
   SeoulPilot::Sensors quiet;quiet.ceiling=1.08;
   for(int forecastStep=0;forecastStep<67;forecastStep++){
    P axis(cos(motion.heading),sin(motion.heading));
    slowBend.Add(personalSpace({motion.x,motion.y},axis));
    auto throttle=preview.command(motion,gps,quiet,.12);
    if(preview.offPath||preview.arrived)break;
    CityFleet::tune(personal.model,motion,throttle);
    motion.Step(.12,throttle,[](double,double){return true;});
   }
  }
  if(slowBend.Num()<65)return false;
  for(const auto& next:slowBend){
   auto d=xy(centre)-next.p;
   if(std::abs(next.u.dot(d))<margin&&std::abs(next.u.det(d))<side)return false;
  }
  return true;
 };
 auto assess=[&](P p,double z,double margin,double side,double speed,SeoulPilot::Sensors::Cause kind){
  if(FMath::Abs(lastZ-z)>2.65)return;
  P d=p-here();
  double along=d|dir;
  if(along<=.05||along>65.||FMath::Abs(cross(dir,d))>side)return;
  if(along>9.&&routing()){
   auto q=gps.nearest(xy(p),FMath::Max(0.,gpsS-1.),gpsS+76.);
   if(q.id<0||q.score>FMath::Square(side+.44))return;
  }
  if(kind==SeoulPilot::Sensors::Person&&along<5.8&&crawlClear(p,2.99,1.425)){
   v.ceiling=FMath::Min(v.ceiling,1.08);return;
  }
  v.limit(along-margin,kind,speed);
 };
 for(const auto& m:traffic)if(m.live){
  ++result.cars;
  if(fixedDuringCrawl(int(&m-traffic.GetData())))continue;
  P d=m.point-here(),axis=m.direction();
  if(!SeoulFlow::sameSurface(m.z,lastZ-.137)||d.SizeSquared()>70.*70.||(d|dir)<-.4)continue;
  double pace=FMath::Max(0.,m.speed*(axis|dir));
  // A motor that is yielding across a merge can be closer to our
  // current bearing than to the lane as it curves away. At walking
  // speed check the complete swept route and keep a crawl limit.
  if(pilotMode==PilotMode::Route&&m.waitFor==-5&&m.stationary>4.5&&
     car.speed<1.5&&d.SizeSquared()<7.*7.&&intents[driverSlot].active&&
     SeoulFlow::canPass(footprint(m),intents[driverSlot],.25)){
   v.ceiling=FMath::Min(v.ceiling,1.15);
   continue;
  }
  if((dir|axis)>.78)assess(m.point,m.z,4.69,2.05,pace,SeoulPilot::Sensors::Vehicle);
  // Intersect the actual oriented collision envelope along the curved approach.
  // A crossing or turning vehicle can present its side before its centre arrives.
  if(d.SizeSquared()>32.*32.)continue;
  auto expected=footprint(m);
  double prior=personalSpace(here(),dir).gap(expected);
  for(double travel=.22;travel<30.;travel+=.48){
   P q=here()+dir*travel,heading=dir;
   if(routing()&&pilotMode==PilotMode::Route&&travel>1.4){
    double blend=FMath::Clamp((travel-1.4)/5.,0.,1.);
    q+=blend*(pt(gps.at(gpsS+travel).p)-q);
    heading=(dir*(1.-blend)+pt(gps.heading(gpsS+travel))*blend).GetSafeNormal();
   }
   double separation=personalSpace(q,heading).gap(expected);
   if(separation<.12&&separation<prior-1.e-6){
    v.limit(travel,SeoulPilot::Sensors::Vehicle,pace);break;
   }
   if((q-here()).SizeSquared()>d.SizeSquared()+30.)break;
   prior=separation;
  }
 }
 if(!fixedDuringCrawl(coachSlot))allowCoachSpace(result,dir);
 if(service>=0&&!fixedDuringCrawl(coachSlot)&&FMath::Abs(busZ-lastZ)<2.7){
  double pace=trip.velocity*FMath::Max(0.,busU|dir);
  if((dir|busU)>.76)for(double u:{-4.,-2.,0.,2.,4.})assess(busP+busU*u,busZ,5.2,2.36,pace,SeoulPilot::Sensors::Coach);
  if((busP-here()).SizeSquared()<45.*45.)for(double d=.18;d<37.;d+=.4){
   P q=here()+dir*d,u=dir;
   if(d>1.5&&routing()&&pilotMode==PilotMode::Route){
    q=pt(gps.at(gpsS+d).p);u=pt(gps.heading(gpsS+d));
   }
   if(busCarContact(q,u,.15)&&(busP-q).SizeSquared()<(busP-here()).SizeSquared()){
    v.limit(d,SeoulPilot::Sensors::Coach,pace);break;
   }
  }
 }
 for(auto* group:{&commuters,&walkers})for(const auto& w:*group)if(w.live){
  ++result.people;
  P delta=w.p-here();
  if(delta.SizeSquared()>62.*62.)continue;
  // Use the same lateral clearance at a waiting curb as the swept bumper.
  if(delta.SizeSquared()>10.*10.&&routing()&&pilotMode==PilotMode::Route){
   auto pathNear=gps.nearest(xy(w.p),gpsS,gpsS+64.);
   if(pathNear.id<0||pathNear.score>1.54*1.54)continue;
  }
  double level=terrain(w.p);
  assess(w.p,level,2.95,1.35,0.,SeoulPilot::Sensors::Person);
  // The bumper sweeps a wider arc than the line of sight while turning.
  // Look one braking distance along that arc and allow for a pedestrian
  // approaching it. Use only a short forecast before observing again.
  if(car.speed<.55||delta.SizeSquared()>21.*21.||FMath::Abs(lastZ-level)>2.65||
     pilotMode!=PilotMode::Route||!routing()||(delta|dir)<-.1)continue;
  double horizon=FMath::Min(18.,2.1+car.speed*.22+car.speed*car.speed/10.);
  if(delta.SizeSquared()>FMath::Square(horizon+4.35))continue;
  for(double d=.22;d<horizon;d+=.49){
   double blend=FMath::Clamp((d-1.)/4.5,0.,1.);
   P q=FMath::Lerp(here()+dir*d,pt(gps.at(gpsS+d).p),blend);
   P forward=FMath::Lerp(dir,pt(gps.heading(gpsS+d)),blend).GetSafeNormal();
   P point=w.p+w.u*(w.velocity*FMath::Min(.86,d/FMath::Max(1.,car.speed)));
   P r=point-q;
   if(FMath::Abs(forward|r)<2.82&&FMath::Abs(cross(forward,r))<1.32){
    v.limit(d,SeoulPilot::Sensors::Person);break;
   }
  }
 }
 return result;
}
// A pedestrian on a corner sometimes appears between the straight-ahead
// ray and the planned bend. Integrate the actual front wheel response
// through this control interval and a full brake manoeuvre. Keep the
// game collider as an independent last check.
bool approachingWalker(Hongdae::Input keys,double dt)const{
 if(keys.brake)return false;
 const double reach=5.2+car.speed*(.32+car.speed/16.);
 const double reach2=reach*reach;
 auto future=car;
 bool predicted=false;
 for(auto* group:{&commuters,&walkers})for(const auto& w:*group)if(w.live){
  if((w.p-here()).SizeSquared()>reach2||FMath::Abs(lastZ-terrain(w.p))>2.6)continue;
  if(!predicted){CityFleet::tune(personal.model,future,keys);predicted=true;}
  auto trial=future;
  double time=0.;
  for(int k=0;k<34;k++){
   double interval=k==0?FMath::Clamp(dt,.018,.15):.055;
   auto action=k?Hongdae::Input{0.,keys.turn,true}:keys;
   trial.Step(interval,action,[](double,double){return true;});
   time+=interval;
   P heading(cos(trial.heading),sin(trial.heading)),next(trial.x,trial.y);
   // People move after the player's integration in this step. Check
   // the occupied position even when a person is walking away, and
   // include the very first pulse of throttle from standstill.
   // A person about to leave our lane can pause at any point. Keep
   // their current position occupied for the complete braking arc.
   {
    P occupied=w.p-next;
    double along=occupied|heading;
    if(FMath::Abs(along)<2.85&&FMath::Abs(cross(heading,occupied))<1.41&&
       occupied.SizeSquared()<(w.p-here()).SizeSquared())return true;
   }
   P point=w.p+w.u*(w.velocity*FMath::Min(.86,time));
   P d=point-next;
   if((d|heading)>-.04&&(d|heading)<2.94&&FMath::Abs(cross(heading,d))<1.37)return true;
   if(trial.speed<.05)break;
  }
 }
 return false;
}
// Steering can pull the front or rear corner toward a car beside us,
 // even when its centre is behind our forward sensor. Forecast that
 // short arc and brake before committing to a narrowing gap.
 bool closingSide(Hongdae::Input keys,double dt)const{
  if(keys.brake)return false;
  auto pose=personalSpace(here(),P(cos(car.heading),sin(car.heading)));
  // At a merge, allow one sensing frame plus braking distance.
  // Straight-line extrapolation alone misses a car turning across the nose.
  double horizon=FMath::Clamp(.23+FMath::Max(0.,car.speed)/17.,.4,1.);
  double span=5.65+FMath::Max(0.,car.speed)*(horizon+.06);
  const Motor* nearCars[driverSlot];int count=0;
  for(const auto& other:traffic)if(other.live&&SeoulFlow::sameSurface(lastZ-.137,other.z)&&
     (other.point-here()).SizeSquared()<span*span&&count<driverSlot){
   nearCars[count++]=&other;
  }
  // A coach can be beside the rear door when the front starts to
  // turn. Its centre need not be ahead of the transverse sensor.
  const bool nearbyCoach=service>=0&&FMath::Abs(lastZ-busZ)<2.7&&
    (busP-here()).SizeSquared()<(span+5.)*(span+5.);
  if(!count&&!nearbyCoach)return false;
  auto future=car;
  CityFleet::tune(personal.model,future,keys);
  double intervalS=FMath::Clamp(dt,.04,.09),elapsed=0.;
  for(int n=0;n<25&&elapsed<horizon;n++){
   future.Step(intervalS,keys,[](double,double){return true;});elapsed+=intervalS;
   auto predicted=personalSpace(P(future.x,future.y),P(cos(future.heading),sin(future.heading)));
   if(nearbyCoach){
    SeoulFlow::Body obstacle{xy(busP),xy(busU),5.38,1.33};
    double priorGap=pose.gap(obstacle);
    if(predicted.gap(obstacle)<FMath::Min(.12,priorGap-.0001))return true;
    if(trip.velocity>.05){
     double nextDistance=trip.along+trip.velocity*elapsed;
     obstacle.p=xy(lines[service].at(nextDistance));
     obstacle.u=xy(lines[service].axis(nextDistance));
     if(predicted.gap(obstacle)<FMath::Min(.12,priorGap-.0001))return true;
    }
   }
   for(int i=0;i<count;i++){
    const auto& other=*nearCars[i];
    auto obstacle=footprint(other);
    double initialGap=pose.gap(obstacle);
    // In both play and fleet runs the driver steps before the motors.
    // Keep their current footprints for this entire tick, including a
    // non-braking car already turning through an adjacent lane.
    double rolling=FMath::Max(0.,elapsed-intervalS);
    if(n==0&&predicted.gap(obstacle)<FMath::Min(.14,initialGap-.0001))return true;
    obstacle.p=obstacle.p+obstacle.u*(other.speed*rolling);
    double space=predicted.gap(obstacle);
    if(space<.076&&space<initialGap-.0001)return true;
    if(car.speed>3.8&&other.speed>.15&&other.path.track.size()>1){
     double at=other.along+other.speed*rolling;
     auto match=other.path.at(at);
     if(!SeoulFlow::sameSurface(lastZ-.137,match.z))continue;
     obstacle.p=match.p;obstacle.u=other.path.heading(at);
     double closing=FMath::Abs(predicted.u.det(obstacle.u));
     double margin=.16+.29*closing;
     if(predicted.gap(obstacle)<FMath::Min(margin,initialGap-.0001))return true;
    }
   }
  }
  return false;
 }
void pilotControlTick(double dt,Hongdae::Input& keys){
 if(pilotMode==PilotMode::Human)return;
 if(!pilotAvailable()||keys.drive||keys.turn||keys.brake){pilotRelease(TEXT("manual"),false);return;}
 if(pilotMode==PilotMode::Pedals&&pilotWallAt>=pilotUntil)pilotRelease(TEXT("pulse_complete"),true);
 if(pilotMode==PilotMode::Route){
  if(!routing())pilotRelease(TEXT("route_lost"),true);
  else{
   testCrawl();
   auto env=pilotSense(&driverStripe);
   keys=pilotControl.command(car,gps,env.sensors,dt,pilotCrawl.offset(gpsS));
   gpsS=pilotControl.s;
   if(approachingWalker(keys,dt)){
    env.sensors.limit(0.,SeoulPilot::Sensors::Person);
    keys.brake=true;keys.drive=0.;pilotControl.target=0.;
   }
   if(closingSide(keys,dt)){
    env.sensors.limit(0.,SeoulPilot::Sensors::Vehicle);
    keys.brake=true;keys.drive=0.;pilotControl.target=0.;
   }
   if(pilotControl.offPath||!routeLevel(gps.at(gpsS),here(),lastZ))pilotRelease(TEXT("off_path"),true);
   else if(pilotControl.arrived)pilotRelease(TEXT("arrived"),true);
   else{
    bool stopped=car.speed<.12&&env.sensors.gap<4.;
    if(stopped&&!pilotStoppedBefore){
     if(env.sensors.cause==SeoulPilot::Sensors::Signal)++pilotTrafficStops;
     else ++pilotQueueStops;
    }
    pilotStoppedBefore=stopped;
    if(!stopped)setPilotStatus(TEXT("driving"));
    else if(env.sensors.cause==SeoulPilot::Sensors::Signal)setPilotStatus(TEXT("signal"));
    else setPilotStatus(TEXT("yielding"),true);
    pilotStuck=(car.speed<.12&&pilotControl.target>.8)?pilotStuck+dt:0.;
    if(pilotStuck>6.0){
     if(pilotCommute)UE_LOG(LogTemp,Display,TEXT("PILOT_STUCK contact=%s busAlong=%.2f busSide=%.2f"),
       lastDriveBlock,(here()-busP)|busU,cross(busU,here()-busP));
     pilotRelease(TEXT("blocked"),true);
    }
   }
  }
 }
 if(pilotMode==PilotMode::Pedals){
  auto env=pilotSense();
  keys=pilotPedals;
  double limit=FMath::Min(14.4,roadLimit>0?roadLimit/3.6:8.3);
  bool reverse=keys.drive<0.;
  double v=FMath::Abs(car.speed);
  double braking=v*v/12.+v*.2+.72;
  bool danger=!reverse&&env.sensors.gap<=braking;
  if(reverse){
   P back(-cos(car.heading),-sin(car.heading));
   auto near=[&](P p,double margin){P d=p-here();return (back|d)>0.&&(back|d)<braking+margin&&FMath::Abs(cross(d,back))<2.2;};
   for(const auto& m:traffic)if(m.live&&SeoulFlow::sameSurface(m.z,lastZ-.137)&&near(m.point,4.8))danger=true;
   for(auto* group:{&commuters,&walkers})for(const auto& w:*group)if(w.live&&near(w.p,3.1))danger=true;
   if(service>=0&&near(busP,8.6))danger=true;
   limit=FMath::Min(limit,2.8);
  }
  if(danger)pilotRelease(TEXT("obstacle"),true);
  else if(v+4.7*FMath::Min(.15,dt)>=limit&&car.speed*keys.drive>0.)keys.drive=0.;
  if(v>limit)keys.brake=true;
 }
 if(pilotMode==PilotMode::Hold)keys={0.,0.,true};
}
using PilotObject=TSharedPtr<FJsonObject>;
static TSharedPtr<FJsonValue> pilotPoint(P p,double h,double speed){
 auto o=MakeShared<FJsonObject>();
 o->SetNumberField(TEXT("east_m"),p.X);o->SetNumberField(TEXT("south_m"),p.Y);
 o->SetNumberField(TEXT("z_m"),h);o->SetNumberField(TEXT("speed_mps"),speed);
 return MakeShared<FJsonValueObject>(o);
}
PilotObject pilotState(bool detail)const{
 auto o=MakeShared<FJsonObject>();
 o->SetStringField(TEXT("status"),pilotStatus);
 o->SetStringField(TEXT("control"),pilotMode==PilotMode::Human?TEXT("human"):pilotMode==PilotMode::Route?TEXT("route"):
    pilotMode==PilotMode::Pedals?TEXT("pulse"):TEXT("brake"));
 o->SetBoolField(TEXT("available"),pilotAvailable());
 o->SetNumberField(TEXT("origin_index"),pilotOrigin);o->SetNumberField(TEXT("goal_index"),pilotGoal);
 o->SetNumberField(TEXT("lat"),37.574-car.y/111320.);
 o->SetNumberField(TEXT("lon"),126.977+car.x/(111320.*cos(37.574*PI/180.)));
 o->SetNumberField(TEXT("east_m"),car.x);o->SetNumberField(TEXT("south_m"),car.y);o->SetNumberField(TEXT("z_m"),lastZ);
 o->SetStringField(TEXT("district"),current>=0?stops[current].name:TEXT(""));
 o->SetNumberField(TEXT("bearing_deg"),FMath::Fmod(450.+FMath::Fmod(car.heading*180./PI,360.),360.));
 o->SetNumberField(TEXT("kmh"),car.speed*3.6);o->SetNumberField(TEXT("limit_kmh"),roadLimit);
 o->SetBoolField(TEXT("braking"),driverBrake);o->SetNumberField(TEXT("distance_m"),pilotControl.metres);
 o->SetNumberField(TEXT("route_m"),gps.length());o->SetNumberField(TEXT("progress_m"),gpsS);
 o->SetNumberField(TEXT("remaining_m"),FMath::Max(0.,gps.length()-gpsS));
 o->SetNumberField(TEXT("cross_track_m"),pilotControl.errorM);
 o->SetNumberField(TEXT("elapsed_s"),pilotControl.duration);
 o->SetNumberField(TEXT("signal_stops"),pilotTrafficStops);o->SetNumberField(TEXT("yield_stops"),pilotQueueStops);
 if(routing()){
  auto tip=gps.track.back();o->SetNumberField(TEXT("gate_gap_m"),(here()-pt(tip.p)).Size());
  auto cue=std::lower_bound(gps.cues.begin(),gps.cues.end(),gpsS,[](auto& a,double b){return a.s<b;});
  if(cue!=gps.cues.end()){
   o->SetNumberField(TEXT("turn_in_m"),cue->s-gpsS);o->SetNumberField(TEXT("turn_deg_clockwise"),cue->angle*180./PI);
  }
 }
 if(!routing()&&pilotStatus==TEXT("arrived"))o->SetNumberField(TEXT("gate_gap_m"),(here()-pilotTarget).Size());
 auto e=fix().id;
 if(e>=0){
  auto& road=network.links[e];o->SetNumberField(TEXT("edge"),e);o->SetNumberField(TEXT("osm_way"),double(road.way));
  o->SetNumberField(TEXT("width_m"),road.width);o->SetNumberField(TEXT("lanes"),road.lanes);
  o->SetNumberField(TEXT("flags"),road.flags);o->SetBoolField(TEXT("public_route"),pilotRules.accepts(network,e));
 }
 auto env=pilotSense();
 o->SetNumberField(TEXT("vehicles"),env.cars);o->SetNumberField(TEXT("pedestrians"),env.people);
 if(env.signal>=0){
  o->SetNumberField(TEXT("signal_group"),env.signal);o->SetNumberField(TEXT("signal_m"),env.distance);
  o->SetStringField(TEXT("light"),env.lamp==0?TEXT("red"):env.lamp==1?TEXT("amber"):TEXT("green"));
  o->SetStringField(TEXT("line_source"),env.stopMark>=0?TEXT("Seoul OA-15537"):
                    network.crossingEstimate(env.stopMark)?TEXT("estimated from crossing"):
                    env.stopMark<-1?TEXT("estimated from lane ends"):TEXT("estimated setback"));
  if(network.crossingEstimate(env.stopMark))
   o->SetNumberField(TEXT("crossing_record"),network.firstCrossbar-env.stopMark);
  if(env.stopMark>=0)o->SetNumberField(TEXT("a058_row"),env.stopMark);
  o->SetStringField(TEXT("phase_source"),env.measured?TEXT("field"):TEXT("simulated"));
 }
 if(env.sensors.gap<150.){
  const TCHAR* namesOfCauses[]={TEXT("clear"),TEXT("signal"),TEXT("vehicle"),TEXT("pedestrian"),TEXT("bus"),TEXT("obstacle")};
  o->SetStringField(TEXT("yield_to"),namesOfCauses[int(env.sensors.cause)]);
  o->SetNumberField(TEXT("clearance_m"),env.sensors.gap);
 }
 if(dateIndex>=0&&archive.IsValidIndex(dateIndex)){
  auto& sky=archive[dateIndex];
  o->SetNumberField(TEXT("weather_hour"),dateIndex);o->SetNumberField(TEXT("temperature_c"),sky.temperature);
  o->SetNumberField(TEXT("rain_mm"),sky.rain);o->SetNumberField(TEXT("wind_mps"),sky.speed);
 }
 if(detail){
  TArray<TSharedPtr<FJsonValue>> cars,persons,geometry,nearby;
  for(const auto& m:traffic)if(m.live&&(m.point-here()).Size()<90.)cars.Add(pilotPoint(m.point,m.z,m.speed));
  if(service>=0)cars.Add(pilotPoint(busP,busZ,trip.velocity));
  for(auto* group:{&commuters,&walkers})for(auto& w:*group)if(w.live&&(w.p-here()).Size()<60.)persons.Add(pilotPoint(w.p,terrain(w.p),w.velocity));
  if(routing())for(double s=gpsS;s<gpsS+92.&&s<gps.length();s+=3.){
   auto p=gps.at(s);geometry.Add(pilotPoint(pt(p.p),p.z,network.links[p.id].speed));
  }
  network.around(xy(here()),32.,[&](int k){
   auto& arc=network.links[k];auto a=network.nodes[arc.a].p,b=network.nodes[arc.b].p;
   if((a-xy(here())).length()>32.||nearby.Num()>=80)return;
   auto segment=MakeShared<FJsonObject>();
   segment->SetNumberField(TEXT("edge"),k);segment->SetNumberField(TEXT("osm_way"),double(arc.way));
   segment->SetNumberField(TEXT("x"),a.x);segment->SetNumberField(TEXT("y"),a.y);
   segment->SetNumberField(TEXT("end_x"),b.x);segment->SetNumberField(TEXT("end_y"),b.y);
   segment->SetNumberField(TEXT("width_m"),arc.width);segment->SetNumberField(TEXT("flags"),arc.flags);
   segment->SetBoolField(TEXT("public_route"),pilotRules.accepts(network,k));
   nearby.Add(MakeShared<FJsonValueObject>(segment));
  });
  o->SetArrayField(TEXT("nearby_vehicles"),cars);o->SetArrayField(TEXT("nearby_pedestrians"),persons);
  o->SetArrayField(TEXT("planned_lane"),geometry);o->SetArrayField(TEXT("roads"),nearby);
 }
 return o;
}
void pilotInbox(APlayerController* pc){
 if(pilotDir.IsEmpty())return;
 pilotWallAt=FPlatformTime::Seconds();
 auto& io=IFileManager::Get();
 if(pilotWallAt>=pilotCheckAt){
  pilotCheckAt=pilotWallAt+.025;
  FString lease;
  auto leaseFile=pilotDir/TEXT("lease");
  if(io.FileSize(*leaseFile)==32&&FFileHelper::LoadFileToString(lease,*leaseFile)&&pilotKey(lease)&&lease!=pilotLeaseText){
   pilotHeartbeat=pilotWallAt;pilotLeaseText=lease;
  }
  if((pilotMode==PilotMode::Route||pilotMode==PilotMode::Pedals)&&pilotWallAt-pilotHeartbeat>3.0)
   pilotRelease(TEXT("lease_expired"),true);
  auto in=pilotDir/TEXT("request.json");
  int64 size=io.FileSize(*in);
  if(size>=0){
   FString json;
   bool readOk=size<=2048&&FFileHelper::LoadFileToString(json,*in);
   io.Delete(*in,false,true,true);
   PilotObject command;
   FString op,tag;
   if(readOk&&FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(json),command)&&command.IsValid()&&
      command->TryGetStringField(TEXT("id"),tag)&&pilotKey(tag)&&command->TryGetStringField(TEXT("op"),op)){
    bool ok=true,exitGame=false;
    auto param=[&](const TCHAR* key,double lo,double hi,double& value){
     return command->TryGetNumberField(key,value)&&FMath::IsFinite(value)&&value>=lo&&value<=hi;
    };
    const bool currentLease=!pilotLeaseText.IsEmpty()&&pilotWallAt-pilotHeartbeat<2.;
    if(op==TEXT("drive")||op==TEXT("plan")){
     double index=0.;
     ok=currentLease&&param(TEXT("destination"),0.,double(pilotCatalog.points.size()-1),index)&&
        index==double(int(index))&&pilotRoute(int(index),op==TEXT("drive"));
    }else if(op==TEXT("stop"))pilotRelease(TEXT("stopped"),true);
    else if(op==TEXT("handover"))pilotRelease(TEXT("manual"),false);
    else if(op==TEXT("pulse")){
     double accelerator=0.,turn=0.,seconds=0.;bool brake=false;
     ok=currentLease&&pilotAvailable()&&param(TEXT("drive"),-1.,1.,accelerator)&&param(TEXT("turn"),-1.,1.,turn)&&
        param(TEXT("seconds"),.04,2.,seconds)&&command->TryGetBoolField(TEXT("brake"),brake);
     if(ok){
      pilotMode=PilotMode::Pedals;setPilotStatus(TEXT("pulse"));pilotUntil=pilotWallAt+seconds;
      pilotPedals={brake?0.:accelerator,turn,brake};
     }
    }else if(op==TEXT("look")){
     double yaw=0.,pitch=0.,seconds=0.;
     ok=param(TEXT("yaw"),-180.,180.,yaw)&&param(TEXT("pitch"),-35.,65.,pitch)&&param(TEXT("seconds"),.1,10.,seconds);
     if(ok){pilotViewUntil=pilotWallAt+seconds;pilotYaw=yaw*PI/180.;pilotPitch=pitch*PI/180.;}
    }else if(op==TEXT("camera")){
     ok=!FScreenshotRequest::IsScreenshotRequested()&&FApp::CanEverRender();
     if(ok)FScreenshotRequest::RequestScreenshot(pilotDir/(tag+TEXT(".png")),true,false);
    }else if(op==TEXT("quit")){pilotRelease(TEXT("closing"),true);exitGame=true;}
    else ok=op==TEXT("observe")||op==TEXT("state");
    auto reply=pilotState(op==TEXT("observe"));
    reply->SetBoolField(TEXT("ok"),ok);reply->SetStringField(TEXT("id"),tag);
    if(!ok)reply->SetStringField(TEXT("error"),TEXT("Unavailable, unsafe, invalid arguments or no connected public route"));
    FString response;
    auto writer=TJsonWriterFactory<TCHAR,TCondensedJsonPrintPolicy<TCHAR>>::Create(&response);
    auto name=pilotDir/(tag+TEXT(".json"));
    if(FJsonSerializer::Serialize(reply.ToSharedRef(),writer)&&
       FFileHelper::SaveStringToFile(response,*(name+TEXT(".tmp")),FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM))
      io.Move(*name,*(name+TEXT(".tmp")),true,false,false,true);
    if(exitGame)FPlatformMisc::RequestExit(false);
   }
  }
 }
 if(pilotMode!=PilotMode::Human){
  for(auto key:{EKeys::W,EKeys::A,EKeys::S,EKeys::D,EKeys::Up,EKeys::Down,EKeys::Left,EKeys::Right,EKeys::SpaceBar,EKeys::Escape,EKeys::E,EKeys::Tab,EKeys::M,
                EKeys::F7,EKeys::One,EKeys::Two,EKeys::Three,EKeys::Four,EKeys::Five,EKeys::Six,EKeys::Seven}){
   if(pc->IsInputKeyDown(key)||pc->WasInputKeyJustPressed(key)){pilotRelease(TEXT("manual"),false);break;}
  }
  if(!pilotAvailable())pilotRelease(TEXT("manual"),false);
 }
}
// Opt-in, accelerated development test. Advance traffic, crossings, pedestrians,
// streamed detail and the ordinary player input callback on each fixed step.
// Headless multi-trip test. Start each journey with an empty queue at the selected
// point. Reuse static tiles. Keep moving vehicles, lights, buses and walkers active.
bool pilotCommute=false,pilotFleet=false,summaryOnly=false;
int32 demoGoal=1,demoStart=0,fleetCursor=0;
double demoWaiting=0.,demoNotice=0.;
// Allow a full second cycle for a queue that starts behind the light.
constexpr static double queueTimeout=225.;
struct DriveChecks{
 double peakWait=0.,nextRoad=0.,peakSpeed=0.;
 int bumpers=0,vehicle=0,walker=0,stopLine=0,redLine=0,deck=0,serviceSeen=0;
 size_t nextStop=0;
};
DriveChecks checks;
void assessTravel(){
 checks.peakWait=FMath::Max(checks.peakWait,demoWaiting);
 checks.peakSpeed=FMath::Max(checks.peakSpeed,car.speed);
 if(service>=0)checks.serviceSeen=1;
 if(FCString::Strcmp(lastDriveBlock,TEXT("none"))){
  UE_LOG(LogTemp,Display,TEXT("PILOT_GUARD index=%d reason=%s edge=%d speed=%.2f at=%.3f,%.3f t=%.2f"),
         demoStart,lastDriveBlock,pilotControl.edge,car.speed,car.x,car.y,pilotControl.duration);
  if(measureCosts){
   P axis(cos(car.heading),sin(car.heading));
   for(auto* peopleGroup:{&commuters,&walkers})for(const auto& w:*peopleGroup)if(w.live&&(w.p-here()).SizeSquared()<16.){
    UE_LOG(LogTemp,Display,TEXT("PILOT_GUARD_WALK at=%.2f,%.2f d=%.2f side=%.2f speed=%.2f u=%.2f,%.2f"),
      w.p.X,w.p.Y,axis|(w.p-here()),cross(axis,w.p-here()),w.velocity,w.u.X,w.u.Y);
   }
  }
  if(!FCString::Strcmp(lastDriveBlock,TEXT("motor")))checks.vehicle++;
  else if(!FCString::Strcmp(lastDriveBlock,TEXT("walker")))checks.walker++;
  else if(!FCString::Strcmp(lastDriveBlock,TEXT("surface"))&&busCarContact(here(),P(cos(car.heading),sin(car.heading)),.16))checks.vehicle++;
  else checks.bumpers++;
 }
 commitApproach();
 // Observe the leading bumper at this step, before advancing the lamps.
 // A subsequent red during the time the rest of the car clears is not entry.
 double frontS=pilotControl.s;
 if(checks.nextStop<gps.stops.size()&&gps.stops[checks.nextStop].s<frontS+8.){
  frontS=leadingStation(frontS);
 }
 while(checks.nextStop<gps.stops.size()&&gps.stops[checks.nextStop].s<=frontS){
  const auto& line=gps.stops[checks.nextStop++];
  ++checks.stopLine;
  if(observedLight(line.group,line.phase)==SeoulRoads::Lamp::Red){
   ++checks.redLine;
   UE_LOG(LogTemp,Display,TEXT("PILOT_RED index=%d edge=%d signal=%d phase=%d s=%.1f t=%.2f speed=%.2f"),
      demoStart,pilotControl.edge,line.group,line.phase,line.s,pilotControl.duration,car.speed);
  }
 }
 if(checks.nextRoad<=pilotControl.s){
  checks.nextRoad=pilotControl.s+4.;
  if(pilotControl.edge>=0&&(network.links[pilotControl.edge].flags&SeoulRoads::Network::gradedFlag))++checks.deck;
 }
}
bool demoList(){
 FString parts;
 if(!FParse::Value(FCommandLine::Get(),TEXT("PilotCases="),parts)){pilotCases.Add(demoStart);return true;}
 if(!pilotFleet)return false;
 // The driving controller and repeated-origin reset work for any valid goal.
 // Keep the existing fleet check default and explicitly select alternate goals.
 if(demoGoal!=1&&(!FParse::Param(FCommandLine::Get(),TEXT("VisitorCases"))||
     demoGoal<0||demoGoal>=int(pilotCatalog.points.size())))return false;
 TArray<FString> args;parts.ParseIntoArray(args,TEXT("+"),false);
 if(args.IsEmpty()||args.Num()>int(pilotCatalog.points.size()))return false;
 for(const auto& entry:args){
  int j=FCString::Atoi(*entry);
  if(FString::FromInt(j)!=entry||j<0||j>=int(pilotCatalog.points.size())||(!pilotCases.IsEmpty()&&j<=pilotCases.Last()))return false;
  pilotCases.Add(j);
 }
 return true;
}
void demoReset(){
 coachPassing=-1;
 for(auto& m:traffic)m.retire();
 retireBus();resetZebras();resetPeople();searchTime=0.;signalClock=0.;queueCourtesyUntil=-1.;
 refill=0.;generation=0;reservationIn=coachWaiting=driverWaiting=0.;pulseRefresh=0.;animationTime=0.;
 for(auto& g:grants)g={};poleTimer=0.;postCentre=P(1.e8,1.e8);
 clearRoute();pilotMode=PilotMode::Human;pilotControl={};blinker={};
 pilotLoaded=P(1.e7,1.e7);demoWaiting=demoNotice=0.;
}
void pilotTrip(){
 if(stage==99)return;
 if(!stage){
  if(!pilotLoad()||(!fleetCursor&&!demoList())){
   UE_LOG(LogTemp,Error,TEXT("PILOT_TRIP_FAILED init"));stage=99;FPlatformMisc::RequestExit(false);return;
  }
  pilotClock=FPlatformTime::Seconds();checks={};
  if(pilotFleet)demoReset();
  demoStart=pilotCases[fleetCursor];pilotOrigin=demoStart;
  if(!pilotSpawn(demoStart,!pilotFleet)||!pilotRoute(demoGoal,true)){
   UE_LOG(LogTemp,Display,TEXT("PILOT_TRIP_FAILED %d"),demoStart);
   if(++fleetCursor>=pilotCases.Num()){stage=99;FPlatformMisc::RequestExit(false);}
   return;
  }
  if(pilotFleet){locate();parked=here();parkYaw=car.heading;}
  stage=1;
 }
 constexpr double dt=.075;
 for(int k=0;k<(pilotFleet?240:30);k++){
  Hongdae::Input keys;
  double mark=timingStart();
  pilotControlTick(dt,keys);timingMark(0,mark);
  P before=here();drive(dt,keys);pilotControl.metres+=(here()-before).Size();timingMark(1,mark);
  if(!(pilotFleet?pilotStream(here()):stream(here())))pilotRelease(TEXT("stream_error"),true);
  updateIn-=dt;if(updateIn<=0.)locate();
  demoWaiting=car.speed<.1?demoWaiting+dt:0.;
  assessTravel();
  timingMark(2,mark);bustle(dt);timingMark(3,mark);footfall(dt);timingMark(4,mark);
  if(!pilotFleet)camera(dt);else{parked=here();parkYaw=car.heading;}
  if(pilotControl.duration>=demoNotice||pilotStatus==TEXT("blocked")||demoWaiting>queueTimeout){
   auto env=pilotSense();
   if(!summaryOnly||!pilotFleet||measureCosts||demoWaiting>queueTimeout||pilotStatus==TEXT("blocked"))
   UE_LOG(LogTemp,Display,TEXT("PILOT_TRAVEL %.2f %s %.2f %.2f %.2f %.2f %.2f %.2f %d %d %d %d"),pilotControl.duration,*pilotStatus,car.x,car.y,
    car.speed,pilotControl.s,env.sensors.gap,env.distance,env.lamp,pilotControl.edge,env.cars,env.people);
   if((measureCosts&&demoWaiting>18.)||(!pilotFleet&&demoWaiting>1.25)||demoWaiting>queueTimeout||pilotStuck>1.){
    UE_LOG(LogTemp,Display,TEXT("PILOT_HOLD cause=%d dir=%.3f bus=%d %.2f %.2f %.2f axis=%.2f,%.2f state=%d contact=%s"),
     int(env.sensors.cause),car.heading,service,busP.X,busP.Y,trip.velocity,busU.X,busU.Y,int(trip.phase),lastDriveBlock);
    UE_LOG(LogTemp,Display,TEXT("PILOT_RIGHTOFWAY player=%d gap=%.2f bus=%d gap=%.2f wait=%.2f cross=%.2f"),
     grants[driverSlot].by,grants[driverSlot].gap,grants[coachSlot].by,grants[coachSlot].gap,coachWaiting,
     stopBeforeStripes(here(),P(cos(car.heading),sin(car.heading)),lastZ,car.speed));
    if(measureCosts){
     auto atRest=personalSpace(here(),P(cos(car.heading),sin(car.heading)));
     if(service>=0&&(busP-here()).SizeSquared()<30.*30.){
      auto body=intents[coachSlot].shape;
      UE_LOG(LogTemp,Display,TEXT("PILOT_ROOM coach gap=%.3f me=%d bus=%d limit=%.2f"),
       atRest.gap(body),int(SeoulFlow::canPass(body,intents[driverSlot],.2)),
       int(SeoulFlow::canPass(atRest,intents[coachSlot],.2)),coachLimit);
     }
     for(auto& bar:gps.stops)if(bar.s-gpsS>=-3.&&bar.s-gpsS<25.){
      UE_LOG(LogTemp,Display,TEXT("PILOT_LIGHTS id=%d phase=%d ahead=%.2f mark=%d color=%d"),
       bar.group,bar.phase,bar.s-gpsS,bar.mark,int(observedLight(bar.group,bar.phase)));
     }
     for(int motorSlot=0;motorSlot<driverSlot&&motorSlot<traffic.Num();motorSlot++){
      const auto& a=traffic[motorSlot];if(!a.live||a.stationary<4.)continue;
      int b=a.waitFor-1;
      if(a.waitFor==-5)b=driverSlot;
      else if(a.waitFor==-4||a.waitFor==-7)b=coachSlot;
      if(b<0||b>=38||!intents[b].active)continue;
      auto body=footprint(a);
      const auto& other=intents[b];
      if(b<driverSlot&&traffic[b].waitFor==motorSlot+1){
       double nearest=1.e6,back=1.e6,atRisk=0.,adjacent=0.,lead=0.;
       const P offset=a.point-traffic[b].point;
       for(int probeStep=1;probeStep<=160;probeStep++){
        auto pose=body;pose.p=a.path.at(a.along+probeStep*.055).p;pose.u=a.path.heading(a.along+probeStep*.055);
        double clearance=pose.gap(other.shape);
        if(clearance<nearest){nearest=clearance;atRisk=probeStep*.055;}
        if(probeStep<=6)back=FMath::Min(back,clearance);
        if(probeStep==1)adjacent=clearance;
        if(probeStep==20)lead=clearance;
       }
       auto stop=other;stop.end=0.;
       UE_LOG(LogTemp,Display,TEXT("PILOT_EXIT_TRACE %d %d ahead=%.2f side=%.2f next=%.4f short=%.4f step=%.4f min=%.4f at=%.2f approve=%d full=%d age=%.2f"),
        motorSlot,b,offset|a.heading,cross(a.heading,offset),adjacent,back,lead,nearest,atRisk,
        int(SeoulFlow::agreedExit(intents[motorSlot],stop)),int(clearMotorTurn(motorSlot,b)),signalClock-a.lastYield);
      }
      UE_LOG(LogTemp,Display,TEXT("PILOT_SPACE_BETWEEN %d %d now=%.3f first=%d second=%d"),
       motorSlot,b,body.gap(other.shape),int(SeoulFlow::canPass(other.shape,intents[motorSlot],.2)),int(SeoulFlow::canPass(body,other,.2)));
     }
    }
    if(service>=0)
     UE_LOG(LogTemp,Display,TEXT("PILOT_COACH route=%d clearance=%.2f blocker=%d at=%.1f to=%.1f"),
      lines[service].route,coachLimit,coachBlock,trip.along,trip.target());
    if(measureCosts&&service>=0&&coachBlock>=0&&coachBlock<driverSlot&&coachBlock<traffic.Num()&&coachWaiting>3.){
     const auto& waitingMotor=traffic[coachBlock];
     const auto& coachIntent=intents[coachSlot];const auto& motorIntent=intents[coachBlock];
     if(waitingMotor.live&&coachIntent.active&&motorIntent.active){
      double pull=-1.;
      for(int sample=1;sample<=40;sample++){
       double past=waitingMotor.along-.2*sample;
       if(past<0.)break;
       SeoulFlow::Body body{waitingMotor.path.at(past).p,waitingMotor.path.heading(past)};
       if(SeoulFlow::canPass(body,coachIntent,.21)){pull=waitingMotor.along-past;break;}
      }
      UE_LOG(LogTemp,Display,TEXT("PILOT_COACH_GAP motor=%d bus=%.3f,%.3f tangent=%.3f,%.3f next=%.3f,%.3f sep=%.3f coachOpen=%d carOpen=%d pull=%.1f"),
       coachBlock,busP.X,busP.Y,busU.X,busU.Y,coachIntent.future[4].x,coachIntent.future[4].y,coachIntent.shape.gap(motorIntent.shape),
       int(SeoulFlow::canPass(motorIntent.shape,coachIntent,.21)),int(SeoulFlow::canPass(coachIntent.shape,motorIntent,.21)),pull);
     }
    }
    for(const auto& j:junctions)if(j.lane&&(j.lane->p-here()).Size()<(measureCosts?68.:38.)){
     const auto& lane=*j.lane;
     UE_LOG(LogTemp,Display,TEXT("PILOT_CROSS %.1f %.1f phase=%d age=%.1f empty=%d usable=%d site=%d clock=%d/%d"),
       lane.p.X,lane.p.Y,int(j.phase.phase),j.phase.elapsed,int(unoccupied(lane)),int(j.actors),lane.siteIndex,j.clock.group,j.clock.phase);
    }
    for(auto* group:{&commuters,&walkers})for(const auto& person:*group)
     if(person.live&&(person.p-here()).Size()<10.)UE_LOG(LogTemp,Display,TEXT("PILOT_WALK %.2f %.2f speed=%.2f path=%d along=%.2f span=%.2f stuck=%.1f pause=%.1f clear=%d"),person.p.X,person.p.Y,person.velocity,person.pathId,person.s,person.length,person.stuck,person.pause,int(walkSpace(person.p)));
    for(int j=0;j<traffic.Num();j++){
     const auto& motor=traffic[j];if(!motor.live||((motor.point-here()).SizeSquared()>55.*55.&&motor.stationary<6.))continue;
     auto site=motor.path.at(motor.along);
     auto ahead=motor.path.at(motor.along+.1);P at=pt(ahead.p);
     bool deck=network.links[bridgeEnds.support(network,ahead)].flags&2;
     auto obs=pilotObstacle(at,.92,deck,motor.z+.137);
     UE_LOG(LogTemp,Display,TEXT("PILOT_QUEUE %d %.2f %.2f %.2f %.2f %.2f %d %.2f %s bus=%d wait=%d idle=%.1f"),j,motor.point.X,motor.point.Y,
       motor.heading.X,motor.heading.Y,motor.speed,site.id,motor.path.length()-motor.along,obs,int(reserved(at,2.54,motor.heading)),motor.waitFor,motor.stationary);
     if(motor.waitFor==-6||motor.waitFor==-8)UE_LOG(LogTemp,Display,TEXT("PILOT_SCOUT %d checked=%.1f along=%.1f next=%d front=%d merge=%d begin=%.2f"),
       j,motor.checkedTo,motor.along,ahead.id,int(motorLaneFree(ahead,pt(motor.path.heading(motor.along+.1)))),motor.mergeSign,motor.mergeFrom);
     if(measureCosts&&(motor.waitFor==-8||motor.waitFor==-9)){
      auto hit=layerAt(at,motor.z+.137,1.12,1.);
      UE_LOG(LogTemp,Display,TEXT("PILOT_FLOOR %d %.2f %.2f at=%.2f,%.2f road=%d level=%.2f ground=%.2f"),
       j,motor.z,terrain(motor.point),at.X,at.Y,hit.strip,hit.level,terrain(at));
     }
     if(motor.stationary>2.){
      if(measureCosts&&motor.waitFor==-9){
       for(auto* group:{&commuters,&walkers})for(const auto& w:*group)if(w.live&&(w.p-motor.point).SizeSquared()<16.){
        UE_LOG(LogTemp,Display,TEXT("PILOT_YIELD_WALK %d p=%.2f,%.2f along=%.2f side=%.2f speed=%.2f kind=%d path=%d"),
          j,w.p.X,w.p.Y,motor.heading|(w.p-motor.point),cross(motor.heading,w.p-motor.point),
          w.velocity,int(group==&commuters),w.pathId);
       }
      }
      int other=motor.waitFor==-4||motor.waitFor==-7?coachSlot:motor.waitFor==-5?driverSlot:motor.waitFor-1;
      double canYield=other>=0&&other<38&&intents[other].active?courtesyGap(motor,intents[other]):0.;
      double view=0.;
      while(view<7.19&&roomBehind(motor,view+.2))view+=.2;
      if(measureCosts&&j<driverSlot){
       if(motor.stationary>5.)for(const auto& bar:motor.path.stops){
        const double gap=bar.s-motor.along;if(gap< -2.||gap>29.)continue;
        SeoulFlow::StripeHold::Limit governing;
        double walkGap=stopBeforeStripes(motor.point,motor.heading,motor.z,motor.speed,&governing);
        UE_LOG(LogTemp,Display,TEXT("PILOT_MOTOR_LIGHT %d t=%.2f id=%d phase=%d clock=%d ahead=%.2f mark=%d color=%d zebra=%.2f walk=%d/%d hold=%d"),
         j,signalClock,bar.group,bar.phase,junctionClock.forGroup(bar.group),gap,bar.mark,int(observedLight(bar.group,bar.phase)),
         walkGap,governing.clock.group,governing.clock.phase,motor.stripe.group);
       }
       auto active=personalSpace(here(),P(cos(car.heading),sin(car.heading)));
       auto obstacle=footprint(motor);
       UE_LOG(LogTemp,Display,TEXT("PILOT_CONFLICT %d physical=%.2f mine=%d theirs=%d yield=%.1f ago=%.1f active=%.1f"),
        j,active.gap(obstacle),int(SeoulFlow::canPass(obstacle,intents[driverSlot],.2)),
        int(SeoulFlow::canPass(active,intents[j],.2)),motor.yieldUntil-signalClock,signalClock-motor.lastYield,driverWaiting);
      }
      auto entrance=motor.path.at(FMath::Max(0.,motor.along-16.));
      auto exitPath=motor.path.at(motor.along+16.);
      UE_LOG(LogTemp,Display,TEXT("PILOT_MOVING %d from=%d to=%d along=%.1f back=%.1f room=%.1f direct=%.2f field=%.2f"),
        j,entrance.id,exitPath.id,motor.along,canYield,view,motor.z,site.z);
     }
     if(j<driverSlot&&motor.stationary>1.)UE_LOG(LogTemp,Display,TEXT("PILOT_YIELD %d grant=%d gap=%.2f median=%d island=%d lane=%d speedLimit=%.2f"),
       j,grants[j].by,grants[j].gap,int(busReserve(at,motor.heading)),int(islandOverlap(at,2.54,motor.heading)),int(motor.lane),vehicleCeiling(at,motor.heading,14.,site.id));
    }
   }
   if(pilotStatus==TEXT("blocked")){
    UE_LOG(LogTemp,Display,TEXT("PILOT_BLOCK %s dir=%.3f error=%.3f goal=%.2f v=%.2f limit=%d bus=%.1f"),
      lastDriveBlock,car.heading,pilotControl.errorM,pilotControl.target,car.speed,int(roadLimit),(busP-here()).Size());
    bool deck=false;double z=surface(here(),deck);
    P u(cos(car.heading),sin(car.heading));
    UE_LOG(LogTemp,Display,TEXT("PILOT_BUMPER id=%d car=%s front=%s rear=%s z=%.2f layer=%.2f deck=%d cause=%d gap=%.2f"),
     pilotControl.edge,pilotObstacle(here()+u*.06,.92,deck,z),pilotObstacle(here()+u*1.55,.85,deck,z),pilotObstacle(here()-u*1.43,.85,deck,z),
     lastZ,z,int(deck),int(env.sensors.cause),env.sensors.gap);
   }
   demoNotice+=pilotFleet?12.:4.;
  }
  if(pilotMode!=PilotMode::Route||demoWaiting>queueTimeout||pilotControl.duration>120.+gps.length()*.8){
   if(pilotMode==PilotMode::Route)pilotRelease(demoWaiting>queueTimeout?TEXT("queue_timeout"):TEXT("timeout"),true);
   UE_LOG(LogTemp,Display,TEXT("PILOT_CHECKS max_wait=%.2f speed=%.2f static_guard=%d vehicle_guard=%d walker_guard=%d bars=%d red=%d grade_samples=%d bus_seen=%d"),
     checks.peakWait,checks.peakSpeed,checks.bumpers,checks.vehicle,checks.walker,checks.stopLine,checks.redLine,checks.deck,checks.serviceSeen);
   UE_LOG(LogTemp,Display,TEXT("PILOT_TRIP_END %d %d %s drive=%.2f time=%.2f gap=%.2f signals=%d yields=%d wall=%.2f peak=%.3f planned=%.2f edge=%d x=%.3f y=%.3f"),
    demoStart,demoGoal,*pilotStatus,pilotControl.metres,pilotControl.duration,(here()-pt(gps.track.back().p)).Size(),
    pilotTrafficStops,pilotQueueStops,FPlatformTime::Seconds()-pilotClock,pilotControl.peak,gps.length(),pilotControl.edge,car.x,car.y);
   showCosts();
   if(++fleetCursor<pilotCases.Num()){stage=0;return;}
   UE_LOG(LogTemp,Display,TEXT("PILOT_FLEET_END %d"),fleetCursor);
   stage=99;FPlatformMisc::RequestExit(false);return;
  }
 }
}
