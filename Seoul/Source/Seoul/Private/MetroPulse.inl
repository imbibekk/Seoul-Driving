// Offline Seoul replay. East and south in metres. Public counters are inputs to a bounded simulation.
struct BusSurvey{P p;int roof,bench,lit,tactile;};
TMap<FIntPoint,TArray<BusSurvey>> surveyedStops;
int checkedShelters=0;
struct StationSample{P p;int code,offset;};
struct PulseEvent{int day,begin,end,festival;P p;};
struct SpeedPoint{P p,u;int profile;};
struct EntrancePoint{P p;int station;};
#include "MetroFootTraffic.inl"
struct PulseDemand{
 int zone=-1;double zoneWeight=1.;
 P hub=P::ZeroVector,venue=P::ZeroVector;
 int code=0,on=0,off=0,people=30,cars=36,slot=0,events=0;
 double towards=.5,proximity=0.,flow=1.,activity=0.,distance=0.;
 bool festival=false;
};
PulseDemand demand;
Bytes turnstiles,paceFile;
TArray<StationSample> stations25;
TArray<PulseEvent> events25;
TArray<P> counts25;
TArray<SeoulWeather::Reading> alternateSky;
TArray<SeoulSeasons::Frame> alternateSnow;
TMap<FIntPoint,TArray<SpeedPoint>> speedBins;
TMap<FIntPoint,TArray<EntrancePoint>> doors25;
TMap<FIntPoint,TArray<P>> signalSites,lampSites;
TMap<int,P> bankSites;
TMap<FIntPoint,V> measuredTrees;
V sampleTree[7]{};
bool year25=false,autoHour=false,pulseReview=false,nativeSites=true;
int moment=3320,scenePick=0,localChanges=0;
int sceneHours[7]={3320,3324,3330,3296,3303,4289,8467};
double tickHour=0.,pulseRefresh=0.;
P observedFrom{1.e8,1.e8};
int profileOffset=0,totalMeasured=0,treesReturned=0,treesUnsafe=0,poleMatches=0,streetMatches=0;
static FIntPoint sampleBin(P p){return {FMath::FloorToInt(p.X/90.),FMath::FloorToInt(p.Y/90.)};}
static FIntPoint stemKey(P p){return {FMath::RoundToInt(p.X*10.),FMath::RoundToInt(p.Y*10.)};}
bool pulseInput(){
 if(!readZones())return false;
 Bytes sk,ev,sites,st;
 if(!st.load(TEXT("Pulse/Stops.bin")))return false;
 int stopCount=st.i();
 if(stopCount<=0||4LL+24LL*stopCount!=st.b.Num())return false;
 for(int i=0;i<stopCount;i++){
  BusSurvey obs{st.point(),st.i(),st.i(),st.i(),st.i()};
  surveyedStops.FindOrAdd(sampleBin(obs.p)).Add(obs);
 }
 if(!sk.load(TEXT("Pulse/Sky.bin"))||sk.b.Num()!=8760*84||!turnstiles.load(TEXT("Pulse/Station.bin"))||
    !paceFile.load(TEXT("Pulse/Traffic.bin"))||!sites.load(TEXT("Pulse/Sites.bin"))||!ev.load(TEXT("Pulse/Agenda.bin")))return false;
 for(int i=0;i<8760;i++){
  auto r=sk.get<SeoulWeather::Reading>();if(!r.valid())return false;
  auto snow=sk.get<SeoulSeasons::Frame>();
  alternateSky.Add(r);alternateSnow.Add(snow);
  if(i==1415)for(int j=0;j<24;j++){alternateSky.Add(r);alternateSnow.Add(snow);} // Feb 29 slots never selected in 2025.
 }
 if(turnstiles.i()!=0x4d455431)return false;
 int n=turnstiles.i();if(n<1||n>600||turnstiles.b.Num()!=8+n*(12+365*80))return false;
 for(int i=0;i<n;i++){
  int code=turnstiles.i();P p=turnstiles.point();stations25.Add({p,code,turnstiles.n});turnstiles.n+=365*80;
 }
 int ne=ev.i();if(ne<=0||ne>40000||ev.b.Num()!=4+24*ne)return false;
 for(int i=0;i<ne;i++){
  PulseEvent record{ev.i(),ev.i(),ev.i(),ev.i(),ev.point()};
  if(record.day<0||record.day>=365||record.begin<0||record.end>1440||record.begin>=record.end)return false;
  events25.Add(record);
 }
 if(paceFile.i()!=0x544f5031)return false;
 int nc=paceFile.i(),np=paceFile.i(),na=paceFile.i();
 if(nc<1||np<1||na<1||16LL+584LL*nc+576LL*np+16LL*na!=paceFile.b.Num())return false;
 for(int i=0;i<nc;i++){counts25.Add(paceFile.point());paceFile.n+=576;}
 profileOffset=paceFile.n;paceFile.n+=np*576;
 for(int i=0;i<na;i++){
  P p=paceFile.point();double a=paceFile.f();int ix=paceFile.i();if(ix<0||ix>=np)return false;
  speedBins.FindOrAdd(sampleBin(p)).Add({p,P(cos(a),sin(a)),ix});
 }
 if(sites.i()!=0x53544531)return false;
 int ns=sites.i(),nb=sites.i(),nl=sites.i(),nt=sites.i(),nd=sites.i();
 if(ns<=0||nb<=0||nl<0||nt<0||nd<=0||sites.b.Num()!=24LL+8LL*ns+12LL*nb+8LL*nl+20LL*nt+12LL*nd+84)return false;
 for(int i=0;i<ns;i++){P p=sites.point();signalSites.FindOrAdd(cell(p)).Add(p);}
 for(int i=0;i<nb;i++){int id=sites.i();P p=sites.point();bankSites.Add(id,p);assignedHeads.Add(stemKey(p));}
 for(int i=0;i<nl;i++){P p=sites.point();lampSites.FindOrAdd(cell(p)).Add(p);}
 auto sizeRecord=[&](){double h=sites.f(),d=sites.f(),width=sites.f();return V(h,d,width);};
 for(int i=0;i<nt;i++){P p=sites.point();measuredTrees.Add(stemKey(p),sizeRecord());}
 for(int i=0;i<nd;i++){
  P p=sites.point();int id=sites.i();if(!stations25.IsValidIndex(id))return false;
  doors25.FindOrAdd(sampleBin(p)).Add({p,id});
 }
 for(V& sizes:sampleTree)sizes=sizeRecord();
 UE_LOG(LogTemp,Display,TEXT("PULSE_INPUT stations %d sensors %d speeds %d events %d signals %d dimensions %d exits %d"),n,nc,np,ne,ns,nt,nd);
 return sites.n==sites.b.Num()&&alternateSky.Num()==8784;
}
int displayedHour()const{return year25?moment:dateIndex;}
int stationCount(const StationSample& st,int day,int hour,int side)const{
 if(hour>=1&&hour<5)return 0;
 // The final service bin belongs to the preceding service day. No Dec 2024 observation.
 if(hour==0&&--day<0)return 0;
 int column=hour==0?19:hour-5;
 int off=st.offset+((day*20+column)*2+side)*2;
 int v=turnstiles.b[off]+256*turnstiles.b[off+1];return v==65535?0:v;
}
PulseDemand observeCity(P p,int index)const{
 PulseDemand out;
 const int d=index/24,h=index%24;
 auto date=FDateTime(2025,1,1)+FTimespan::FromDays(d);
 out.slot=(date.GetMonth()-1)*48+((d+2)%7>=5?24:0)+h;
 double distance=1.e9,whole=0;int nearest=0;
 for(int i=0;i<stations25.Num();i++){
  const auto& st=stations25[i];double r=(p-st.p).SizeSquared();
  if(r<distance){distance=r;nearest=i;}
  whole+=stationCount(st,d,h,0)+stationCount(st,d,h,1);
 }
 auto& base=stations25[nearest];
 out.hub=base.p;out.code=base.code;out.distance=sqrt(distance);
 out.on=stationCount(base,d,h,0);out.off=stationCount(base,d,h,1);
 out.proximity=FMath::Clamp(1.-out.distance/760.,0.,1.);
 out.towards=(out.on+75.)/(out.on+out.off+150.);
 // Interchange platforms at the same site contribute to the arrival pressure.
 double foot=out.on+out.off;
 for(auto& st:stations25)if(st.code!=base.code&&(st.p-base.p).SizeSquared()<135.*135.)foot+=stationCount(st,d,h,0)+stationCount(st,d,h,1);
 double level=FMath::Clamp(sqrt(whole/1060000.),0.,1.);
 double local=FMath::Clamp(sqrt(foot/11500.),0.,1.);
 double strength=0.;
 for(auto& a:events25){
  if(a.day!=d||h*60<a.begin||h*60>=a.end)continue;
  double weight=1.-(a.p-p).Size()/(a.festival?515.:205.);
  if(weight<=0.)continue;
  ++out.events;out.festival|=a.festival!=0;
  if(weight>strength){out.venue=a.p;strength=weight;}
 }
 out.activity=strength;
 double dampening=1.;
 if(dateIndex>=0){
  auto& r=archive[dateIndex];dampening=1.-.27*r.strength()-(r.temperature< -5.||r.temperature>32.?.09:0.);
 }
 out.zone=zoneAt(p);out.zoneWeight=areaDemand(out.zone,date.GetMonth(),(d+2)%7,h);
 double baseline=3.+level*10.;
 if(out.zone>=0)baseline=1.+(.46+.54*level)*10.6*out.zoneWeight;
 out.people=FMath::Clamp(FMath::RoundToInt((baseline+local*out.proximity*28.+strength*17.)*dampening),2,42);
 double weighted=0.,weight=0.,citySum=0.;
 for(int j=0;j<counts25.Num();j++){
  double v=paceFile.b[16+j*584+8+out.slot]/150.;
  double k=1./(1.+(p-counts25[j]).SizeSquared()/400000.);
  citySum+=v;weighted+=v*k*k;weight+=k*k;
 }
 out.flow=(weighted+.035*citySum/counts25.Num())/(weight+.035);
 out.cars=FMath::Clamp(FMath::RoundToInt(4.+32.*out.flow),4,36);
 return out;
}
void sampleDemand(double dt){
 pulseRefresh-=dt;
 if(pulseRefresh>0.&&(here()-observedFrom).SizeSquared()<38.*38.)return;
 observedFrom=here();pulseRefresh=1.;
 demand=observeCity(here(),moment);
 int level=recentCrowd();
 if(level>=0){
  // Public categories describe an area, never a particular person or path.
  constexpr double pressure[]={.76,1.,1.18,1.4};
  demand.people=FMath::Clamp(FMath::RoundToInt(demand.people*pressure[level]),2,42);
 }
 sceneLights();
 // When time runs, retire only distant actors outside the camera to avoid popping.
 int livePeople=0,liveCars=0;
 for(auto& w:walkers)livePeople+=w.live;
 for(auto& m:traffic)liveCars+=m.live;
 for(auto& w:walkers)if(livePeople>demand.people&&w.live&&(w.p-here()).SizeSquared()>19.*19.&&!w.mesh->WasRecentlyRendered(.3f)){
  w.live=false;w.visible(false);--livePeople;
 }
 for(auto& m:traffic)if(liveCars>demand.cars&&m.live&&(m.point-here()).SizeSquared()>42.*42.&&!m.body->WasRecentlyRendered(.3f)){
  m.retire();--liveCars;
 }
}
double vehicleCeiling(P p,P u,double speed,int edge=-1)const{
 double direct=directPace(edge,demand.slot);
 if(direct>0.){
  double cap=FMath::Min(speed,direct/3.6*1.15+.35);
  return dateIndex>=0?cap*(1.-archive[dateIndex].strength()*.12):cap;
 }
 double score=4000.,limit=speed;
 auto k=sampleBin(p);
 for(int j=-1;j<=1;j++)for(int i=-1;i<=1;i++){
  auto* group=speedBins.Find(k+FIntPoint(i,j));if(!group)continue;
  for(auto& q:*group){
   double dot=q.u|u;if(dot<.8)continue;
   P v=p-q.p;double off=cross(v,q.u);
   double test=v.SizeSquared()+off*off*11.+(1.-dot)*900.;
   if(test>=score||FMath::Abs(off)>14.)continue;
   score=test;
   // Section speeds include intersection delay. Allow some recovery between stops.
   double observed=paceFile.b[profileOffset+q.profile*576+demand.slot]/7.2;
   limit=FMath::Min(speed,observed*1.15+.35);
  }
 }
 if(dateIndex>=0)limit*=1.-archive[dateIndex].strength()*.12;
 return limit;
}
double walkingDirection(P p,P axis,int seed,double fallback)const{
 P hub=demand.hub;double best=155.*155.;
 const auto k=sampleBin(p);
 for(int y=-2;y<=2;y++)for(int x=-2;x<=2;x++){
  auto* doors=doors25.Find(k+FIntPoint(x,y));if(!doors)continue;
  for(auto& entry:*doors)if(stations25[entry.station].code==demand.code){
   double r=(entry.p-p).SizeSquared();if(r<best){best=r;hub=entry.p;}
  }
 }
 bool venue=demand.activity>.35&&seed%3==0;
 if(!venue&&demand.proximity<.18)return fallback;
 double dot=((venue?demand.venue:hub)-p).GetSafeNormal()|axis;
 if(FMath::Abs(dot)<.13)return fallback;
 bool inward=venue||((seed*37+13)%101)<demand.towards*101.;
 return (dot>0.)==inward?1.:-1.;
}
