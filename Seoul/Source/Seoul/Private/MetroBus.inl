// The network is static. Stream a single physically present service near the player.
struct BusPace{float start,end;int index;};
struct Leg {
 TArray<BusPace> profiles;
 int cityRoute=-1,cityCall=-1;
 bool passenger()const{return cityRoute>=0;}
 Route path;
 double a=0,b=0;
 int route=0,seq=0,line=0,art=0,from=0,to=0,origin=0,dest=0,start=0,finish=0,next=-1;
 FString pickup,arrival,pickName,nextName;
 P at(double d)const{return pt(path.at(d).p);}
 P axis(double d)const{return pt(path.heading(d));}
 P landing(double d,double x=4.56)const{
  P u=axis(d);return at(d)+u*x+P(-u.Y,u.X)*2.39;
 }
};
TArray<Leg> lines;
// service.path stores the signed correction to terrain. Use the same
// elevation for the bus body, collision queries, riders and both axles.
double serviceFloor(const Leg& leg,double distance,P p)const{
 return terrain(p)+leg.path.at(distance).z;
}
TMap<FIntPoint,TArray<int>> busStands;
int service=-1,viewBus=0;
bool riding=false,busReview=false,busFilm=false,withBus=false;
double searchTime=0,busYaw=0,busZ=0,doorSound=9.,motorPhase=0.,bellSound=9.;
P busP=P::ZeroVector,busU=P(1,0);
UStaticMeshComponent* coach=nullptr;
UProceduralMeshComponent* readout=nullptr;
TArray<UStaticMeshComponent*> fixtures;
TArray<int> hinge;
SeoulBus::Service trip;
// Diagnostic cause of the binding constraint on service travel. Negative
// values distinguish the signal, crossing, reservation or player.
double coachLimit=0.;
int coachBlock=-1;
// A stopped bus may let a car continue out of a merge. This claim is
// bounded by the checked distance and expires at the next service.
int coachPassing=-1;
double coachResume=0.,coachPassEnd=0.;
bool passingCoach(int j)const{
 return j>=0&&j==coachPassing&&service>=0&&signalClock<coachResume&&
        j<traffic.Num()&&traffic[j].live&&traffic[j].along<coachPassEnd&&trip.velocity<.12;
}
Local rider,relayPassenger,companion;
bool extraBoarder=false;
int lineVolume=0;
int personModel(const Local& person)const{
 return people.clips[people.people[person.outfit].cycle].model;
}
void fitPassenger(Local& actor,int slot){
 auto& sample=walkers[slot];
 if(actor.outfit==sample.outfit)return;
 actor.mesh->ClearAllMeshSections();
 for(int j=0;j<2;j++)actor.mesh->SetMaterial(j,sample.mesh->GetMaterial(j));
 actor.outfit=sample.outfit;actor.phase=sample.phase;actor.live=false;actor.blend=0.;
 actor.umbrella=nullptr;actor.shadow=nullptr;
 pose(actor,true);
}
// Preserve the stop positions. Some old service paths projected a straight
// tangent beyond the final stop, even where the street turns. Corrections
// start past the doors and only when the next BIS section agrees with a road.
struct DepartureFit{
 int route=0,sequence=0,stop=0,count=0,begin=0;
 TArray<P> original,corrected;
};
bool readBusDepartures(TMap<int,DepartureFit>& fits,int legs){
 Bytes f;
 if(!f.load(TEXT("PilotCoaches.bin"))||f.i()!=0x31444342)return false;
 int rows=f.i(),prior=-1;
 if(rows<1||rows>legs)return false;
 for(int j=0;j<rows;j++){
  int id=f.i();
  if(id<=prior||id>=legs)return false;
  prior=id;
  auto& patch=fits.Add(id);
  patch.route=f.i();patch.sequence=f.i();patch.stop=f.i();
  patch.count=f.i();patch.begin=f.i();
  int link=f.i();
  if(patch.count>5000||patch.begin<1||patch.count-patch.begin<6||patch.count-patch.begin>48||
     link<0||link>=int(network.links.size()))return false;
  const auto& arc=network.links[link];
  if(arc.flags&(2|8|32|64|128)||arc.lanes!=2||arc.width<5.96||arc.width>7.6)return false;
  P start=pt(network.nodes[arc.a].p),u=pt(network.dir(link));
  double along=-2.;
  for(int i=patch.begin;i<patch.count;i++){
   P a=f.point(),b=f.point(),v=b-start;
   double s=v|u,side=cross(u,v);
   if(a.ContainsNaN()||b.ContainsNaN()||!((a-b).Size()<3.65&&s>along&&s<arc.len+.26&&
      side>1.318&&side<arc.width*.5-1.318))return false;
   patch.original.Add(a);patch.corrected.Add(b);along=s;
  }
 }
 return f.n==f.b.Num();
}
// The street curves through two stop poles. Correct only the three BIS
// legs with verified endpoints. Preserve the longitudinal coordinate of
// each sample and remap distances so controls stay at the same junction.
struct ServiceBend{
 int route,sequence,from,to,edge,sign,count;
 P pole;
 double adjustment,median;
};
bool readServiceBends(TMap<int,ServiceBend>& bends,int legs){
 Bytes f;
 if(!f.load(TEXT("PilotStops.bin"))||f.i()!=0x32504253)return false;
 int rows=f.i(),prior=-1;
 if(rows<1||rows>legs)return false;
 for(int j=0;j<rows;j++){
  int id=f.i();
  if(id<=prior||id>=legs)return false;
  prior=id;
  auto& rec=bends.Add(id);
  rec.route=f.i();rec.sequence=f.i();rec.from=f.i();rec.to=f.i();rec.edge=f.i();rec.sign=f.i();rec.count=f.i();
  rec.pole=f.point();rec.adjustment=f.f();rec.median=f.f();
  const auto* ref=network.profileFor(rec.edge);
  if(!ref||ref->approach!=rec.edge||!ref->measured()||
     (ref->reverse<0?!(rec.median< -5.8&&rec.median> -6.5&&ref->nominalLanes==2&&
       (rec.from==100000390||rec.to==100000390)):(ref->nominalLanes!=4||rec.median!=0.))||
     rec.pole.ContainsNaN()||!(FMath::Abs(rec.adjustment)<=3.)||
     (rec.sign!=1&&rec.sign!=-1)||rec.count<3||rec.count>5000)return false;
 }
 return f.n==f.b.Num();
}
bool bendService(Leg& l,const ServiceBend& rec){
 const auto* ref=network.profileFor(rec.edge);
 if(!ref||rec.route!=l.route||rec.sequence!=l.seq||rec.from!=l.from||rec.to!=l.to||
    rec.count!=int(l.path.track.size()))return false;
 const auto& arc=network.links[rec.edge];
 P a=pt(network.nodes[arc.a].p),u=pt(network.dir(rec.edge)),v(-u.Y,u.X);
 Route corrected;
 corrected.track.reserve(rec.count);
 double prior=-1.e10;
 for(const auto& sample:l.path.track){
  P point=pt(sample.p),delta=point-a;
  double s=delta|u;
  double shift=0.;
  if(ref->reverse<0){
   // Orient both the arrival and the departure along the same reserved
   // bus lane. The station is not a general-traffic stopping point.
   if(s> -44.&&s<173.&&s<prior+.1)return false;
   prior=s;
   shift=(rec.median-(delta|v))*FMath::SmoothStep(-44.,21.,s)*FMath::SmoothStep(-173.,-108.,-s);
  }else{
   if(!(s>=0.&&rec.sign*s>=prior+.1))return false;
   prior=rec.sign*s;
   double t=FMath::Clamp((ref->length+.5-s)/16.,0.,1.);
   shift=(ref->line(s,rec.sign*5.175,true)-(delta|v))*t*t*(3.-2.*t);
  }
  if(!(FMath::Abs(shift)<11.5))return false;
  corrected.add(xy(point+v*shift),0.,0);
 }
 if(corrected.track.size()!=l.path.track.size())return false;
 auto progress=[&](double distance){
  size_t i=1;
  while(i+1<l.path.track.size()&&l.path.track[i].s<distance)i++;
  double f=(distance-l.path.track[i-1].s)/(l.path.track[i].s-l.path.track[i-1].s);
  return corrected.track[i-1].s+f*(corrected.track[i].s-corrected.track[i-1].s);
 };
 for(auto stop:l.path.stops){
  double priorS=stop.s;
  stop.s=progress(priorS);
  if(!(priorS>=0.&&priorS<=l.path.length()&&
     (corrected.at(stop.s).p-l.path.at(priorS).p).length()<.002))return false;
  corrected.stops.push_back(stop);
 }
 l.a=progress(l.a)+(rec.sign>0?rec.adjustment:0.);
 l.b=progress(l.b)+(rec.sign<0?rec.adjustment:0.);
 l.path=MoveTemp(corrected);
 return l.a>0.&&l.a<l.b&&l.b<l.path.length()&&
        (l.landing(rec.sign>0?l.a:l.b)-rec.pole).Size()<(rec.median!=0.?.15:3.6);
}
#include "MetroJongno.inl"
bool setupBuses(){
 centralLegs=0;
 owner->BusLabels=LoadObject<UTexture2D>(nullptr,TEXT("/Game/Seoul/Textures/ServiceLED.ServiceLED"));
 if(!owner->BusLabels)return false;
 owner->BusLabels->SetForceMipLevelsToBeResident(36000.f);
 Bytes f;TArray<FString> rows;
 if(!f.load(TEXT("transit.bin"),true)||f.i()!=0x53425431||!FFileHelper::LoadFileToStringArray(rows,*Metro::path(TEXT("services.txt")))||f.i()!=rows.Num())return false;
 TMap<int,int> stations,numbers;
 int links=0,serviceGrades=0,checkedLegs=0;
 TMap<int,DepartureFit> fits;
 TMap<int,ServiceBend> bends;
 if(!originalRoutes&&(!readBusDepartures(fits,rows.Num())||!readServiceBends(bends,rows.Num())))return false;
 lines.Reserve(rows.Num());
 for(auto& row:rows){
  TArray<FString> fields;
  if(row.ParseIntoArray(fields,TEXT("|"),false)!=11)return false;
  auto num=[&](int k){return FCString::Atoi(*fields[k]);};
  auto& l=lines.AddDefaulted_GetRef();
  l.route=num(0);l.line=num(1);l.seq=num(2);l.from=num(3);l.to=num(4);
  l.pickup=fields[5];l.arrival=fields[6];l.pickName=fields[7];l.nextName=fields[8];l.origin=num(9);l.dest=num(10);
  l.art=numbers.FindOrAdd(l.line,numbers.Num());
  l.start=stations.FindOrAdd(l.from,stations.Num());l.finish=stations.FindOrAdd(l.to,stations.Num());
  int n=f.i(),signalsN=f.i();l.a=f.f();l.b=f.f();
  if(n<3||n>5000||signalsN<0||signalsN>256||l.a<=0||l.a>=l.b)return false;
  l.path.track.reserve(n);
  const auto* patch=fits.Find(lines.Num()-1);
  if(patch&&(patch->route!=l.route||patch->sequence!=l.seq||patch->stop!=l.to||patch->count!=n))return false;
  for(int j=0;j<n;j++){
   auto p=f.point();
   if(patch&&j>=patch->begin){
    int at=j-patch->begin;
    if((p-patch->original[at]).Size()>.005||l.path.length()<l.b+5.)return false;
    p=patch->corrected[at];
   }
   l.path.add(xy(p),0.,0);
  }
  for(int j=0;j<signalsN;j++){
   float distance=f.f();
   if(patch&&distance>=l.b+5.)return false;
   l.path.stops.push_back({distance,f.i(),f.i()});
  }
  if(l.b>l.path.length()||l.dest<0||l.dest>24||l.origin<0||l.origin>24)return false;
  int k=lines.Num()-1;
  if(const auto* fit=bends.Find(k)){
   if(patch||!bendService(l,*fit))return false;
  }
  if(!originalRoutes){
   if(samilActive&&!joinJongno(l,k))return false;
   network.matchCoachBars(l.path,l.a,l.b);
   const auto fitted=levels.fitService(l.path,l.a,l.b,[&](SeoulRoads::XY p){return terrain(pt(p));});
   serviceGrades+=int(fitted.size());
   // Hyoryeong-ro, signed route legs 461, 641 and 350. Exercise the
   // complete route including the applied service bends and stop bars.
   if(l.from==121000175&&l.to==121000174&&(l.line==461||l.line==641||l.line==350)){
    if(!fitted.empty()&&l.path.track.size()>254&&l.path.track[254].z< -1.&&
       (l.path.track[254].p-SeoulRoads::XY{1395.6,10480.}).size2()<1.)++checkedLegs;
   }
  }
  busStands.FindOrAdd(cell(l.at(l.a))).Add(k);
  if(k){
   auto& old=lines[k-1];
   if(old.route==l.route&&old.seq+1==l.seq&&old.to==l.from&&(old.at(old.b)-l.at(l.a)).Size()<.3&&(old.axis(old.b)|l.axis(l.a))>.995){old.next=k;links++;}
  }
 }
 if(f.n!=f.b.Num()||!lines.Num()||(samilActive&&centralLegs!=40))return false;
 if(!originalRoutes){
  UE_LOG(LogTemp,Display,TEXT("SERVICE_GRADES sections=%d Hyoryeong=%d"),serviceGrades,checkedLegs);
  if(checkedLegs!=3)UE_LOG(LogTemp,Warning,TEXT("Recheck bus surface on Hyoryeong-ro"));
 }
 auto fixture=[&](FString name)->UStaticMeshComponent*{
  FString ref=FString::Printf(TEXT("/Game/Seoul/Meshes/SM_%s.SM_%s"),*name,*name);
  auto* asset=LoadObject<UStaticMesh>(nullptr,*ref);
  if(!asset)return nullptr;
  auto* part=NewObject<UStaticMeshComponent>(owner);
  part->SetMobility(EComponentMobility::Movable);
  if(coach)part->SetupAttachment(coach);
  part->SetStaticMesh(asset);part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
  part->SetCanEverAffectNavigation(false);part->RegisterComponent();return part;
 };
 coach=fixture(TEXT("Bus"));if(!coach)return false;
 if(!oldFeet)shadeMotor(coach,false,true);
 int matrix=coach->GetMaterialIndex(TEXT("M_Destination")),print=coach->GetMaterialIndex(TEXT("M_BusPrint"));
 if(matrix<0||print<0)return false;
 coach->SetMaterial(matrix,owner->Palette[Rubber].Get());coach->SetMaterial(print,owner->Palette[ServiceDecal].Get());
 if(!FFileHelper::LoadFileToStringArray(rows,*(FPaths::ProjectContentDir()/TEXT("StreetData/bus.csv")))||rows.Num()!=8)return false;
 for(auto& row:rows){
  TArray<FString> fields;if(row.ParseIntoArray(fields,TEXT(","))!=5)return false;
  auto* part=fixture(fields[0]);if(!part)return false;
  part->SetRelativeLocation(V(FCString::Atod(*fields[1]),FCString::Atod(*fields[2]),FCString::Atod(*fields[3]))*100.);
  fixtures.Add(part);hinge.Add(FCString::Atoi(*fields[4]));
 }
 coach->SetVisibility(false,true);
 auto createPassenger=[&](Local& passengerActor,int slot){
 passengerActor=walkers[slot];passengerActor.umbrella=nullptr;passengerActor.shadow=nullptr;auto* model=NewObject<UProceduralMeshComponent>(owner);
 model->SetCanEverAffectNavigation(false);model->SetCollisionEnabled(ECollisionEnabled::NoCollision);
 for(int j=0;j<2;j++)model->SetMaterial(j,passengerActor.mesh->GetMaterial(j));
 model->SetVisibility(false);model->RegisterComponent();passengerActor.mesh=model;passengerActor.blend=0.;pose(passengerActor,true);
 };
 createPassenger(rider,5);createPassenger(relayPassenger,3);createPassenger(companion,13);
 auto* shade=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Seoul/Materials/M_ContactShade.M_ContactShade"));
 for(int j=0;j<16;j++){
  auto& q=awaiting[j];createPassenger(q,(j*11+9)%walkers.Num());
  q.umbrella=nullptr;q.shadow=nullptr;q.live=false;
  if(shade)contactPair(q.pair,q.mesh,shade);
  q.visible(false);
 }
 UE_LOG(LogTemp,Display,TEXT("BUS_DATA legs %d lines %d stops %d joins %d"),lines.Num(),numbers.Num(),stations.Num(),links);
 return true;
}
void letterBus(){
 if(readout){readout->DestroyComponent();readout=nullptr;}
 const Leg& l=lines[service];
 Builder b(V::ZeroVector);
 auto panel=[&](P a,P d,double z,double h,bool number){
  int i=number?l.art:l.finish;
  P start=number?P(i%42*96+1,3865+i/42*56):P(i%16*256+1,i/16*24+1);
  P span=number?P(94,54):P(254,22);
  b.face(ServiceLED,pos(a,z),pos(d,z),pos(d,z+h),pos(a,z+h),(start+P(0,span.Y))/4096.,(start+P(span.X,0))/4096.);
 };
 auto screen=[&](P a,P d,double z,double h){
  Swap(a,d);P v=d-a;panel(a,a+v*.275,z,h,true);panel(a+v*.275,d,z+h*.105,h*.79,false);
 };
 screen(P(5.294,-1.047),P(5.294,1.047),2.496,.381);
 screen(P(-5.277,1.067),P(-5.277,-1.067),2.389,.355);
 screen(P(3.885,1.279),P(2.249,1.279),2.197,.384);
 screen(P(-.66,1.26),P(-2.373,1.26),.616,.49);
 screen(P(5.329,.445),P(5.329,1.151),1.169,.163);
 panel(P(-2.63,-1.274),P(-3.38,-1.274),1.322,.411,true);
 screen(P(4.01,.788),P(4.01,-.788),2.355,.29);
 b.box(Rubber,P(4.03,0),2.346,.032,1.64,.312);
 readout=b.finish(owner,false);readout->AttachToComponent(coach,FAttachmentTransformRules::KeepRelativeTransform);
}
void retireBus(){
 coachPassing=-1;
 extraBoarder=false;companion.mesh->SetVisibility(false);service=-1;trip={};riding=false;searchTime=4.;
 coach->SetVisibility(false,true);rider.mesh->SetVisibility(false);relayPassenger.mesh->SetVisibility(false);
}
// Project both rectangles onto their four axes. A longitudinal bumper
// allowance must not consume the adjacent travel lane beside a stopped bus.
bool busCarContact(P p,P axis,double margin=0.)const{
 if(service<0)return false;
 P d=p-busP;
 if(d.SizeSquared()>121.)return false;
 const auto& body=CityFleet::chassis[personal.model];
 double co=FMath::Abs(busU|axis),si=FMath::Abs(cross(busU,axis));
 return FMath::Abs(d|busU)<5.38+body.length*co+body.width*si+margin&&
        FMath::Abs(cross(busU,d))<1.33+body.length*si+body.width*co+margin&&
        FMath::Abs(d|axis)<body.length+5.38*co+1.33*si+margin&&
        FMath::Abs(cross(axis,d))<body.width+5.38*si+1.33*co+margin;
}
bool busBlock(P p,double r)const{
 if(service<0)return false;
 P d=p-busP;return FMath::Abs(d|busU)<5.38+r&&FMath::Abs(cross(busU,d))<1.33+r;
}
void sit(P p,P facing){
 car.walking=true;car.x=p.X;car.y=p.Y;car.heading=atan2(facing.Y,facing.X);car.speed=0;
 bool deck=false;lastZ=surface(p,deck);orbit=tilt=0;aerial=first=false;
 locate();stream(p);clearRoute();
}
void stopSpeech(bool next){
 if(checking||muted||!voiceOn||service<0||!withBus||FParse::Param(FCommandLine::Get(),TEXT("NoSound")))return;
 const auto& leg=lines[service];
 FString text=next?FString::Printf(TEXT("다음 정류장은 %s 입니다."),*leg.nextName):
  FString::Printf(TEXT("%d번 버스가 도착합니다."),leg.line);
 CurbVoice(TCHAR_TO_UTF8(*text));
}
SeoulFlow::StripeHold busStripe;
void passengerExchange(const Leg& l){
 lineVolume=year25?routeCount(l.from,l.line,moment):-1;
 const auto* destinationCode=year25?statsByNode.Find(l.to):nullptr;
 const int exits=destinationCode?stopFlow(*destinationCode,moment,1):-1;
 trip.exchange={lineVolume,exits,FMath::Clamp(damp(),0.,1.)};
}
void setService(int i){
 busStripe={};
 coachPassing=-1;
 service=i;const auto& l=lines[i];trip.start(l.a,l.b,l.path.length()-.25);
 busP=l.at(trip.along);busU=l.axis(trip.along);busYaw=atan2(busU.Y,busU.X);
 busZ=serviceFloor(l,trip.along,busP)+.14;viewBus=0;doorSound=bellSound=9.;
 passengerExchange(l);
 extraBoarder=lineVolume>=28&&free(l.landing(l.a)-l.axis(l.a)*1.44,.29);
 fitPassenger(rider,(l.from+moment/24)%walkers.Num());
 if(extraBoarder){
  int slot=(l.from+moment/24+15)%walkers.Num();
  for(int attempt=0;attempt<walkers.Num()&&personModel(walkers[slot])==personModel(rider);attempt++)slot=(slot+1)%walkers.Num();
  fitPassenger(companion,slot);
 }
 companion.mesh->SetVisibility(false);
 if(withBus)markLane();
 letterBus();coach->SetVisibility(true,true);focus=P(1.e7,1.e7);
}
bool waitBus(int i){
 if(!lines.IsValidIndex(i)||!lines[i].passenger())return false;
 const auto& l=lines[i];
 P u=l.axis(l.a),v(-u.Y,u.X),entry=l.landing(l.a);
 if(!jump(entry,-1))return false;
 withBus=true;headView=true;
 P p=entry+u*1.4+v*.53;
 if(!free(p,.26))p=entry;
 sit(p,-u*.93-v*.395);setService(i);
 parked=P(1.e7,1.e7);notice=0;stopSpeech(false);
 return true;
}
bool chooseBus(int region=-1){
 TArray<int> found;
 P home=region>=0?stops[region].point:here();
 for(int i=0;i<lines.Num();i++)if(lines[i].passenger()&&(region<0||lines[i].origin==region))found.Add(i);
 found.Sort([&](int a,int b){
  auto cost=[&](int k){const auto& l=lines[k];return (l.landing(l.a)-home).Size()+(l.next<0?18.:0.);};
  double x=cost(a),y=cost(b);return x==y?a<b:x<y;
 });
 if(found.IsEmpty())return false;
 int skip=withBus&&region<0?found.IndexOfByKey(service):-1;
 return waitBus(found[(skip+1)%found.Num()]);
}
bool boardBus(){
 if(service<0||!car.walking)return false;
 if(riding){
  if(trip.phase==SeoulBus::Running||trip.phase==SeoulBus::Pickup){trip.bell=true;bellSound=0;return true;}
  if(trip.phase==SeoulBus::Drop&&trip.doors()>.97){trip.aboard=false;trip.bell=true;return true;}
  return false;
 }
 auto& l=lines[service];
 if((here()-l.landing(l.a)).Size()>5.4||!trip.board())return false;
 if(extraBoarder)trip.duration=FMath::Max(trip.duration,6.1);
 riding=true;clearRoute();aerial=false;notice=0;viewBus=0;orbit=0;bellSound=0;
 return true;
}
void placeRider(double dt,Local* otherRider=nullptr){
 auto& passengerActor=otherRider?*otherRider:rider;
 // Approach the front fare gate, move along the aisle, then step down at the centre door.
 auto& l=lines[service];
 double t=trip.dwell,x=4.56,y=2.35,yaw=-PI*.5,z=.425;
 bool moving=false;
 if(trip.phase==SeoulBus::Inbound){
  passengerActor.p=l.landing(l.a)-l.axis(l.a)*.23-P(-l.axis(l.a).Y,l.axis(l.a).X)*.43;
  auto d=l.axis(l.a);passengerActor.yaw=atan2(d.Y,d.X)-2.15;z=platformFloor(passengerActor.p,terrain(passengerActor.p)+.145);
 }else{
  if(trip.phase==SeoulBus::Pickup){
   y-=2.21*FMath::SmoothStep(.76,2.72,t);x-=1.04*FMath::SmoothStep(2.48,3.85,t);
   if(extraBoarder&&!otherRider)x-=1.36*FMath::SmoothStep(3.85,5.51,t);
   moving=t>.76&&t<(extraBoarder&&!otherRider?5.51:3.85);yaw-=PI*.5*FMath::SmoothStep(2.28,2.71,t);
  }else if(trip.phase==SeoulBus::Running){
   double away=trip.along-trip.first;
   x=(extraBoarder&&!otherRider?2.16:3.52)*(1.-FMath::SmoothStep(0.,13.,away));y=.14;yaw=PI-.5*PI*FMath::SmoothStep(9.,13.,away);moving=away<13.;
  }else{
   x=0;y=.14+2.25*FMath::SmoothStep(.83,2.8,t);yaw=PI*.5;
   moving=t>.83&&t<2.8;
   if(trip.phase==SeoulBus::Leaving)y=2.39;
  }
  P u=busU;
  if(trip.phase==SeoulBus::Leaving){passengerActor.p=l.landing(l.b,0);u=l.axis(l.b);}
  else passengerActor.p=busP+u*x+P(-u.Y,u.X)*y;
  passengerActor.yaw=atan2(u.Y,u.X)+yaw;
  z=FMath::Lerp(busZ+z+coach->GetForwardVector().Z*x,platformFloor(passengerActor.p,terrain(passengerActor.p)+.145),FMath::SmoothStep(1.09,1.69,y));
 }
 passengerActor.mesh->SetVisibility(true);passengerActor.blend=moving?.92:0;
 if(moving)passengerActor.phase+=dt*1.09;
 if(moving||passengerActor.live){pose(passengerActor,false);passengerActor.live=moving;}
 passengerActor.mesh->SetWorldLocationAndRotation(pos(passengerActor.p,z)*100.,FRotator(0,FMath::RadiansToDegrees(passengerActor.yaw),0));
}
// Dedicate the near lane to the selected service, including the departure from a shared stop.
// Cars can still cross the lane before the bus arrives. Test the swept bumper, not just the origin.
struct ReservedStrip {P centre,axis;double along;};
TMap<FIntPoint,TArray<ReservedStrip>> busLane;
FIntPoint busCell(P p)const{return FIntPoint(FMath::FloorToInt(p.X/9.),FMath::FloorToInt(p.Y/9.));}
void markLane(){
 busLane.Reset();double base=0.;
 for(int i=service;i>=0;){
  const auto& leg=lines[i];
  double a=i==service?0.:leg.a;
  double b=leg.next<0?leg.path.length():leg.b;
  for(double t=a;t<b;t+=1.6){
   P p=leg.at(t);auto bin=busCell(p);
   for(int x=-1;x<=1;x++)for(int y=-1;y<=1;y++)
    busLane.FindOrAdd(bin+FIntPoint(x,y)).Add({p,leg.axis(t),base+t-a});
  }
  base+=b-a;
  if(base>leg.b+320.||i!=service)break;
  i=leg.next;
 }
}
bool reserved(P p,double r,P dir=P::ZeroVector,bool turningAcross=false)const{
 if((!turningAcross&&busReserve(p,dir))||clearBay(p)||islandOverlap(p,r,dir))return true;
 if(service<0||!withBus)return false;
 auto* near=busLane.Find(busCell(p));if(!near)return false;
 for(auto& stripe:*near){
  double gap=stripe.along-trip.along;
  if(gap< -8.||gap>295.)continue;
  P d=p-stripe.centre;
  bool parallel=FMath::Abs(dir|stripe.axis)>.72;
  if(!dir.IsNearlyZero()&&!parallel&&gap>40.)continue;
  if(FMath::Abs(d|stripe.axis)<1.05&&FMath::Abs(cross(d,stripe.axis))<(parallel?r:3.95))return true;
 }
 return false;
}
void transitTick(double dt){
 using namespace SeoulBus;
 if(service<0){
  searchTime-=dt;
  if(checking||aerial||searchTime>0||withBus||job.live())return;
  searchTime=2.;
  double best=136.;int k=-1;
  auto c=cell(here());
  for(int x=-1;x<=1;x++)for(int y=-1;y<=1;y++)if(auto* ids=busStands.Find(c+FIntPoint(x,y)))for(int id:*ids){
   auto& l=lines[id];if(!l.passenger())continue;
   P p=l.at(l.a-23.);
   double d=(p-here()).Size();
   if(d<best&&d>54.){bool ok=true;for(auto& m:traffic)if(m.live&&(m.point-p).Size()<12.)ok=false;
    if(ok){k=id;best=d;}}
  }
  if(k<0)return;
  setService(k);
 }
 if(!riding&&(busP-here()).SizeSquared()>260.*260.){retireBus();return;}
 auto& l=lines[service];
 const double pedestrianLimit=stopBeforeStripes(busP+busU*3.23,busU,busZ,trip.velocity);
 double limit=pedestrianLimit;
 coachBlock=-2;
 auto holdCoach=[&](double gap,int reason){
  SeoulFlow::limitCoach(gap,reason,limit,coachBlock);
 };
 // Keep the owner of a contested crossing. Dropping it into a generic
 // hold made a two-vehicle wait indistinguishable from a longer queue.
 if(passingCoach(coachPassing))holdCoach(0.,coachPassing);
 else coachPassing=-1;
 int ownerSlot=grants[coachSlot].by;
 if(ownerSlot>=0)holdCoach(grants[coachSlot].gap,ownerSlot<driverSlot?ownerSlot:ownerSlot==driverSlot?-5:-3);
 const auto priorStripe=busStripe;
 busStripe={};
 for(auto& pole:l.path.stops){
  double d=pole.s-trip.along-network.coachFront(pole);
  if(d<-.05)continue;
  auto state=observedLight(pole.group,pole.phase);
  if(state==SeoulRoads::Lamp::Red||(state==SeoulRoads::Lamp::Amber&&d>trip.velocity*.9))
   holdCoach(d,-4);
  else if(auto next=priorStripe.next(pole,d,pedestrianLimit,trip.velocity);next.held()){
   busStripe=next;holdCoach(d,-2);
  }
  break;
 }
 auto yieldTo=[&](P p,double width,double length,int source=-5){
  P d=p-busP;
  if((d|busU)>0&&FMath::Abs(cross(busU,d))<width)
   holdCoach((d|busU)-length,source);
 };
 if(!riding&&FMath::Abs(lastZ-busZ)<3.)yieldTo(here(),car.walking?1.68:2.52,car.walking?6.1:8.55);
 if(!withBus&&car.walking)yieldTo(parked,2.5,8.15);
 for(auto& m:traffic)if(m.live&&FMath::Abs(m.z-busZ)<2.8){
  P delta=m.point-busP;
  if((delta|busU)>0.&&(delta|busU)<38.&&FMath::Abs(cross(busU,delta))<2.38){
   if((m.heading|busU)>.4||(delta|busU)<9.)yieldTo(m.point,2.38,8.34,int(&m-traffic.GetData()));
  }
 }
 if(busReview&&limit<.01&&trip.velocity==0.&&int(signalClock*20.)%200==0){
  UE_LOG(LogTemp,Display,TEXT("BUS_YIELD d %.3f t %.1f stripes %.2f"),trip.along,signalClock,stopBeforeStripes(busP+busU*3.23,busU,busZ,trip.velocity));
 }
 // Check the complete coach against vehicles along the start of the
 // next curve. A parallel vehicle can clear the body between two lanes.
 const SeoulFlow::Body now{xy(busP),xy(busU),5.38,1.33};
 if(!riding&&!car.walking)holdCoach(SeoulFlow::coachTurnGap(now,busZ,intents[driverSlot]),-5);
 auto clearance=[&](SeoulFlow::Body obstacle,int source=-5){
  if((obstacle.p-now.p).size2()>20.*20.)return;
  double prior=now.gap(obstacle);
  for(double s=.16;s<limit&&s<=FMath::Max(5.,trip.velocity*1.3);s+=.35){
   SeoulFlow::Body future{xy(l.at(trip.along+s)),xy(l.axis(trip.along+s)),5.38,1.33};
   double gap=future.gap(obstacle);
   if(gap<.09&&gap<prior-.00001){holdCoach(s-.36,source);return;}
   prior=gap;
  }
 };
 if(!riding&&!car.walking&&FMath::Abs(lastZ-busZ)<2.7)
  clearance(personalSpace(here(),P(cos(car.heading),sin(car.heading))));
 for(const auto& m:traffic)if(m.live&&FMath::Abs(m.z-busZ)<2.7)clearance(footprint(m),int(&m-traffic.GetData()));
 coachLimit=limit;
 Phase old=trip.phase;
 double curve=FMath::Clamp(busU|l.axis(trip.along+9.),0.,1.);
 double desired=FMath::Clamp(12.7-54.*(1.-curve),4.1,12.7);
 if(year25){
  double share=(trip.along-l.a)/(l.b-l.a);
  for(auto speedRef:l.profiles)if(share>=speedRef.start&&share<speedRef.end){
   double kph=speedAtProfile(speedRef.index,demand.slot);
   // TOPIS includes delays at intersections. Allow a moving coach to recover between stops.
   if(kph>0.)desired=FMath::Min(desired,FMath::Clamp(kph/3.6*1.17+.45,3.6,12.7));
   break;
  }
 }
 double beforeStep=trip.along;
 trip.step(dt,limit,desired,l.next>=0);
 grants[coachSlot].consume(trip.along-beforeStep);
 if(trip.phase==Gone){retireBus();return;}
 if(old!=trip.phase)doorSound=0;
 if(old==Pickup&&trip.phase==Running&&riding)stopSpeech(true);
 if(old==Drop&&trip.phase==Running){
  grants[coachSlot]={};reservationIn=0.;
  service=l.next;auto& leg=lines[service];
  trip.connect(leg.a,leg.b,leg.path.length()-.25);passengerExchange(leg);
  markLane();letterBus();focus=P(1.e7,1.e7);
  if(riding)stopSpeech(true);
 }
 auto& road=lines[service];
 double d=trip.along;
 busP=road.at(d);busU=road.axis(d);busYaw=atan2(busU.Y,busU.X);busZ=serviceFloor(road,d,busP)+.14;
 if(pilotFleet&&!riding)return; // Preserve the bus collision pose, skip the animated rig.
 double slope=(serviceFloor(road,d+3.,busP+busU*3.)-serviceFloor(road,d-3.,busP-busU*3.))/6.;
 coach->SetWorldLocationAndRotation(pos(busP,busZ)*100.,FRotator(FMath::RadiansToDegrees(atan(slope)),FMath::RadiansToDegrees(busYaw),0));
 for(int i=0;i<fixtures.Num();i++){
  int h=hinge[i];fixtures[i]->SetRelativeRotation(FRotator(h?0:-FMath::RadiansToDegrees(trip.travel/.508),87.*h*trip.doors(),0));
 }
 placeRider(dt);
 if(extraBoarder){
  // A second passenger queues behind the first and enters after the fare gate clears.
  bool coming=trip.phase==Inbound,entering=trip.phase==Pickup;
  double t=trip.dwell;
  P u=busU;double height=busZ+.425;double yaw=PI;
  if(coming||entering){
   u=road.axis(road.a);double turn=FMath::SmoothStep(.87,2.27,t);
   double aisle=FMath::SmoothStep(4.11,5.66,t);
   double x=4.56-1.44*(1.-turn)-1.13*aisle;
   double y=2.39-2.33*FMath::SmoothStep(2.36,4.37,t);
   yaw=-.5*PI*(turn+aisle);
   companion.p=road.at(road.a)+u*x+P(-u.Y,u.X)*y;
   height=FMath::Lerp(height,platformFloor(companion.p,terrain(companion.p)+.137),FMath::SmoothStep(1.1,1.78,y));
  }else{
   double x=3.43-1.32*FMath::SmoothStep(0.,13.,trip.along-trip.first);
   companion.p=busP+u*x-P(-u.Y,u.X)*.109;
   height+=coach->GetForwardVector().Z*x;
  }
  companion.yaw=atan2(u.Y,u.X)+yaw;
  bool moving=entering&&t>.81&&t<5.66;
  companion.blend=moving?.93:0.;if(moving)companion.phase+=dt;
  if(moving||companion.live){pose(companion,false);companion.live=moving;}
  companion.mesh->SetVisibility(true);
  companion.mesh->SetWorldLocationAndRotation(pos(companion.p,height)*100.,FRotator(0.,FMath::RadiansToDegrees(companion.yaw),0.));
 }
 if(riding){
  if(!trip.aboard&&trip.doors()>.98){
   P side(-busU.Y,busU.X);P p=road.landing(road.b,0)-busU*1.1;
   if(!free(p,.3)||!within(p))p=road.landing(road.b);
   riding=false;sit(p,busU*.79-side*.63);
   flash(FString::Printf(TEXT("Stop %s     /     E   Return to car"),*road.arrival),4.);
  }else{
   car.x=busP.X;car.y=busP.Y;car.heading=busYaw;car.speed=trip.velocity;lastZ=busZ;
  }
 }
}
void busCamera(){
 P v(-busU.Y,busU.X);V eye,look;
 double rise=coach->GetForwardVector().Z;
 auto local=[&](double x,double y,double z){return pos(busP+busU*x+v*y,busZ+z+x*rise);};
 if(viewBus==0){
  eye=local(-13.4,2.15,4.38);look=local(2.,0,1.25);
 }else if(viewBus==1){
  eye=local(1.65,-.18,2.047);look=local(9.,-.07,1.42);
 }else if(viewBus==2){
  eye=local(-1.52,-.14,1.823);look=local(.07,3.33,1.53);
 }else{
  eye=local(11.4,3.84,2.37);look=local(1.9,0.,1.65);
 }
 owner->Eye->SetWorldLocationAndRotation(eye*100.,(look-eye).Rotation());owner->Eye->SetFieldOfView(viewBus==1?89.f:75.f);
}
void rideTick(double dt){
 bustle(dt);stream(here());updateIn-=dt;if(updateIn<=0)locate();
 footfall(dt);camera(dt);
}
void coachAudio(int16* dest,int count){
 if(service<0||map||aerial)return;
 double gain=riding?.74:FMath::Min(1.,5./(1.+(here()-busP).Size()));
 for(int j=0;j<count;j++){
  constexpr double sample=1./SeoulAudio::Interior::Rate;
  motorPhase+=sample*2.*PI*(35.+2.2*trip.velocity);doorSound+=sample;bellSound+=sample;
  double rumble=sin(motorPhase)+.38*sin(2.*motorPhase)+.14*sin(4.*motorPhase);
  double air=doorSound<1.?cabin.random()*sin(doorSound*PI)*.14:0.;
  double ding=bellSound<1.3?sin(bellSound*2.*PI*740)*exp(-5.*bellSound)*.21:0.;
  dest[j]=int16(FMath::Clamp(dest[j]+gain*27000.*(rumble*.049+air+ding),-32000.,32000.));
 }
}
bool schedule=false;
FString findLine;
int busIndex=0;
TArray<int> matches;
void searchBus(){
 matches.Reset();busIndex=0;
 for(int i=0;i<lines.Num();i++){
  const auto& l=lines[i];
  if(!l.passenger())continue;
  if(findLine.IsEmpty()||FString::FromInt(l.line).StartsWith(findLine)||l.pickup.StartsWith(findLine))matches.Add(i);
 }
 auto score=[&](int i){
  const auto& l=lines[i];double scoreBias=findLine.Len()==3&&FString::FromInt(l.line)!=findLine?1.e5:0.;
  return scoreBias+(l.at(l.a)-here()).Size();
 };
 matches.Sort([&](int a,int b){double x=score(a),y=score(b);return x==y?a<b:x<y;});
}
void scheduleKeys(APlayerController* pc){
 auto hit=[&](FKey k){return pc->WasInputKeyJustPressed(k);};
 if(hit(EKeys::G)||hit(EKeys::Escape)||hit(EKeys::Tab)){schedule=false;return;}
 const FKey digits[]={EKeys::Zero,EKeys::One,EKeys::Two,EKeys::Three,EKeys::Four,EKeys::Five,EKeys::Six,EKeys::Seven,EKeys::Eight,EKeys::Nine};
 if(hit(EKeys::BackSpace)&&!findLine.IsEmpty()){findLine.LeftChopInline(1);searchBus();}
 for(int k=0;k<10;k++)if(hit(digits[k])&&findLine.Len()<5){findLine+=FString::FromInt(k);searchBus();}
 if(matches.IsEmpty())return;
 int move=int(hit(EKeys::Down))-int(hit(EKeys::Up))+8*(int(hit(EKeys::Right))-int(hit(EKeys::Left)));
 busIndex=FMath::Clamp(busIndex+move,0,matches.Num()-1);
 if(hit(EKeys::M)&&!job.live()&&!routing()&&!riding&&!withBus){
  schedule=false;openCity(false);selectCoach(matches[busIndex]);pc->bShowMouseCursor=true;pc->SetInputMode(FInputModeGameAndUI());return;
 }
 if(hit(EKeys::D)&&!job.live()&&!routing()&&!riding){startDuty(matches[busIndex]);return;}
 if(hit(EKeys::Enter)&&waitBus(matches[busIndex]))schedule=false;
}
