// Municipal observations stay separate from the historical replay clock.
struct FieldArea {
 int code=0;
 FString label;
 Sign korean;
 TArray<P> access;
 P centre=P::ZeroVector;
 FBox2D bounds{ForceInit};
 TArray<TArray<P>> rings;
 bool contains(P p)const{
  if(!bounds.IsInsideOrOn(p))return false;
  bool odd=false;
  for(auto& ring:rings)if(inside(p,ring))odd=!odd;
  return odd;
 }
};
struct FieldCross {
 int group=-1,site=0,district=0,axis[2]={-1,-1};
 P centre=P::ZeroVector;
 Sign title;
 TArray<int> speedLinks;
 SeoulField::Packet packet;
 SeoulField::Transition signal;
 int matches=0,walkLinks=0;
 bool blending=false;
};
struct FieldRoadLabel {int64 code=0;Sign name;};
TArray<FieldRoadLabel> topisRoads;
TArray<FieldArea> fieldAreas;
TArray<FieldCross> monitored;
TMap<int,int> byGroup,bySite;
TArray<int> changing;
TMap<int,FIntPoint> walkSignals;
int governedWalks=0,governedHolds=0,governedStarts=0;
TMap<FIntPoint,TArray<int>> fieldBins;
TMap<int,int> fieldRoad;
Bytes directFile,hourFile;
int trafficStart=-1,trafficEnd=-1,trafficBytes=0;
TMap<int64,int> linkProfiles;
int fieldProfiles=0;
int fieldEdge=-1,fieldZone=-1,fieldSite=-1;
int fieldFresh=0,fieldHits=0,fieldSwitches=0,fieldServer=0;
bool fieldInfo=false,fieldReview=false,districtTourReview=false;
int tourPins[25]={},tourSpeed[25]={};
double pollAt=0.,probeAt=0.;
P probedPoint{1.e8,1.e8},mailPoint{1.e8,1.e8};
Sign mailLabel;
bool mailRoad=false;
int64 fieldNow=0,crowdAt=0;
int crowdPlace=-1,crowdIndex=-1,trafficArea=-1;
TMap<int,float> recentSpeeds;
int64 trafficStamp=0;
FString feedFolder;
static bool fieldString(Bytes& f,FString& output,int length){
 if(length<1||length>512||f.n<0||f.n+length>f.b.Num())return false;
 FUTF8ToTCHAR chars(reinterpret_cast<const ANSICHAR*>(f.b.GetData()+f.n),length);
 output=FString(chars.Length(),chars.Get());f.n+=length;return true;
}
static bool fieldWords(Bytes& f,Sign& sign,int size){
 if(size<=0||size>48||f.n+size*2>f.b.Num())return false;
 sign.ids.Reset();
 for(int j=0;j<size;j++){int c=f.get<uint16>();if(c>=1803)return false;sign.ids.Add(c);}
 return true;
}
SeoulFlow::SignalClocks junctionClock;
bool fieldData(){
 Bytes a,c;
 if(!a.load(TEXT("Field/Places.bin"),true)||a.i()!=0x41524531||a.i()!=121)return false;
 for(int i=0;i<121;i++){
  auto& area=fieldAreas.AddDefaulted_GetRef();
  area.code=a.i();area.centre=a.point();int n=a.i();
  if(n<1||n>200||!fieldString(a,area.label,a.i()))return false;
  if(!fieldWords(a,area.korean,a.get<uint8>()))return false;
  int seeds=a.i();if(seeds<0||seeds>32)return false;
  for(int j=0;j<seeds;j++)area.access.Add(a.point());
  for(int j=0;j<n;j++){
   int count=a.i();if(count<3||count>5000)return false;
   auto& line=area.rings.AddDefaulted_GetRef();
   for(int k=0;k<count;k++){P p=a.point();line.Add(p);area.bounds+=p;}
  }
  if(!area.contains(area.centre))return false;
 }
 if(a.n!=a.b.Num()||!c.load(TEXT("Field/Junctions.bin"),true)||c.i()!=0x53494731)return false;
 int total=c.i();
 if(total<1||total>5000||8+total*28!=c.b.Num())return false;
 for(int j=0;j<total;j++){
  FieldCross& entry=monitored.AddDefaulted_GetRef();
  entry.group=c.i();entry.site=c.i();entry.district=c.i();entry.centre=c.point();
  entry.axis[0]=c.i();entry.axis[1]=c.i();
  if(entry.group<0||entry.group>=int(network.lights.size())||entry.site<1||
    byGroup.Contains(entry.group)||bySite.Contains(entry.site)||(entry.centre-pt(network.lights[entry.group].p)).Size()>20.01)return false;
  for(int axis:entry.axis)if(axis< -1||axis>3)return false;
  byGroup.Add(entry.group,j);bySite.Add(entry.site,j);
  fieldBins.FindOrAdd(sampleBin(entry.centre)).Add(j);
 }
 junctionClock.build(network,[&](int group){return byGroup.Contains(group);});
 Bytes w;
 if(!w.load(TEXT("Field/Walking.bin"),true)||w.i()!=0x574c4b32||w.i()!=total)return false;
 int stripesN=w.i();
 if(stripesN<1||stripesN>20000)return false;
 for(auto& item:monitored){
  if(w.i()!=item.site||!fieldWords(w,item.title,w.get<uint8>()))return false;
 }
 if(w.n+stripesN*12!=w.b.Num())return false;
 for(int i=0;i<stripesN;i++){
  int stripe=w.i(),site=w.i(),direction=w.i();
  auto* entry=bySite.Find(site);
  if(!entry||stripe<0||direction<0||direction>=8||walkSignals.Contains(stripe))return false;
  walkSignals.Add(stripe,FIntPoint(*entry,direction));++monitored[*entry].walkLinks;
 }
 if(!directFile.load(TEXT("Field/Speeds.bin"),true)||directFile.i()!=0x53504431)return false;
 int n=directFile.i(),m=directFile.i();
 if(n<=0||m<=0||12LL+n*584LL+m*8LL!=directFile.b.Num())return false;
 fieldProfiles=n;
 for(int i=0;i<n;i++){
  int64 link=directFile.get<int64>();
  if(link<=0||linkProfiles.Contains(link))return false;
  linkProfiles.Add(link,i);directFile.n+=576;
 }
 for(int j=0;j<m;j++){
  int edge=directFile.i(),profile=directFile.i();
  if(edge<0||edge>=int(network.links.size())||profile<0||profile>=n||fieldRoad.Contains(edge))return false;
  fieldRoad.Add(edge,profile);
 }
 Bytes topisIndex;
 if(!topisIndex.load(TEXT("Field/Roads.bin"),true)||topisIndex.i()!=0x524f4431||topisIndex.i()!=n||topisIndex.i()!=total)return false;
 for(int i=0;i<n;i++){
  auto& row=topisRoads.AddDefaulted_GetRef();
  row.code=topisIndex.get<int64>();auto* seq=linkProfiles.Find(row.code);
  if(!seq||*seq!=i||!fieldWords(topisIndex,row.name,topisIndex.get<uint8>()))return false;
 }
 for(auto& crossSite:monitored){
  if(topisIndex.i()!=crossSite.site)return false;
  int count=topisIndex.i();if(count<0||count>32)return false;
  for(int j=0;j<count;j++){
   auto* value=fieldRoad.Find(topisIndex.i());
   if(!value||*value!=topisIndex.i()||crossSite.speedLinks.Contains(*value))return false;
   crossSite.speedLinks.Add(*value);
  }
 }
 if(topisIndex.n!=topisIndex.b.Num())return false;
 Bytes visits;
 if(!visits.load(TEXT("Field/Districts.bin"),true)||visits.b.Num()!=208||visits.i()!=0x544f5532||visits.i()!=25)return false;
 for(int i=0;i<25;i++){
  auto* key=bySite.Find(visits.i());
  if(!key)return false;
  const auto& pin=monitored[*key];
  tourSpeed[i]=pin.speedLinks.IndexOfByKey(visits.i());
  if(pin.district!=i||(pin.axis[0]<0&&pin.axis[1]<0)||!pin.walkLinks||tourSpeed[i]<0)return false;
  tourPins[i]=*key;
 }
 FString session;
 if(FParse::Value(FCommandLine::Get(),TEXT("SeoulLive="),session)){
  FGuid guid;
  if(session.Len()==32&&FGuid::ParseExact(session,EGuidFormats::Digits,guid)){
   feedFolder=FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()/TEXT("CityFeed")/session);
   if(!IFileManager::Get().DirectoryExists(*feedFolder))feedFolder.Empty();
  }
 }
 fieldInfo=!feedFolder.IsEmpty()||FParse::Param(FCommandLine::Get(),TEXT("FieldData"))||fieldReview;
 UE_LOG(LogTemp,Display,TEXT("FIELD_DATA areas %d sites %d sources %d edges %d companion %d"),fieldAreas.Num(),total,n,m,int(!feedFolder.IsEmpty()));
 return true;
}
void loadFieldHours(int at){
 if(trafficStart<=at&&at<trafficEnd)return;
 hourFile.b.Reset();hourFile.n=trafficBytes=0;
 trafficStart=trafficEnd=-1;
 int month=(FDateTime(2025,1,1)+FTimespan::FromHours(at)).GetMonth();
 if(!hourFile.load(FString::Printf(TEXT("Field/Hours/%02d.bin"),month),true)||hourFile.i()!=0x48525331)return;
 int firstSlot=hourFile.i(),samples=hourFile.i(),n=hourFile.i();
 if(n!=fieldProfiles||n<=0||samples!=24*FDateTime::DaysInMonth(2025,month)||firstSlot<0||firstSlot>at||
     firstSlot+samples<=at||16+8LL*n+2LL*n*samples!=hourFile.b.Num())return;
 for(int i=0;i<n;i++){
  auto* profile=linkProfiles.Find(hourFile.get<int64>());
  if(!profile||*profile!=i)return;
 }
 trafficStart=firstSlot;trafficEnd=firstSlot+samples;trafficBytes=hourFile.n;
}
double hourValue(int profile,int at)const{
 if(profile<0||profile>=fieldProfiles||at<trafficStart||at>=trafficEnd)return 0.;
 int index=trafficBytes+2*((at-trafficStart)*fieldProfiles+profile);
 return .01*(hourFile.b[index]+256*hourFile.b[index+1]);
}
double hourReading(int profile)const{return year25?hourValue(profile,moment):0.;}
double recentPace(int profile)const{
 if(profile<0||trafficStamp<=0||trafficArea!=activeArea()||trafficStamp>fieldNow||fieldNow-trafficStamp>=600000)return 0.;
 return recentSpeeds.FindRef(profile);
}
double speedAtProfile(int profile,int slot)const{
 double recent=recentPace(profile);
 if(recent>0.)return recent;
 double sample=hourReading(profile);
 if(sample>0.)return sample;
 return profile>=0&&profile<fieldProfiles&&slot>=0&&slot<576?directFile.b[20+profile*584+slot]*.5:0.;
}
double directPace(int edge,int slot)const{
 auto* at=fieldRoad.Find(edge);
 return at?speedAtProfile(*at,slot):0.;
}
int areaAt(P p)const{
 for(int i=0;i<fieldAreas.Num();i++)if(fieldAreas[i].contains(p))return i;
 return -1;
}
int closestField(P q,P heading)const{
 auto key=sampleBin(q);double best=1.e6;int at=-1;
 for(int y=-3;y<=3;y++)for(int x=-3;x<=3;x++){
  auto* list=fieldBins.Find(key+FIntPoint(x,y));if(!list)continue;
  for(int i:*list){
   P d=monitored[i].centre-q;double dist=d.Size();
   if(dist>205.)continue;
   double along=d|heading;
   double score=dist+.65*FMath::Abs(cross(d,heading))+(along< -9.?120.:0.)+(i==fieldSite?-12.:0.);
   if(score<best){at=i;best=score;}
  }
 }
 return at;
}
int activeArea()const{return fieldZone>=0?fieldAreas[fieldZone].code:0;}
int activeSite()const{return fieldSite>=0?monitored[fieldSite].site:0;}
int recentCrowd()const{
 return crowdAt>0&&activeArea()==crowdPlace&&fieldNow>=crowdAt&&fieldNow-crowdAt<1200000?crowdIndex:-1;
}
bool readPacket(Bytes& f,const TCHAR* leaf,int maximum){
 auto pathName=feedFolder/leaf;
 auto sz=IFileManager::Get().FileSize(*pathName);
 return sz>0&&sz<=maximum&&FFileHelper::LoadFileToArray(f.b,*pathName)&&f.b.Num()==sz;
}
void readFeed(){
 Bytes f,location,pop,roadsNow;
 if(readPacket(roadsNow,TEXT("speeds.bin"),40980)&&roadsNow.i()==0x53504432){
  int area=roadsNow.i();int64 stamp=roadsNow.get<int64>()*1000;int n=roadsNow.i();
  if(area>0&&area==activeArea()&&stamp<=fieldNow&&stamp>fieldNow-600000&&n>0&&n<=4096&&
    (stamp>trafficStamp||area!=trafficArea)&&roadsNow.b.Num()==20+10*n){
   recentSpeeds.Reset();trafficStamp=stamp;trafficArea=area;
   for(int k=0;k<n;k++){
    auto* posn=linkProfiles.Find(roadsNow.get<int64>());
    int kph=roadsNow.get<uint16>();
    if(posn&&kph>0&&kph<=1600)recentSpeeds.Add(*posn,.1f*kph);
   }
  }
 }
 if(readPacket(f,TEXT("signals.bin"),112)&&f.b.Num()==112&&f.i()==0x50485332){
  int site=f.i();int64 stamp=f.get<int64>();
  auto* index=bySite.Find(site);
  if(index&&stamp>=fieldNow-12000&&stamp<=fieldNow+1000&&stamp>monitored[*index].packet.sent&&
     (monitored[*index].centre-here()).Size()<250.){
   auto& siteInfo=monitored[*index];
   siteInfo.packet.sent=stamp;
   for(auto& leg:siteInfo.packet.data){leg.value=f.i();leg.tenths=f.i();}
   for(auto& walkLeg:siteInfo.packet.walk){walkLeg.value=f.i();walkLeg.tenths=f.i();}
   ++fieldServer;
   changing.AddUnique(*index);
  }
 }
 if(readPacket(location,TEXT("address.bin"),118)&&location.i()==0x41444431){
  P place=location.point();int road=location.i();int count=location.i();
  if((here()-place).Size()<=180.&&location.b.Num()==20+count*2LL&&fieldWords(location,mailLabel,count)){
   mailPoint=place;mailRoad=road==1;
  }
 }
 if(readPacket(pop,TEXT("crowd.bin"),20)&&pop.b.Num()==20&&pop.i()==0x43524431){
  int area=pop.i();int64 when=pop.get<int64>();int level=pop.i();
  if(when>=fieldNow/1000-1200&&when<=fieldNow/1000&&level>=0&&level<=3){
   crowdAt=when*1000;crowdIndex=level;crowdPlace=area;
  }
 }
}
void requestField(P q){
 TArray<uint8> data;
 auto write=[&](auto v){data.Append(reinterpret_cast<const uint8*>(&v),sizeof(v));};
 write(0x52515331);write(activeSite());write(float(q.X));write(float(q.Y));write(activeArea());write(cityLine());
 auto pathName=feedFolder/TEXT("request.bin");
 if(FFileHelper::SaveArrayToFile(data,*(pathName+TEXT(".tmp"))))
  IFileManager::Get().Move(*pathName,*(pathName+TEXT(".tmp")),true,false,false,true);
}
SeoulRoads::Lamp observedLight(int group,int phase)const{
 if(!changing.IsEmpty()&&phase>=0&&phase<2)if(auto* i=byGroup.Find(group)){
  const auto& c=monitored[*i];if(c.blending)return c.signal.shown[phase];
 }
 return SeoulRoads::lamp(signalClock,junctionClock.forGroup(group),phase);
}
void fieldTick(double dt){
 double t=FPlatformTime::Seconds();P q=here();
 if(t>=probeAt||(probedPoint-q).SizeSquared()>16.){
  probedPoint=q;probeAt=t+.38;
  fieldZone=areaAt(q);
  P heading=car.walking?P::ZeroVector:P(cos(car.heading),sin(car.heading));
  fieldSite=closestField(q,heading);
  fieldEdge=network.snap(xy(q),xy(heading),10.,lastZ).id;
 }
 if(feedFolder.IsEmpty())return;
 fieldNow=(FDateTime::UtcNow()-FDateTime(1970,1,1)).GetTicks()/ETimespan::TicksPerMillisecond;
 if(t>=pollAt){
  pollAt=t+.46;
  requestField(q);
  readFeed();trainReports();
 }
 fieldFresh=0;
 for(int i=changing.Num()-1;i>=0;--i){
  auto& c=monitored[changing[i]];
  auto base=SeoulField::Pair::offline(signalClock,c.group),target=base;
  c.matches=(q-c.centre).Size()<265.?c.packet.apply(target,c.axis,fieldNow):0;
  if(c.matches>0){
   if(!c.blending){c.blending=true;c.signal.begin(base);++fieldHits;}
   fieldFresh+=c.matches;
  }
  if(c.blending){
   c.signal.advance(target,dt);
   if(!(c.signal.shown==base))++fieldSwitches;
   if(!c.matches&&c.signal.shown==base&&c.signal.clear<=0.&&c.signal.amber<=0.)c.blending=false;
  }
  if(!c.blending)changing.RemoveAtSwap(i);
 }
}
// The road graph holds nominal widths. Refine a starting position from
// measured paint where a parallel edge is close enough to be the same lane.
P laneCentre(P point,P u,double pitch,const TArray<Promenade>& rules)const{
 if(pitch<2.55||pitch>4.5)return point;
 P v(-u.Y,u.X);
 double low=-pitch*.5,high=pitch*.5,nearLeft=8.,nearRight=8.;
 for(const auto& rule:rules){
  if((rule.a-point).SizeSquared()>100.)continue;
  P delta=rule.b-rule.a;
  if(FMath::Abs(delta.GetSafeNormal()|u)<.985)continue;
  P rel=rule.a+delta*project(point,rule.a,delta)-point;
  double range=FMath::Abs(rel|u),offset=rel|v;
  if(range>5.8||FMath::Abs(FMath::Abs(offset)-pitch*.5)>.81)continue;
  if(offset<0&&range<nearLeft){low=offset;nearLeft=range;}
  if(offset>=0&&range<nearRight){high=offset;nearRight=range;}
 }
 if(nearRight>=8.)high=low+pitch;
 if(nearLeft>=8.)low=high-pitch;
 if(high-low<2.45||high-low>4.6)return point;
 return point+v*FMath::Clamp(.5*(low+high),-.74,.74);
}
bool fieldStart(int id,int preferred=-1){
 auto* at=bySite.Find(id);
 if(!at)return false;
 auto& item=monitored[*at];
 // Spawn on an approaching road. Use its real heading and avoid spawning inside the junction.
 P aim=item.centre,bearing=P::ZeroVector;
 double best=1.e9;
 network.around(xy(item.centre),94.,[&](int ix){
  const auto& e=network.links[ix];
  if(e.flags&3||e.width<5.4||e.len<7.)return;
  P u=pt(network.dir(ix));P target=item.centre-u*48.;
  double s=FMath::Clamp((target-pt(network.nodes[e.a].p))|u,2.,e.len-2.);
  P site=pt(network.laneAt(ix,s));double score=(site-target).Size()+60./e.width;
  if(preferred>=0){
   const auto* link=fieldRoad.Find(ix);
   double offset=(site-item.centre).Size();
   if(link&&*link==preferred&&offset>25.&&offset<86.&&((item.centre-site)|u)>offset*.64)score-=140.;
  }
  if(score<best){aim=site;bearing=u;best=score;}
 });
 aerial=false;
 if(!jump(aim,item.district)&&!jump(item.centre,item.district))return false;
 // Shelters and islands are built by the detail pass. Refresh them before picking a lane.
 details(here());showKerb(here());cycleStands(here(),true);
 // Resolve against the rendered carriageway after streaming. A direction flip
 // alone would put a reverse approach into oncoming traffic on two-way streets.
 best=1.e9;P heading=P::ZeroVector,chosen=here();
 fieldSite=*at;
 auto onLink=[&](P point,P direction){
  if(closestField(point,direction)!=*at)return false;
  bool deck=false;double saved=lastZ;
  lastZ=terrain(point)+.137;
  double z=surface(point,deck);lastZ=saved;
  if(deck)return false;
  const int edge=network.snap(xy(point),xy(direction),10.,z).id;
  const int* profile=fieldRoad.Find(edge);
  return profile&&*profile==preferred;
 };
 auto fitLane=[&](P targetPt,P approach,bool strict){
  for(auto& entry:tiles)for(const auto& lane:entry.Value.roads){
   if(lane.foot||lane.bridge||lane.grade||lane.count<1||lane.w<2.65)continue;
   P axis=lane.b-lane.a,raw=axis.GetSafeNormal();
   if(FMath::Abs(raw|approach)<.945||((raw|approach)<0&&lane.one))continue;
   P forward=(raw|approach)>0?raw:-raw;
   P middle=lane.a+axis*project(targetPt,lane.a,axis);
   if((middle-targetPt).Size()>lane.w+2.)continue;
   double pitch=2.*lane.w/lane.count;
   for(int j=0;j<lane.count;j++){
    if(!lane.one&&lane.count>1&&((j<lane.count/2)==((raw|forward)>0)))continue;
    P candidate=middle+P(-raw.Y,raw.X)*((j+.5)*pitch-lane.w);
    candidate=laneCentre(candidate,forward,pitch,entry.Value.laneBoundaries);
    double score=(candidate-targetPt).Size()+8.*(1.-(forward|approach));
    // In a taper the drawn traffic edge starts well before the physical
    // island. Prefer a lane with another car width clear of the refuge.
    bool byIsland=false;
    for(const auto& stop:localStops)if(stop.island){
     for(double ahead:{-5.,0.,6.,12.,18.,24.}){
      if(withinRefuge(candidate+forward*ahead,stop,3.6)){byIsland=true;break;}
     }
     if(byIsland)break;
    }
    if(byIsland)score+=6.4;
    if(strict){
     double distance=(item.centre-candidate).Size();
     if(distance<25.||distance>86.||((item.centre-candidate)|forward)<distance*.64)continue;
     score+=.35*FMath::Abs(distance-48.);
     if(score>=best||!onLink(candidate,forward))continue;
    }
    if(score>=best||!within(candidate)||reserved(candidate,1.,forward))continue;
    if(hitsDock(candidate,1.05)||hitsDock(candidate+forward*2.,1.))continue;
    if(!free(candidate,1.08)||!free(candidate+forward*2.,1.)||!free(candidate-forward*2.,1.))continue;
    bool clearance=true;
    for(double reach=1.;reach<=25.;reach+=2.){
     P roadAhead=candidate+forward*reach;
     if(reserved(roadAhead,1.1,forward)||!free(roadAhead,.98)){
      clearance=false;break;
     }
    }
    if(!clearance)continue;
    chosen=candidate;heading=forward;best=score;
   }
  }
 };
 fitLane(aim,bearing,false);
 // Short measured links can terminate ahead of the nominal start, or lie
 // alongside a turn bay. Try additional samples on the requested service.
 // A retry must resolve to that same directed link in the driving HUD,
 // remain on the selected approach, and pass the original clearance checks.
 if(preferred>=0&&(best>=1.e9||!onLink(chosen,heading))){
  const double previousCost=best;
  best=1.e9;
  TSet<int> examined;
  network.around(xy(item.centre),94.,[&](int ix){
   const auto* profile=fieldRoad.Find(ix);
   if(!profile||*profile!=preferred||examined.Contains(ix))return;
   examined.Add(ix);
   const auto& e=network.links[ix];
   if(e.flags&3||e.width<5.4||e.len<1.)return;
   P u=pt(network.dir(ix));P origin=pt(network.nodes[e.a].p);
   double along=(item.centre-origin)|u;
   TArray<double,TInlineAllocator<8>> laneSamples;
   for(double depth:{48.,40.,56.,33.,64.,28.,73.,82.}){
    double slot=FMath::Clamp(along-depth,.45,e.len-.45);
    if(laneSamples.ContainsByPredicate([&](double v){return FMath::Abs(slot-v)<.75;}))continue;
    laneSamples.Add(slot);
    P test=pt(network.laneAt(ix,slot));
    double range=(item.centre-test).Size();
    if(range<21.||range>90.||((item.centre-test)|u)<range*.60)continue;
    fitLane(test,u,true);
   }
  });
  if(best>=1.e9)best=previousCost;
 }
 if(best<1.e9){
  parked=chosen;car.x=chosen.X;car.y=chosen.Y;car.heading=parkYaw=atan2(heading.Y,heading.X);
  bool deck=false;lastZ=terrain(chosen)+.137;lastZ=surface(chosen,deck);
  locate();readLimit();
 }
 if(fieldReview||siteReview)UE_LOG(LogTemp,Display,TEXT("FIELD_LANE %d resolved %d cost %.1f offset %.1f"),id,int(best<1.e9),best,(here()-item.centre).Size());
 fieldSite=*at;pollAt=0.;probedPoint=P(1.e8,1.e8);
 camera(0.);
 return true;
}
