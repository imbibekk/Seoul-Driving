// Sample the exact linked hourly station record. Zero or unknown
// ridership never creates synthetic demand at a neighbouring station.
TArray<Local> hallCrowd;
int hallOn=-1,hallOff=-1,hallMinute=0,hallTrain=-1,hallNext=-1;
int hallOriginMinute=0,hallSecond=0,hallDirection=1;
double hallElapsed=0.,hallNextStep=0.;
void hallSnapshot(int minute){
 const auto& site=platforms[hallIndex];
 hallMinute=FMath::Clamp(minute,0,525599);
 const int day=hallMinute/1440,hour=hallMinute/60%24;
 hallOn=hallOff=-1;
 for(const auto& item:stations25)if(item.code==site.code&&site.code>0){
  if((hour>0&&hour<5)||(hour==0&&day==0))break;
  const int slot=hour?(day*20+hour-5):(day*20-1);
  const int offset=item.offset+slot*4;
  if(turnstiles.b[offset]==255&&turnstiles.b[offset+1]==255)break;
  if(turnstiles.b[offset+2]==255&&turnstiles.b[offset+3]==255)break;
  hallOn=stationCount(item,day,hour,0);hallOff=stationCount(item,day,hour,1);break;
 }
 hallDirection=hallOn<hallOff?-1:1;
 hallOriginMinute=hallMinute;hallElapsed=0.;
 hallService(0);
}
void hallService(int seconds){
 hallMinute=(hallOriginMinute+seconds/60)%525600;
 hallSecond=seconds%60;
 const int day=hallMinute/1440;
 // Scan the same service-day calendar as the journey planner, including
 // trains scheduled just after midnight on the prior service day.
 const int second=(hallMinute%1440)*60+hallSecond;
 hallTrain=hallNext=-1;
 for(int offset=-1;offset<=1;++offset){
  const auto& list=timetable.service[timetable.calendar[day+1+offset]];
  const int zero=offset*86400;
  auto firstService=std::lower_bound(list.begin(),list.end(),second-zero,
    [](const SeoulSchedule::Segment& s,int t){return s.depart<t;});
  for(auto it=firstService;it!=list.end();++it){
   if(it->depart+zero>second+86400)break;
   if(it->from!=hallIndex)continue;
   if(hallTrain<0||it->depart+zero<hallTrain){hallTrain=it->depart+zero;hallNext=it->to;}
   break;
  }
 }
}
void advanceBoard(double dt){
 hallElapsed+=dt;
 const int seconds=FMath::FloorToInt(hallElapsed);
 if(hallSecond==seconds%60&&hallMinute==(hallOriginMinute+seconds/60)%525600)return;
 // Advance the public timetable at 1x, changing the display the
 // instant the current departure expires. The arriving crowd is a
 // snapshot of measured demand for the hour of entry.
 if((hallOriginMinute+seconds/60)%525600!=hallMinute||
    (hallTrain>=0&&hallTrain<(hallMinute%1440)*60+seconds%60))hallService(seconds);
 else hallSecond=seconds%60;
}
void hallPeople(double dt,bool init=false){
 const P lateral(-hallAxis.Y,hallAxis.X);
 if(init){
  hallCrowd.Reset();
  if(walkers.IsEmpty())return;
  const int riders=SeoulHall::passengers(hallOn,hallOff);
  hallCrowd.Reserve(riders);
  for(int j=0;j<riders;++j){
   const auto& original=walkers[(j*11+hallIndex*7+4)%walkers.Num()];
   if(!original.mesh)continue;
   auto& local=hallCrowd.AddDefaulted_GetRef();
   local.outfit=original.outfit;
   local.mesh=NewObject<UProceduralMeshComponent>(owner);
   local.mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
   local.mesh->SetCanEverAffectNavigation(false);local.mesh->SetCastShadow(true);
   for(int mat=0;mat<2;++mat)local.mesh->SetMaterial(mat,original.mesh->GetMaterial(mat));
   local.mesh->RegisterComponent();
   local.pace=1.096+.068*((j+hallIndex)%4);local.s=2.18+7.44*j;
   local.phase=original.phase;
  }
 }
 // Two short circuits through the four outer gate lanes. Leave the
 // central tactile path continuous. No rider can cross a machine or pier.
 for(int j=0;j<hallCrowd.Num();++j){
  auto& local=hallCrowd[j];
  double sign=((j&1)?1.:-1.)*hallDirection;
  auto trace=[&](double distance,P& heading){
   const double run=19.73,r=SeoulHall::pitch*.5,bend=r*UE_DOUBLE_PI;
   double s=FMath::Fmod(distance,2.*(run+bend));
   const double a=2.67,b=a+run;
   if(s<run){heading=P(1,0);return P(a+s,sign*2.*r);}
   if((s-=run)<bend){
    double angle=s/r;
    heading=P(cos(angle),sign*sin(angle));
    return P(b+r*sin(angle),sign*r*(3.-cos(angle)));
   }
   if((s-=bend)<run){heading=P(-1,0);return P(b-s,sign*4.*r);}
   double angle=(s-run)/r;
   heading=P(-cos(angle),-sign*sin(angle));
   return P(a-r*sin(angle),sign*r*(3.+cos(angle)));
  };
  double advance=FMath::Min(.12,dt)*local.pace;
  P heading;
  auto candidate=trace(local.s+advance,heading);
  bool clear=(candidate-hallPoint).SizeSquared()>.83*.83&&SeoulHall::free(candidate.X,candidate.Y,.245);
  if(!init)for(const auto& other:hallCrowd)if(&other!=&local&&(candidate-other.a).SizeSquared()<.78*.78)clear=false;
  if(!clear){candidate=trace(local.s,heading);advance=0.;}
  local.s+=advance;local.a=candidate;
  local.blend=FMath::FInterpTo(local.blend,clear?1.:0.,dt,7.);
  local.p=hallOrigin+hallAxis*candidate.X+lateral*candidate.Y;
  local.phase+=advance/people.clips[people.people[local.outfit].cycle].stride;
  local.u=hallAxis*heading.X+lateral*heading.Y;
  local.yaw=atan2(local.u.Y,local.u.X);
  local.delay-=dt;
  if(init||local.delay<=0.){
   pose(local,init);local.visible(true);local.delay=1./30.;
  }
  local.mesh->SetWorldLocationAndRotation(pos(local.p,hallZ+.008)*100.,FRotator(0,FMath::RadiansToDegrees(local.yaw),0));
 }
}
