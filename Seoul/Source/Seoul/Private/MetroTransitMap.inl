// Station topology, riding times and destination selection for Lines 1–9.
// Travel on this map is accelerated. Only the viaducts have a 3D ride.
struct CityStation {
 int line=0,code=-1,town=-1;
 P point=P::ZeroVector;
 FString name;
 Sign korean;
 TArray<P> doors;
 TArray<int> next;
 int64 reportAt=0;
 int report=-1,reportSource=0;
};
struct CityLeg {
 int a,b,metres,seconds,source;
 TArray<P> curve;
 P at(double part)const{
  double total=0.;
  for(int k=1;k<curve.Num();k++)total+=(curve[k]-curve[k-1]).Size();
  double d=FMath::Clamp(part,0.,1.)*total;
  for(int k=1;k<curve.Num();k++){
   double len=(curve[k]-curve[k-1]).Size();
   if(len>d)return FMath::Lerp(curve[k-1],curve[k],d/len);
   d-=len;
  }
  return curve.Last();
 }
};
TArray<CityStation> platforms;
TArray<CityLeg> cityLegs;
TArray<int> cityPlan;
SeoulSchedule::Schedule timetable;
std::vector<SeoulSchedule::Step> metroSteps;
int tripDay=0,tripStart=0,firstTrain=-1,tripEnd=0;
bool surveyedLength=false;
int replayMinute=0;
int originStation=-1,arriveStation=-1,zoneChoice=0,railDistrict=0,travelSeconds=0,travelMetres=0,travellingChanges=0;
bool transitMap=false,areaMap=false,leavingCity=false;
double transitElapsed=0.,mapFactor=1.,transitError=0.;
P metroCentre=P(0.,1000.);
bool readMetro(){
 Bytes f;
 if(!f.load(TEXT("Field/Metro.bin"),true)||f.i()!=0x524c5932)return false;
 int total=f.i(),count=f.i();
 if(total!=341||count<500||count>850)return false;
 for(int i=0;i<total;i++){
  auto& st=platforms.AddDefaulted_GetRef();
  st.line=f.i();st.code=f.i();st.town=f.i();st.point=f.point();
  if(st.line<1||st.line>9||st.town< -1||st.town>=25||!fieldString(f,st.name,f.i())||!fieldWords(f,st.korean,f.get<uint8>()))return false;
  int n=f.i();if(n<0||n>12||(st.town>=0&&!n))return false;
  for(int j=0;j<n;j++){P exitPoint=f.point();if((exitPoint-st.point).Size()>301.)return false;st.doors.Add(exitPoint);}
 }
 for(int i=0;i<count;i++){
  auto& leg=cityLegs.AddDefaulted_GetRef();
  leg.a=f.i();leg.b=f.i();leg.metres=f.i();leg.seconds=f.i();leg.source=f.i();
  if(!platforms.IsValidIndex(leg.a)||!platforms.IsValidIndex(leg.b)||leg.a==leg.b||
    leg.metres<0||leg.seconds<0||leg.seconds>600||leg.source< -1||leg.source>279)return false;
  if(leg.source?(platforms[leg.a].line!=platforms[leg.b].line||leg.seconds<10||!leg.metres):(leg.metres!=0||leg.seconds!=0))return false;
  platforms[leg.a].next.Add(i);
 }
 for(auto& leg:cityLegs){
  int n=f.i();if(n>800||n<0||(leg.source?n<2:n!=0))return false;
  for(int j=0;j<n;j++)leg.curve.Add(f.point());
  if(!n){leg.curve.Add(platforms[leg.a].point);leg.curve.Add(platforms[leg.b].point);}
 }
 int timed=0,capped=0;
 for(auto& track:tracks){
  for(int i=0;i<track.last();i++){
   int a=f.i(),b=f.i(),metres=f.i(),seconds=f.i();
   if(!platforms.IsValidIndex(a)||!platforms.IsValidIndex(b)||platforms[a].line!=track.line||
      track.stations[i].name.ids!=platforms[a].korean.ids||track.stations[i+1].name.ids!=platforms[b].korean.ids||seconds<30||metres<100)return false;
   track.sectionSeconds.Add(seconds);track.sectionMetres.Add(metres);
   if(track.run(i,1).duration>seconds+.01)++capped;else ++timed;
  }
 }
 UE_LOG(LogTemp,Display,TEXT("FIELD_RAIL platforms %d arcs %d published %d physical %d"),total,count,timed,capped);
 return f.n==f.b.Num()&&timed+capped==10&&readSchedule();
}
bool readSchedule(){
 Bytes f;
 if(!f.load(TEXT("Field/Timetable.bin"),true)||f.i()!=0x53434831)return false;
 int rail=f.i();timetable.trainCount=f.i();
 if(rail!=662||rail>cityLegs.Num()||timetable.trainCount<=0||timetable.trainCount>50000)return false;
 timetable.links.resize(platforms.Num());
 for(auto& pattern:timetable.calendar)pattern=f.get<uint8>();
 int observations=0;
 for(int i=0;i<cityLegs.Num();i++){
  const auto& leg=cityLegs[i];
  if(i>=rail){
   if(leg.source)return false;
   timetable.links[leg.a].push_back({leg.b,i});continue;
  }
  if(!leg.source)return false;
  for(auto& day:timetable.service){
   int n=f.i(),last=-1;
   if(n<1||n>1000||observations+n>400000)return false;
   for(int j=0;j<n;j++){
    int depart=f.i(),end=f.i(),train=f.i();
    if(depart<last||end-depart<15||end-depart>660)return false;
    day.push_back({leg.a,leg.b,i,depart,end,train});
    last=depart;++observations;
   }
  }
 }
 UE_LOG(LogTemp,Display,TEXT("FIELD_SCHEDULE %d connections %d services"),observations,timetable.trainCount);
 return f.n==f.b.Num()&&timetable.prepare();
}
int closestPlatform(P p,int town=-1,int exclude=-1)const{
 int index=-1;double best=1.e18;
 for(int i=0;i<platforms.Num();i++){
  const auto& st=platforms[i];
  if(st.town<0||i==exclude||(town>=0&&st.town!=town))continue;
  double score=(p-st.point).SizeSquared();if(score<best){best=score;index=i;}
 }
 return index;
}
int cityLine()const{
 if(transitMap&&!areaMap&&!coachMap&&!signalMap&&!ferryMap&&platforms.IsValidIndex(arriveStation))return platforms[arriveStation].line;
 int i=closestPlatform(here());
 return i>=0&&(here()-platforms[i].point).Size()<600.?platforms[i].line:0;
}
void trainReports(){
 Bytes f;
 if(!readPacket(f,TEXT("subway.bin"),9500)||f.i()!=0x54524e32)return;
 int line=f.i(),n=f.i(),source=f.i();if(line<1||line>9||n<=0||n>100||source<0||source>2||(source==2&&n>5))return;
 for(int j=0;j<n;j++){
  int64 at=f.get<int64>();int status=f.i();FString name;
  if(!fieldString(f,name,f.i()))return;
  if(status<0||status>3||at>fieldNow/1000||at<=fieldNow/1000-90)continue;
  if(line==4&&name==TEXT("당고개"))name=TEXT("불암산");
  for(auto& st:platforms)if(st.line==line&&st.name==name&&st.reportAt<at*1000){
   st.reportAt=at*1000;st.report=status;st.reportSource=source;
   if(fieldReview)UE_LOG(LogTemp,Display,TEXT("FIELD_POSITION line %d age %lld source %d"),line,static_cast<long long>(fieldNow/1000-at),source);
   break;
  }
 }
}
FString timeOnTicket(int t)const{
 return FString::Printf(TEXT("%02d:%02d%s"),t/3600%24,(t%3600)/60,t>=86400?TEXT(" +1"):TEXT(""));
}
bool newBoard(int idx)const{
 return idx>0&&metroSteps[idx].train>=0&&metroSteps[idx-1].train>=0&&
   (metroSteps[idx].train!=metroSteps[idx-1].train||metroSteps[idx].depart-metroSteps[idx-1].arrive>3600);
}
int simulatedStop(int i)const{
 // Long waits, including the overnight break, are shown in the ETA and compressed in playback.
 int before=i?metroSteps[i-1].arrive:tripStart;
 return FMath::Min(metroSteps[i].depart-before,i?120:40);
}
void planCity(){
 cityPlan.Reset();travelSeconds=travelMetres=travellingChanges=0;transitElapsed=0.;transitError=0.;
 firstTrain=-1;surveyedLength=false;
 tripDay=replayMinute/1440;tripEnd=tripStart=(replayMinute%1440)*60;
 metroSteps=timetable.journey(originStation,arriveStation,tripDay,tripStart);
 for(const auto& ride:metroSteps){
  const auto& leg=cityLegs[ride.arc];
  int i=cityPlan.Num();
  if(ride.train>=0&&firstTrain<0)firstTrain=ride.depart;
  if(!leg.source||newBoard(i))++travellingChanges;
  if(leg.source<0)surveyedLength=true;
  cityPlan.Add(ride.arc);
  travelSeconds+=ride.arrive-ride.depart+simulatedStop(i);
  travelMetres+=leg.metres;
  tripEnd=ride.arrive;
 }
}
double tripLength()const{return FMath::Clamp(travelSeconds/140.,3.,19.);}
P cityPosition(int& stationID)const{
 double elapsed=transitElapsed/tripLength()*travelSeconds;
 for(int i=0;i<cityPlan.Num();i++){
  const auto& item=cityLegs[cityPlan[i]];
  elapsed-=simulatedStop(i);
  if(elapsed<0){stationID=item.a;return platforms[stationID].point;}
  int duration=metroSteps[i].arrive-metroSteps[i].depart;
  if(elapsed<duration){stationID=item.b;return item.at(elapsed/duration);}
  elapsed-=duration;
 }
 stationID=arriveStation;return platforms[arriveStation].point;
}
#include "MetroSignalMap.inl"
P cityAim()const{return ferryMap?ferryPiers[focusPier()].point:signalMap?monitored[chosenSite].centre:coachMap?selectedBoarding().point:areaMap?fieldAreas[zoneChoice].centre:platforms[arriveStation].point;}
void openCity(bool areas,int station=-1){
 if(!hallLoaded)hallSaved=loadPassport();
 replayMinute=(year25?moment:3056)*60;
 leaveSignals();ferryMap=coachMap=false;areaMap=areas;transitMap=true;leavingCity=false;mapFactor=1.;metroCentre=P(0.,1000.);
 originStation=closestPlatform(here());railDistrict=platforms[originStation].town;
 arriveStation=station>=0?station:closestPlatform(stops[railDistrict==12?15:12].point,railDistrict==12?15:12);
 railDistrict=platforms[arriveStation].town;
 int nearby=areaAt(here());zoneChoice=nearby>=0?nearby:0;
 planCity();
}
bool pathAtDoor(P p,double margin)const{
 if(!within(p)||!free(p,.37)||hitsDock(p,.38)||busBlock(p,.38))return false;
 for(const auto& stop:localStops){
  P near=p-stop.centre;
  if(FMath::Abs(near|stop.axis)<(stop.roof?2.8:1.14)&&FMath::Abs(near|stop.normal)<.7)return false;
 }
 for(auto& pair:tiles){
  if((pair.Value.origin+P(500.,500.)-p).GetAbsMax()>560.)continue;
  for(auto& road:pair.Value.roads){
   if(road.foot||road.bridge||road.grade>=3)continue;
   P d=road.b-road.a;
   if((road.a+d*project(p,road.a,d)-p).SizeSquared()<FMath::Square(road.w+margin))return false;
  }
 }
 return true;
}
bool cityExit(bool area,int index,const BusCall* board=nullptr){
 if(board&&!board->street())return false;
 TArray<P> busSeed;
 if(board){busSeed.Add(board->point);if(board->leg>=0)busSeed.Add(lines[board->leg].landing(lines[board->leg].a));}
 const TArray<P>& seeds=board?busSeed:area?fieldAreas[index].access:platforms[index].doors;
 if(seeds.IsEmpty())return false;
 P old=here(),point=P::ZeroVector,face=P(1,0);
 bool found=false,parkedHere=false;
 int town=board?board->town:area?-1:platforms[index].town;
 bool before=aerial;
 if((old-seeds[0]).Size()>2300.&&GEngine)GEngine->ForceGarbageCollection(false);
 if(!stream(seeds[0],true)){stream(old,true);return false;}
 // Materialize the nearby shelters, bicycle docks and kerb inventory first.
 // Otherwise the movement probe uses the fixtures from the previous district.
 details(seeds[0]);showKerb(seeds[0]);cycleStands(seeds[0],true);
 // First try a mapped entrance, then sample nearby pavement. Stay on the selected side
 // of the road and keep a full metre of obstruction-free walking room ahead.
 for(double radius:{0.,.7,1.6,2.9,4.6,7.2,10.,15.,21.,30.}){
  for(P seed:seeds){
   for(int j=0;j<(radius==0.?1:12);j++){
    double angle=j*PI/6.;P p=seed+P(cos(angle),sin(angle))*radius;
    if((area&&!fieldAreas[index].contains(p))||!pathAtDoor(p,.14))continue;
    if(!parkedHere){
     aerial=false;
     if(!jump(p,town)){aerial=before;continue;}
     parkedHere=true;car.walking=true;
     details(p);showKerb(p);cycleStands(p);
     if(!pathAtDoor(p,.14))continue;
    }
    for(int k=0;k<12;k++){
     P u(cos(k*PI/6.),sin(k*PI/6.));
     if(!pathAtDoor(p+u*1.45,.045)||!free(p+u*.7,.32)||FMath::Abs(terrain(p+u)-terrain(p))>.56)continue;
     car.x=p.X;car.y=p.Y;car.heading=atan2(u.Y,u.X);car.speed=0.;
     // Use street elevation at surface entrances below an elevated road.
     bool over=false;lastZ=terrain(p)+.137;lastZ=surface(p,over);
     auto doorMotion=car;double height=lastZ,pedal=tripPedal;
     Hongdae::Input walk;walk.drive=1.;
     for(int it=0;it<16;it++)drive(.033,walk);
     bool good=((here()-p)|u)>.93&&free(p,.32)&&!hitsDock(p,.31);
     car=doorMotion;lastZ=height;tripPedal=pedal;
     if(!good)continue;
     point=p;face=u;found=true;break;
    }
    if(found)break;
   }
   if(found)break;
  }
  if(found)break;
 }
 if(!found){
  if(parkedHere)jump(old,-1);else stream(old,true);
  aerial=before;return false;
 }
 car.walking=true;car.x=point.X;car.y=point.Y;car.speed=0.;car.heading=atan2(face.Y,face.X);
 orbit=0.;tilt=.034;first=false;headView=false;hide=false;probedPoint=P(1.e8,1.e8);
 bool deck=false;lastZ=terrain(point)+.137;lastZ=surface(point,deck);locate();pulseRefresh=0.;bustle(0);footfall(0);camera(0);
 flash(board?TEXT("Bus stop    /    ")+board->code():area?fieldAreas[index].label:FString::Printf(TEXT("Line %d    /    Station exit"),platforms[index].line));
 return true;
}
struct CityPaper{
 double k,l,t;
 P focus;double scale;
 CityPaper(double w,double h,P centre,double mag):k(FMath::Min(w/1280.,h/720.)),l((w-1280*k)*.5),t((h-720*k)*.5),focus(centre),scale(mag*.01905){}
 P mapXY(P p)const{return P(435.,364.)+(p-focus)*scale;}
 P cursor(P p)const{return (p-P(l,t))/k;}
};
void cityKeys(APlayerController* pc,double dt){
 auto hit=[pc](FKey k){return pc->WasInputKeyJustPressed(k);};
 auto close=[&](){
  leaveSignals();
  pc->bShowMouseCursor=false;pc->SetInputMode(FInputModeGameOnly());transitMap=leavingCity=coachMap=ferryMap=false;
  probeAt=pollAt=0.;if(onBoat)boatCamera(0.);else camera(0.);
 };
 transitError=FMath::Max(0.,transitError-dt);
 if(hit(EKeys::Escape)||hit(EKeys::M)){close();return;}
 if(leavingCity){
  transitElapsed+=FMath::Min(.12,dt);
  if(transitElapsed>=tripLength()||hit(EKeys::Enter)||hit(EKeys::SpaceBar)){
   if(cityExit(false,arriveStation))close();
   else{leavingCity=false;transitError=3.;}
  }
  return;
 }
 auto swapView=[&](bool bus){
  leaveSignals();
  transitError=0.;
  if(ferryMap&&bus){
   const auto& pier=ferryPiers[focusPier()];
   selectedSheet=pier.bus;selectedCall=pier.stop;
   ferryMap=false;coachMap=true;mapFactor=4.2;metroCentre=selectedBoarding().point;
   sheetTimeout=0.;sheetSearch.Reset();return;
  }
  ferryMap=false;
  if(bus&&!coachMap){selectCoach();return;}
  areaMap=!bus&&!areaMap;coachMap=false;mapFactor=1.;metroCentre=P(0.,1000.);
 };
 auto junctionView=[&](){
  ferryMap=false;
  if(signalMap){leaveSignals();mapFactor=1.;metroCentre=P(0.,1000.);}
  else openSignals();
 };
 auto riverView=[&](){
  if(ferryMap){ferryMap=false;mapFactor=1.;metroCentre=P(0.,1000.);}
  else openFerry(coachMap?selectedBoarding().node:0);
 };
 if(!areaMap&&!coachMap&&!signalMap&&!ferryMap&&(hit(EKeys::I)||hit(EKeys::R))){
  int target=hit(EKeys::R)?recentHall():arriveStation;
  if(visitHall(target)){close();hallCamera();}
  else transitError=2.;
  return;
 }
 if(hit(EKeys::H)){riverView();return;}
 if(hit(EKeys::J)){junctionView();return;}
 if(hit(EKeys::B)){swapView(true);return;}
 if(hit(EKeys::Tab)){swapView(false);return;}
 if(!areaMap&&!coachMap&&!signalMap&&!ferryMap){
  int adjust=int(hit(EKeys::RightBracket))-int(hit(EKeys::LeftBracket));
  if(adjust){
   int shift=pc->IsInputKeyDown(EKeys::LeftShift)||pc->IsInputKeyDown(EKeys::RightShift)?1440:15;
   replayMinute=(replayMinute+adjust*shift+525600)%525600;planCity();
  }
 }
 int mapStep=int(hit(EKeys::Down)||(!coachMap&&!ferryMap&&hit(EKeys::S)))-int(hit(EKeys::Up)||(!coachMap&&!ferryMap&&hit(EKeys::W)));
 int across=int(hit(EKeys::Right)||(!coachMap&&hit(EKeys::D)))-int(hit(EKeys::Left)||(!coachMap&&hit(EKeys::A)));
 if(ferryMap){
  if(!ferryMoving){
   if(across)setPier((ferry.from+across+8)%8,true);
   if(mapStep)setPier((ferry.to+mapStep+8)%8,false);
   int delta=int(hit(EKeys::RightBracket))-int(hit(EKeys::LeftBracket));
   if(delta){ferry.run=(ferry.run+delta+8)%8;restartFerry();}
  }
 }else if(signalMap){
  browseSites(pc,mapStep,across,dt);
 }else if(coachMap){
  browseCoaches(pc,mapStep,across,dt);
 }else if(areaMap){
  if(mapStep||across){zoneChoice=(zoneChoice+mapStep+across*10+fieldAreas.Num())%fieldAreas.Num();transitError=0.;}
 }else if(mapStep||across){
  if(across){
   railDistrict=(railDistrict+25+across)%25;
   arriveStation=closestPlatform(stops[railDistrict].point,railDistrict);
  }else for(int i=0;i<platforms.Num();i++){
   arriveStation=(arriveStation+platforms.Num()+mapStep)%platforms.Num();
   if(platforms[arriveStation].town==railDistrict)break;
  }
  planCity();
 }
 bool activate=false;
 if(hit(EKeys::LeftMouseButton)){
  int w=0,h=0;pc->GetViewportSize(w,h);float x=0,y=0;
  CityPaper paper(w,h,metroCentre,mapFactor);
  if(pc->GetMousePosition(x,y)){
   P cursor=paper.cursor(P(x,y));
   if(cursor.X>=885.&&cursor.X<=1229.&&cursor.Y>=569.&&cursor.Y<=631.)activate=true;
   if(cursor.Y>=10.&&cursor.Y<56.&&cursor.X>=1140.){close();return;}
   if(cursor.Y>=10.&&cursor.Y<56.&&cursor.X>=708.&&cursor.X<860.){junctionView();return;}
   if(signalMap&&cursor.X>=598.&&cursor.X<=828.&&cursor.Y>=614.&&cursor.Y<=653.){
    if(siteFilter==3)siteFilter=0;else tourPick(monitored[chosenSite].district);
    return;
   }
   if(signalMap&&cursor.X>=885.&&cursor.X<1229.&&cursor.Y>=322.&&cursor.Y<=429.&&!monitored[chosenSite].speedLinks.IsEmpty()){
    siteHour=siteHour/24*24+FMath::Clamp(int((cursor.X-885.)*24./344.),0,23);
   }
   if(cursor.Y>=10.&&cursor.Y<56.&&cursor.X>=860.&&cursor.X<1135.){swapView(cursor.X>=1015.);return;}
   if(cursor.Y>=10.&&cursor.Y<56.&&cursor.X>=534.&&cursor.X<704.){riverView();return;}
   if(ferryMap&&!ferryMoving){
    double closest=23.;
    for(int i=0;i<8;i++){
     double distance=(paper.mapXY(ferryPiers[i].point)-cursor).Size();
     if(distance<closest){setPier(i,pc->IsInputKeyDown(EKeys::LeftShift)||pc->IsInputKeyDown(EKeys::RightShift));return;}
     if(cursor.X>=885.&&cursor.X<1229.&&cursor.Y>=204+i*30&&cursor.Y<234+i*30){
      setPier(i,pc->IsInputKeyDown(EKeys::LeftShift)||pc->IsInputKeyDown(EKeys::RightShift));return;
     }
    }
   }
   double best=23.*23.;int stopPick=-1;
   if(!ferryMap&&cursor.X<=845.&&cursor.X>=25.&&cursor.Y>61.&&cursor.Y<662.){
    for(int i=0;i<(signalMap?monitored.Num():coachMap?routeCard().calls.Num():areaMap?fieldAreas.Num():platforms.Num());i++){
     if(signalMap&&!allowedPin(i))continue;
     P site=signalMap?monitored[i].centre:coachMap?routeCard().calls[i].point:areaMap?fieldAreas[i].centre:platforms[i].point;
     if(!signalMap&&!coachMap&&!areaMap&&platforms[i].town<0)continue;
     double cost=(paper.mapXY(site)-cursor).SizeSquared();
     if(cost<best){best=cost;stopPick=i;}
    }
    if(stopPick>=0){
     if(signalMap){junctionDigits.Reset();pickPin(stopPick);}
     else if(coachMap)selectedCall=stopPick;
     else if(areaMap)zoneChoice=stopPick;
     else{arriveStation=stopPick;railDistrict=platforms[stopPick].town;planCity();}
     transitError=0.;
    }
   }
  }
 }
 if(ferryMap){
  if(!ferryMoving&&hit(EKeys::V)){
   if(launchAtPier(focusPier(),ferryArrived?-ferry.direction():ferry.direction()))close();else transitError=3.;
  }else if(!ferryMoving&&hit(EKeys::W)){
   if(cityExit(false,0,&pierBus(focusPier())))close();else transitError=3.;
  }else ferryTick(FMath::Min(.12,dt),activate||hit(EKeys::Enter)||hit(EKeys::SpaceBar));
  return;
 }
 int zoom=int(hit(EKeys::MouseScrollUp)||hit(EKeys::Equals))-int(hit(EKeys::MouseScrollDown)||hit(EKeys::Hyphen));
 if(zoom)mapFactor=FMath::Clamp(mapFactor*FMath::Pow(1.7,zoom),1.,(coachMap||signalMap)?18.:9.);
 metroCentre=mapFactor>1.01?cityAim():P(0.,1000.);
 if(signalMap){
  if(activate||hit(EKeys::Enter)||hit(EKeys::SpaceBar)){
   if(driveToPin())close();else transitError=2.;
  }
  return;
 }
 if(coachMap&&(activate||hit(EKeys::Enter)||hit(EKeys::SpaceBar)||hit(EKeys::W)||hit(EKeys::D))){
  const auto& target=selectedBoarding();bool driveMode=hit(EKeys::D);
  if(target.terminal()){openFerry(target.node);return;}
  if(target.waypoint()){
   if(!advanceToStreet())transitError=1.5;
   return;
  }
  if(driveMode&&target.leg<0){transitError=1.5;return;}
  bool ok=target.leg<0||hit(EKeys::W)?cityExit(false,0,&target):driveMode?startDuty(target.leg):waitBus(target.leg);
  if(ok)close();else transitError=2.;
  return;
 }
 if(activate||hit(EKeys::Enter)||hit(EKeys::SpaceBar)){
  if(areaMap){if(cityExit(true,zoneChoice))close();else transitError=3.;}
  else if(!cityPlan.IsEmpty()&&platforms[arriveStation].town>=0){leavingCity=true;transitElapsed=0.;}
 }
}
