// Distances along the shared viaduct are in metres. Each train runs on its right.
struct RailStop {double s;Sign name;FString latin;double half=72.;};
struct Track {
 int line=0;TArray<double> arc;TArray<V> points,supports;
 TArray<RailStop> stations;
 bool through=false;
 bool platformAt(double s,double margin=0.)const{
  for(const auto& stop:stations)if(FMath::Abs(s-stop.s)<stop.half+margin)return true;
  return false;
 }
 bool underCover(double s)const{return through&&(s<arc[0]+13.||s>arc.Last()-13.);}
 double join[2]={};
 bool outside(double s)const{return through&&(s<join[0]||s>join[1]);}
 TArray<int> sectionSeconds,sectionMetres;
 uint32 color()const{return line==2?0x029457:0x1887c4;}
 V at(double s)const{
  int lo=0,hi=arc.Num()-1;
  while(hi>lo+1){int m=(lo+hi)/2;if(arc[m]<s)lo=m;else hi=m;}
  return FMath::Lerp(points[lo],points[hi],(s-arc[lo])/(arc[hi]-arc[lo]));
 }
 V dir(double s,double spread=5.)const{return (at(s+spread)-at(s-spread)).GetSafeNormal();}
 V point(double s,double y,double z)const{
  V a=dir(s);return at(s)+V(-a.Y*y,a.X*y,z);
 }
 P groundAt(double s)const{V a=at(s);return P(a.X,a.Y);}
 int last()const{return stations.Num()-1;}
 double leg(int i,int direction)const{return FMath::Abs(stations[i+direction].s-stations[i].s);}
 ElevatedRail::Run run(int i,int direction)const{
  return ElevatedRail::Run(leg(i,direction),sectionSeconds[FMath::Min(i,i+direction)]);
 }
 double departure(int from,int direction)const{
  double t=0;
  for(int i=direction==1?0:last();i!=from;i+=direction)t+=ElevatedRail::stopTime+run(i,direction).duration;
  return t;
 }
};
struct RailPose{int from=0,heading=1;double s=0,speed=0,doors=0,stopAge=-1,into=0;};
RailPose trainPose(const Track& r,double t,int way,bool loop)const{
 using namespace ElevatedRail;
 RailPose q;q.heading=way;
 if(loop)t=FMath::Fmod(t,r.departure(way==1?r.last():0,way)+stopTime);
 for(int i=way==1?0:r.last();;i+=way){
  q.from=i;q.s=r.stations[i].s;
  if(t<stopTime||!r.stations.IsValidIndex(i+way)){
   q.doors=door(FMath::Min(t,3.5+(r.stations.IsValidIndex(i+way)?4.:0.)));q.stopAge=t;return q;
  }
  t-=stopTime;auto sectionRun=r.run(i,way);
  if(t<sectionRun.duration){auto state=sectionRun.at(t);q.into=state.distance;q.s+=way*q.into;q.speed=state.velocity;return q;}
  t-=sectionRun.duration;
 }
}
double railCircuit(const Track& r,int way)const{
 const auto end=way>0?r.last():0;
 const auto a=ElevatedRail::Approach(r.stations[0].s-r.arc[0]);
 const auto b=ElevatedRail::Approach(r.arc.Last()-r.stations.Last().s);
 return a.duration+b.duration+r.departure(end,way)+ElevatedRail::stopTime;
}
RailPose ambientTrain(const Track& r,double t,int way)const{
 if(!r.through)return trainPose(r,t,way,true);
 using namespace ElevatedRail;
 const int start=way>0?0:r.last(),end=way>0?r.last():0;
 const auto enter=ElevatedRail::Approach(way>0?r.stations[0].s-r.arc[0]:r.arc.Last()-r.stations.Last().s);
 const auto leave=ElevatedRail::Approach(way<0?r.stations[0].s-r.arc[0]:r.arc.Last()-r.stations.Last().s);
 const double duration=r.departure(end,way)+stopTime;
 const double since=FMath::Fmod(t+enter.duration,duration+enter.duration+leave.duration)-enter.duration;
 if(since>=0.&&since<duration){
  auto pose=trainPose(r,since,way,false);
  if(pose.from==end&&pose.stopAge>=0.)pose.doors=door(pose.stopAge);
  return pose;
 }
 const bool inbound=since<0.;
 const auto state=inbound?enter.at(-since):leave.at(since-duration);
 RailPose pose;
 pose.from=inbound?start:end;pose.heading=way;
 pose.s=r.stations[pose.from].s+(inbound?-way:way)*state.distance;
 pose.speed=state.velocity;
 return pose;
}
struct RailSpan{int line;double a,b;P middle;UProceduralMeshComponent* part=nullptr;};
struct RailBody{UProceduralMeshComponent* shell=nullptr;UProceduralMeshComponent* panels[2]={};};
struct RailTrip{int line,from,way;};
TArray<Track> tracks;
TArray<RailSpan> spans;
TArray<RailTrip> departures;
TMap<FIntPoint,TMap<int,double>> stationRoofs;
TMap<FIntPoint,TArray<P>> columnMap;
RailBody stock[2][ElevatedRail::cars];
int stockLine=-1,activeRail=0,railSelection=0,railView=0;
bool railMenu=false,onTrain=false,railReview=false,railFilm=false,railLeave=false;
RailPose riderInfo;
double railTime=0,backgroundTime=0,ambientDistance=1.e7,ambientVelocity=0;
#include "MetroRailEnds.inl"
// Stop names and the recorded timetable stay in rail.bin. The paired
// platform ways determine the stopping position and the boarding length.
bool fitPlatforms(int corridor,Track& r){
 int count=0;
 for(const auto& fit:SeoulPlatforms::decks){
  if(fit.line!=corridor||!r.stations.IsValidIndex(fit.index))continue;
  auto& stop=r.stations[fit.index];
  if(FMath::Abs(stop.s-fit.pin)>.021||fit.s-fit.half<r.arc[0]+8.||
     fit.s+fit.half>r.arc.Last()-8.||fit.half<71.99||fit.half>=112.)return false;
  ++count;stop.half=fit.half;stop.s=fit.s;
  if(fit.blend<=0.)continue;
  const double start=r.points[0].Z,slope=(r.points[1].Z-start)/(r.arc[1]-r.arc[0]);
  for(int i=0;i<r.arc.Num();i++){
   if(corridor==2&&fit.index==0&&r.arc[i]<fit.s){
    // Preserve the incoming Buramsan terminal height and slope.
    const double length=fit.s-fit.half-6.-r.arc[0];
    const double u=FMath::Clamp((r.arc[i]-r.arc[0])/length,0.,1.);
    r.points[i].Z=start+(fit.z-start)*u*u*(3.-2.*u)+slope*length*u*(1.-u)*(1.-u);
    continue;
   }
   // Finish the Sindaebang transition before the fitted road crossing.
   const double blend=corridor==1&&fit.index==2&&r.arc[i]>fit.s?r.join[1]-fit.s-fit.half-6.:fit.blend;
   if(blend<=16.)return false;
   const double t=FMath::Clamp((FMath::Abs(r.arc[i]-fit.s)-fit.half-6.)/blend,0.,1.);
   r.points[i].Z+=(fit.z-r.points[i].Z)*((2.*t+1.)*(1.-t)*(1.-t));
  }
 }
 if(count!=r.stations.Num())return false;
 if(corridor==1){
  // The train station records formerly excluded supports from the
  // channel. Use paired river piers instead of the automatic tied arch.
  // Count and spacing are modeled. Check the offset against the OSM path
  // axes in Tools/realism_water.py and the road mesh in RailAudit.
  for(int k:{1,2}){
   const auto& stop=r.stations[k];
   const int removed=r.supports.RemoveAll([&](const V& v){return FMath::Abs(v.X-stop.s)<stop.half;});
   if(removed!=(k==1?0:3))return false;
   for(int bay=0;bay<13;++bay)r.supports.Add(V(stop.s+stop.half*(2.*(bay+.5)/13.-1.),-5.47,5.47));
  }
  r.supports.Sort([](const V& a,const V& b){return a.X<b.X;});
  for(int i=1;i<r.supports.Num();++i)if(r.supports[i].X-r.supports[i-1].X>=100.)return false;
 }
 for(int i=1;i<r.arc.Num();i++)
  if(FMath::Abs(r.points[i].Z-r.points[i-1].Z)>.045*(r.arc[i]-r.arc[i-1]))return false;
 return true;
}
bool readRail(){
 Bytes data;if(!data.load(TEXT("rail.bin"))||data.i()!=0x5241494c||data.i()!=3)return false;
 const TCHAR* namesLatin[]={TEXT("Jamsillaru"),TEXT("Gangbyeon"),TEXT("Guui"),TEXT("Konkuk Univ."),TEXT("Seongsu"),TEXT("Ttukseom"),TEXT("Daerim"),TEXT("Guro Digital Complex"),TEXT("Sindaebang"),TEXT("Buramsan"),TEXT("Sanggye"),TEXT("Nowon"),TEXT("Chang-dong")};
 int label=0;
 for(int n=0;n<3;n++){
  auto& r=tracks.AddDefaulted_GetRef();r.line=data.i();int m=data.i(),st=data.i(),piers=data.i();
  if(m<100||m>5000||st<2||st>6||piers<1||piers>300||label+st>13)return false;
  for(int i=0;i<m;i++){
   auto p=data.point();auto v=pos(p,data.f());
   double length=i?r.arc.Last()+(p-P(r.points.Last().X,r.points.Last().Y)).Size():0.;
   r.points.Add(v);r.arc.Add(length);
  }
  for(int j=0;j<st;j++){
   auto& stop=r.stations.AddDefaulted_GetRef();stop.s=data.f();int k=data.i();if(k<1||k>12)return false;
   stop.latin=namesLatin[label++];for(int a=0;a<k;a++)stop.name.ids.Add(data.i());
   if(j) {departures.Add({n,j-1,1});departures.Add({n,j,-1});}
  }
  for(int j=0;j<piers;j++){
   double s=data.f(),a=data.f(),b=data.f();r.supports.Add(V(s,a,b));
  }
  if(namsanActive&&(!continueRail(n,r)||!fitPlatforms(n,r)))return false;
  if(r.through)for(int j=1;j<r.points.Num();j++){
   const auto& a=r.points[j-1];const auto& d=r.points[j];
   const bool throat=r.arc[j-1]<r.arc[0]+30.||r.arc[j]>r.arc.Last()-30.;
   double half=5.55;
   for(const auto& stop:r.stations)
    if(FMath::Abs(r.arc[j]-stop.s)<stop.half+4.5)half=10.33;
   railBounds({a.X,a.Y},{d.X,d.Y},throat?-900.:a.Z-2.25,throat?-900.:d.Z-2.25,half);
  }
  for(const auto& pier:r.supports){
   const double s=pier.X,a=pier.Y,b=pier.Z;
   for(double offset:{a,b}){
    V v=r.point(s,offset,0);P p(v.X,v.Y);
    if(r.through)railBounds(p,p,-900.,-900.,1.56);
    columnMap.FindOrAdd(cell(p)).Add(p);if(a==b)break;
   }
  }
  for(double a=0.;a>r.arc[0];a-=420.){
   double b=FMath::Max(a-420.,r.arc[0]);spans.Add({n,b,a,r.groundAt((a+b)*.5)});
  }
  for(double a=0;a<r.arc.Last();a+=420){
   double b=FMath::Min(a+420.,r.arc.Last());spans.Add({n,a,b,r.groundAt((a+b)*.5)});
  }
 }
 int adj=data.i();if(adj<0||adj>500)return false;
 for(int j=0;j<adj;j++){int x=data.i(),y=data.i(),id=data.i();stationRoofs.FindOrAdd(FIntPoint(x,y)).Add(id,data.f());}
 return data.n==data.b.Num()&&departures.Num()==20;
}
bool hitsColumn(P p,double radius)const{
 if(!columnMap.Num())return false;
 if(auto* columns=columnMap.Find(cell(p)))for(P q:*columns)if((p-q).SizeSquared()<FMath::Square(radius+1.03))return true;
 return false;
}
#include "MetroViaduct.inl"
#include "MetroTrain.inl"
