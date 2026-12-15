struct Hire {int start,end;};
inline static constexpr Hire hires[]={
 #include "MetroTaxiList.inl"
};
SeoulTaxi::Meter taxi;
Local customer;
int oldHour=-1;
int fareId=0,ownCar=0,ownColour=0,oldMood=0;
bool taxiReview=false,taxiFilm=false,offDuty=true,oldKeys=false,oldLimit=false;
bool passenger()const{return taxi.state==SeoulTaxi::Trip||taxi.state==SeoulTaxi::Leaving;}
const Leg& hireStop()const{return lines[passenger()?hires[fareId].end:hires[fareId].start];}
void taxiBoard(){
 if(offDuty){
  oldHour=dateIndex;ownCar=personal.design;ownColour=chosenPaint;oldMood=mood;oldKeys=showKeys;oldLimit=assistLimit;
  fareId=3*FMath::Clamp(current,0,24);
 }
 taxi.state=SeoulTaxi::Board;hide=false;
}
void taxiLeave(){
 taxi.state=SeoulTaxi::Free;hide=false;
 if(offDuty)return;
 clearRoute();car.speed=0;selectCar(ownCar,ownColour);customer.mesh->SetVisibility(false);
 if(oldHour>=0)setHour(oldHour);else illuminate(oldMood);showKeys=oldKeys;assistLimit=oldLimit;offDuty=true;camera(0);
}
void hirePath(){
 clearRoute();
 auto pair=hires[fareId];bool paid=passenger();
 for(int i=pair.start;i<=(paid?pair.end:pair.start);i++){
  const auto& leg=lines[i];
  double lo=i==pair.start?(paid?leg.a+5.3:5.3):leg.a;
  double hi=!paid?leg.a+5.3:leg.b+(i==pair.end?5.3:0.);
  double offset=gps.length()-lo;
  auto add=[&](P p){gps.add(xy(p),terrain(p)+.137,i);};
  add(leg.at(lo));
  for(auto& q:leg.path.track)if(q.s>lo+.03&&q.s<hi-.03)add(pt(q.p));
  add(leg.at(hi));
  for(auto st:leg.path.stops)if(st.s>=lo&&st.s<hi){st.s+=offset;gps.stops.push_back(st);}
 }
 for(double d=6.;d<gps.length()-5.;d+=2.){
  auto u=gps.heading(d-5),v=gps.heading(d+5);
  double a=atan2(u.det(v),u.dot(v));
  if(FMath::Abs(a)>.55){gps.cues.push_back({d,a});d+=15.;}
 }
 destination=paid?TEXT("DROP OFF    /    ")+hireStop().arrival:TEXT("PICKUP    /    ")+hireStop().pickup;
}
void taxiLamp(bool paid){
 auto* body=owner->CarBody.Get();
 body->SetMaterialByName(TEXT("M_BusLight"),owner->Palette[paid?Rubber:GreenLight]);
 if(paid)body->SetMaterialByName(TEXT("M_TaxiSign"),owner->Palette[Rubber]);
}
void hail(){
 auto& local=walkers[(fareId*7+taxi.completed*11)%walkers.Num()];
 if(!customer.mesh){
  customer.mesh=NewObject<UProceduralMeshComponent>(owner);
  customer.mesh->SetCanEverAffectNavigation(false);customer.mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
  customer.mesh->RegisterComponent();
 }
 customer.mesh->ClearAllMeshSections();customer.outfit=local.outfit;
 for(int i=0;i<2;i++)customer.mesh->SetMaterial(i,local.mesh->GetMaterial(i));
 customer.phase=customer.blend=0;pose(customer,true);
}
void showCustomer(){
 auto& q=customer;
 auto& l=hireStop();
 bool leaving=taxi.state==SeoulTaxi::Leaving;
 P edge=l.landing(leaving?l.b:l.a);
 P u(cos(car.heading),sin(car.heading));
 P seat=here()-u*.64+P(-u.Y,u.X)*1.04;
 P a=leaving?seat:edge,b=leaving?edge:seat;
 double alpha=taxi.state==SeoulTaxi::Pickup?0.:taxi.animation;
 q.p=FMath::Lerp(a,b,alpha);q.yaw=atan2(b.Y-a.Y,b.X-a.X);
 q.blend=alpha>0.?1.:0.;q.phase=alpha*(b-a).Size()/1.43;
 q.mesh->SetWorldLocationAndRotation(pos(q.p,terrain(q.p)+.14)*100.,FRotator(0,FMath::RadiansToDegrees(q.yaw),0));
 q.mesh->SetVisibility(true);pose(q,false);
}
bool taxiStart(){
 auto pair=hires[fareId];
 for(int i=pair.start;i<pair.end;i++)if(lines[i].next!=i+1)return false;
 auto& l=lines[pair.start];P p=l.at(5.3),u=l.axis(5.3);
 if(!jump(p,-1))return false;
 if(customer.mesh)customer.mesh->SetVisibility(false);
 taxi.begin();offDuty=false;aerial=first=cabRequested=showKeys=hide=false;notice=0;
 car.x=p.X;car.y=p.Y;car.heading=atan2(u.Y,u.X);parked=p;parkYaw=car.heading;
 bool deck=false;lastZ=terrain(p)+.137;lastZ=surface(p,deck);
 selectCar(5,0);taxiLamp(false);
 owner->CarBody->SetMaterialByName(TEXT("M_Plate20"),LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Seoul/Materials/M_Plate02.M_Plate02")));
 hail();
 illuminate(taxi.band==0?0:2);hirePath();showCustomer();camera(0);return true;
}
double fareGap()const{return (pt(gps.track.back().p)-here()).Size();}
bool taxiStop(){
 if(!routing()||!taxi.accept(fareGap(),car.speed,gps.heading(gps.length()).dot({cos(car.heading),sin(car.heading)}),gps.length()-gpsS))return false;
 car.speed=0;doorSound=0;showCustomer();return true;
}
void taxiMove(double dt,Hongdae::Input input){
 dt=FMath::Clamp(dt,0.,.15);
 if(taxi.state==SeoulTaxi::Boarding||taxi.state==SeoulTaxi::Leaving){
  taxi.step(dt,fareId);
  if(taxi.state==SeoulTaxi::Trip||taxi.state==SeoulTaxi::Receipt){
   customer.mesh->SetVisibility(false);doorSound=0;
   if(passenger()){taxiLamp(true);hirePath();}
   else {clearRoute();owner->CarBody->SetMaterialByName(TEXT("M_BusLight"),owner->Palette[BrakeLamp]);hide=false;}
  }else showCustomer();
  return;
 }
 double prev=car.speed;drive(dt,input);
 auto near=gps.nearest(xy(here()),gpsS-45.,gpsS+45.);
 bool valid=near.score<144.;
 if(valid)gpsS=near.s;
 offRoute=valid?0.:offRoute+dt;
 taxi.tick(dt,gpsS,prev,car.speed,valid);
}
void taxiWorld(double dt){
 stream(here());updateIn-=dt;if(updateIn<=0)locate();bustle(dt);footfall(dt);camera(dt);
}
void taxiInput(APlayerController* pc,double dt){
 auto hit=[pc](FKey k){return pc->WasInputKeyJustPressed(k);};
 auto down=[pc](FKey k){return pc->IsInputKeyDown(k);};
 if(hit(EKeys::Escape)){taxiLeave();return;}
 if(taxi.state==SeoulTaxi::Board||taxi.state==SeoulTaxi::Receipt){
  audio(0,false);
  if(taxi.state==SeoulTaxi::Receipt){
   if(hit(EKeys::Enter)){fareId=(fareId+1)%75;taxiBoard();}return;
  }
  if(hit(EKeys::Right)||hit(EKeys::Down))fareId=(fareId+3)%75;
  if(hit(EKeys::Left)||hit(EKeys::Up))fareId=(fareId+72)%75;
  for(int i=0;i<3;i++)if(hit(i==0?EKeys::One:i==1?EKeys::Two:EKeys::Three))fareId=3*(fareId/3)+i;
  if(hit(EKeys::J))taxi.band=(taxi.band+1)%3;
  if(hit(EKeys::Enter)&&!taxiStart())taxiLeave();
  return;
 }
 if(hit(EKeys::R)){if(!taxiStart())taxiLeave();return;}
 if(hit(EKeys::B))hide=!hide;
 blinkKeys(pc);
 if(hit(EKeys::C)&&(down(EKeys::LeftShift)||down(EKeys::RightShift)))changeLens();
 if(hit(EKeys::V)){tracking=0;first=cabRequested=!first;orbit=tilt=0;}
 if(hit(EKeys::BackSpace))wipeOnce=true;
 if(hit(EKeys::Q))assistLimit=!assistLimit;
 if(hit(EKeys::N)){muted=!muted;owner->StreetMix->SetVolumeMultiplier(muted?0.f:.8f);}
 if(hit(EKeys::E))taxiStop();
 float dx=0,dy=0;pc->GetInputMouseDelta(dx,dy);
 if(down(EKeys::LeftMouseButton)){orbit+=dx*.004;tilt=FMath::Clamp(tilt-dy*.003,-.75,1.5);}
 else{orbit*=exp(-5*dt);tilt*=exp(-5*dt);}
 Hongdae::Input input{double(down(EKeys::W))-double(down(EKeys::S)),double(down(EKeys::D))-double(down(EKeys::A)),down(EKeys::SpaceBar)};
 audio(input.drive,input.brake);taxiMove(dt,input);taxiWorld(dt);
}
#include "MetroTaxiReview.inl"
struct MapStroke{P a,b;double width;};
int taxiChartId=-1;
TArray<MapStroke> taxiStreets;
void taxiChart(P centre,double scale){
 if(taxiChartId==fareId)return;
 taxiChartId=fareId;taxiStreets.Reset();
 for(const auto& road:network.links){
  P a=(pt(network.nodes[road.a].p)-centre)*scale;
  P b=(pt(network.nodes[road.b].p)-centre)*scale;
  if(FMath::Min(a.X,b.X)>210||FMath::Max(a.X,b.X)<-210||FMath::Min(a.Y,b.Y)>115||FMath::Max(a.Y,b.Y)<-115)continue;
  double lo=0,hi=1;P v=b-a;
  auto clip=[&](double d,double h){
   if(FMath::Abs(d)<.000001)return h>=0.;
   if(d<0)lo=FMath::Max(lo,h/d);else hi=FMath::Min(hi,h/d);
   return lo<=hi;
  };
  if(clip(-v.X,210.+a.X)&&clip(v.X,210.-a.X)&&clip(-v.Y,115.+a.Y)&&clip(v.Y,115.-a.Y))
   taxiStreets.Add(MapStroke{a+v*lo,a+v*hi,FMath::Clamp(road.width*scale*.68,.8,5.)});
 }
}
