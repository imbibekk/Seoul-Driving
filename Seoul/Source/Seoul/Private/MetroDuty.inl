#include "MetroDutyCab.inl"
// Three stops per district. The timetable can also start a shorter duty.
inline static constexpr int dutyList[25]={
 #include "DutyLines.inl"
};
bool fastDuty=false;
bool dutyMode=false,dutyReview=false,dutyFilm=false,dutyBlocked=false;
SeoulDuty::Bus duty;
SeoulDuty::Control pedals;
int dutyObstacle=0;
int dutyStart=-1,dutyView=0,dutyCode=0,dutySession=0,dutyBest=0;
double dutyLimit=1.e6,dutyCap=0,dutyRest=0,dutyBlockedTime=0,dutyBell=0;
bool dutyLimiter=true;
double dutyTarget()const{return duty.stops?lines[service].b:lines[service].a;}
double dutyLeft()const{return dutyTarget()-duty.s;}
double dutySlope=0.;
void dutySync(){
 busP=pt(duty.p);busU=pt(duty.dir);busYaw=atan2(busU.Y,busU.X);
 double frontHeight=serviceFloor(lines[service],duty.s+3.022,busP+busU*3.022);
 double rearHeight=serviceFloor(lines[service],duty.s-3.046,busP-busU*3.046);
 busZ=.14+.5*(frontHeight+rearHeight);
 dutySlope=(frontHeight-rearHeight)/6.068;
 trip.velocity=duty.speed;trip.along=duty.s;trip.travel=duty.odometer;
 trip.dwell=duty.state==SeoulDuty::Closing?5.:duty.doorTime;
 trip.phase=duty.state==SeoulDuty::Approach?(duty.stops==0?SeoulBus::Inbound:SeoulBus::Running):
  duty.stops==0?SeoulBus::Pickup:SeoulBus::Drop;
 car.x=busP.X;car.y=busP.Y;car.heading=busYaw;car.speed=duty.speed;lastZ=busZ;
}
void dutyRender(double dt){
 double slope=dutySlope;
 coach->SetWorldLocationAndRotation(pos(busP,busZ)*100.,FRotator(FMath::RadiansToDegrees(atan(slope)),FMath::RadiansToDegrees(busYaw),0));
 for(int i=0;i<fixtures.Num();i++){
  int h=hinge[i];bool front=!h&&fixtures[i]->GetRelativeLocation().X>0;
  double yaw=front?FMath::RadiansToDegrees(duty.steer):87.*h*duty.opening();
  fixtures[i]->SetRelativeRotation(FRotator(h?0:-FMath::RadiansToDegrees(duty.odometer/.508),yaw,0));
 }
 if(duty.state==SeoulDuty::Complete){
  relayPassenger.mesh->SetVisibility(false);rider.mesh->SetVisibility(false);return;
 }
 // At the middle stop two different people use the doors at the same time.
 // The first passenger remains by the curb as we pull away.
 if(duty.stops<2){
  placeRider(dt);
  if(duty.stops==1&&duty.goal==3&&duty.state!=SeoulDuty::Approach){
   auto savedPhase=trip.phase;trip.phase=SeoulBus::Pickup;
   placeRider(dt,&relayPassenger);trip.phase=savedPhase;
  }else relayPassenger.mesh->SetVisibility(false);
 }else{
  if((rider.p-busP).SizeSquared()>80.*80.)rider.mesh->SetVisibility(false);
  placeRider(dt,&relayPassenger);
 }
}
void dutyCam(){
 P v(-busU.Y,busU.X);double slope=coach->GetForwardVector().Z;
 auto at=[&](double x,double y,double h){return pos(busP+busU*x+v*y,busZ+h+x*slope);};
 V eye,look;double zoom=72.;
 if(dutyView==0){
  eye=at(-13.18,-.61,4.095);look=at(3.72,.18,1.21);zoom=73.;

 }else if(dutyView==2){
  eye=at(7.85,2.11,1.74);look=at(4.24,.93,1.51);zoom=94.;
 }else if(dutyView==3){
  eye=at(-2.42,-.07,2.006);look=at(4.06,.39,1.48);zoom=87.;
 }else{
  eye=at(-3.5,.0,13.);look=at(1.55,.0,.21);zoom=68.;
 }
 owner->Eye->SetWorldLocationAndRotation(eye*100.,(look-eye).Rotation());owner->Eye->SetFieldOfView(zoom);
}
bool dutyClear(XY centre,XY dir){
 P p=pt(centre),f=pt(dir);
 auto& l=lines[service];auto fix=l.path.nearest(centre,duty.s-5.,duty.s+5.);
 dutyObstacle=1;
 if(fix.score>9.||!within(p)||dir.dot(l.path.heading(fix.s))<.57)return false;
 for(double offset:{-4.24,-2.12,0.,2.12,4.24}){
  P at=p+f*offset;
  dutyObstacle=2;if(!free(at,1.16))return false;
  dutyObstacle=3;if(hitsDock(at,1.15)){
   for(P post:cyclePosts)if((at-post).SizeSquared()<1.283*1.283){dutyObstacle=6;break;}
   return false;
  }
 }
 auto nearer=[&](P at,double halfLength,double halfWidth){
  P d=at-p,old=at-busP;
  double a=FMath::Abs(d|f),b=FMath::Abs(cross(d,f));
  if(a>=halfLength||b>=halfWidth)return false;
  return FMath::Max(a/halfLength,b/halfWidth)<FMath::Max(FMath::Abs(old|busU)/halfLength,FMath::Abs(cross(old,busU))/halfWidth);
 };
 dutyObstacle=4;
 for(auto& m:traffic)if(m.live&&(m.point-p).SizeSquared()<95.&&FMath::Abs(m.z-busZ)<2.85){
  for(double delta:{-1.32,0.,1.32})if(nearer(m.point+m.heading*delta,6.43,2.28))return false;
 }
 dutyObstacle=5;
 for(const auto* group:{&commuters,&walkers})for(auto& w:*group)if(w.live&&nearer(w.p,5.76,1.565))return false;
 return true;
}
bool dutyDoor(){
 if(!duty.door(dutyTarget()))return false;
 doorSound=0.;bellSound=0.;return true;
}
void dutyAdvance(double dt){
 auto& l=lines[service];dutyCode=0;dutyLimit=1.e6;
 auto stopDutyAt=[&](double gap,int reason){
  if(gap<dutyLimit){dutyLimit=FMath::Max(0.,gap);dutyCode=reason;}
 };
 double zebra=stopBeforeStripes(busP+busU*3.23,busU,busZ,duty.speed);
 if(zebra<46.)stopDutyAt(zebra,1);
 for(const auto& pole:l.path.stops){
  double d=pole.s-duty.s-network.coachFront(pole);
  if(d<-.05)continue;
  auto lamp=observedLight(pole.group,pole.phase);
  if(d<68.&&(lamp==SeoulRoads::Lamp::Red||(lamp==SeoulRoads::Lamp::Amber&&d>duty.speed*.9)))stopDutyAt(d,2);
  break;
 }
 for(auto& m:traffic)if(m.live&&FMath::Abs(m.z-busZ)<2.8){
  P d=m.point-busP;double ahead=d|busU;
  if(ahead>0&&ahead<40.&&FMath::Abs(cross(busU,d))<2.4&&((m.heading|busU)>.4||ahead<10.))stopDutyAt(ahead-8.48,3);
 }
 double bend=FMath::Clamp(busU|l.axis(duty.s+12.),0.,1.);
 dutyCap=FMath::Clamp(13.65-86.*(1.-bend),4.1,13.65);
 if(dutyLimiter&&dutyLeft()>-.1&&dutyLeft()<=72.)stopDutyAt(dutyLeft(),4);
 if(dutyLeft()<34.&&duty.stops>0&&dutyBell<1.){bellSound=0.;dutyBell=1.;}
 if(duty.dwell(dt)){
  dutyBell=0.;
  if(duty.state==SeoulDuty::Complete){
   ++dutySession;dutyBest=FMath::Max(dutyBest,duty.score());bellSound=0;
  }else if(duty.stops==2){
   service=l.next;auto& leg=lines[service];
   duty.s=leg.a;duty.measure(leg.path);trip.connect(leg.a,leg.b,leg.path.length()-.25);
   markLane();letterBus();focus=P(1.e7,1.e7);
  }
  dutySync();return;
 }
 dutyBlocked=false;
 duty.drive(l.path,pedals,dt,dutyLimit,dutyCap,[&](XY p,XY u){
  if(dutyClear(p,u))return true;
  dutyBlocked=true;return false;
 });
 if(dutyBlocked)dutyBlockedTime+=dt;else dutyBlockedTime=0;
 if(duty.state==SeoulDuty::Approach&&FMath::Abs(duty.speed)<.05&&dutyCode>0&&dutyCode<4)dutyRest+=dt;
 dutySync();
}
bool startDuty(int index){
 if(!lines.IsValidIndex(index)||!lines[index].passenger())return false;
 auto& leg=lines[index];
 if(!jump(leg.at(leg.a),leg.origin))return false;
 schedule=false;withBus=true;headView=false;car.walking=true;
 parked=P(1.e7,1.e7);riding=true;first=aerial=hide=false;
 setService(index);dutyMode=true;dutyView=0;dutyStart=index;
 duty.start(leg.path,FMath::Max(0.,leg.a-21.),leg.next>=0?3:2);
 dutyLimiter=true;dutyBlocked=false;dutyBlockedTime=dutyBell=dutyRest=0;pedals={};
 notice=0.;signalClock=0.;dutySync();locate();bustle(0.);footfall(0.);dutyRender(0.);camera(0);
 return true;
}
void leaveDuty(){
 int region=lines[service].origin;
 stowDutyCab();dutyMode=false;hide=false;
 if(!jump(here(),region))jump(stops[region].point,region);
 camera(0);
}
void dutyTick(double dt){
 dt=FMath::Clamp(dt,0.,.1);bustle(dt);
 stream(here());updateIn-=dt;if(updateIn<=0)locate();
 dutyRender(dt);footfall(dt);camera(dt);
}
void dutyKeys(APlayerController* pc,double dt){
 auto hit=[pc](FKey k){return pc->WasInputKeyJustPressed(k);};
 if(hit(EKeys::Tab)){leaveDuty();return;}
 if(hit(EKeys::R)){startDuty(dutyStart);return;}
 if(hit(EKeys::Enter)&&duty.state==SeoulDuty::Complete){
  int onward=lines[service].next;
  startDuty(onward>=0?onward:dutyList[(lines[service].origin+1)%25]);return;
 }
 notice-=dt;
 if(hit(EKeys::V))dutyView=(dutyView+1)%5;
 if(hit(EKeys::B))hide=!hide;
 if(hit(EKeys::J))illuminate((mood+1)%3);
 if(hit(EKeys::H))duty.assist=!duty.assist;
 if(hit(EKeys::Q))dutyLimiter=!dutyLimiter;
 if(hit(EKeys::X)&&duty.state==SeoulDuty::Approach&&FMath::Abs(duty.speed)<.018)duty.reverse=!duty.reverse;
 if(hit(EKeys::E)&&!dutyDoor())flash(duty.state==SeoulDuty::Exchange?TEXT("Wait for passengers"):TEXT("Stop in the bay first"),1.6);
 pedals={double(pc->IsInputKeyDown(EKeys::D))-double(pc->IsInputKeyDown(EKeys::A)),pc->IsInputKeyDown(EKeys::W),pc->IsInputKeyDown(EKeys::S),pc->IsInputKeyDown(EKeys::SpaceBar)};
 dutyTick(dt);audio(0.,pedals.brake);
}
