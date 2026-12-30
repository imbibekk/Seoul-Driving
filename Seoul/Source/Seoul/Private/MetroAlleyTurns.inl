// Opt-in offline survey inside FMetroScene. Search the space of *steering
// targets*, with exactly the production vehicle, steering and collision
// geometry. This never moves a player, widens a lane or waives a collision.
struct AlleyTest {int a,b,origin;};
TArray<AlleyTest> alleyTests;
bool beginAlleyTests(){
 FString surveyFocus;
 FParse::Value(FCommandLine::Get(),TEXT("TestTurns="),surveyFocus);
 TArray<FString> parts;surveyFocus.ParseIntoArray(parts,TEXT("+"));
 TSet<int> include;
 for(const auto& part:parts)include.Add(FCString::Atoi(*part));
 std::unordered_map<uint64_t,int> cases;
 for(int k=0;k<int(pilotCatalog.points.size());++k){
  const auto ids=pilotPlan->route(pilotCatalog.points[k].road);
  for(int j=1;j<int(ids.size());++j){
   int a=ids[j-1],b=ids[j];
   if(!include.IsEmpty()&&!include.Contains(a))continue;
   if(!SeoulAlleys::converted(network.links[a])&&!SeoulAlleys::converted(network.links[b]))continue;
   if(!pilotRules.turn(network,a,b))return false;
   const auto key=SeoulPilot::pairId(a,b);
   if(cases.emplace(key,k).second)alleyTests.Add({a,b,k});
  }
 }
 alleyTests.Sort([](auto a,auto b){return a.a<b.a||(a.a==b.a&&a.b<b.b);});
 pilotFleet=true;car.walking=false;
 pilotClock=FPlatformTime::Seconds();
 return !alleyTests.IsEmpty();
}
bool testAlley(const AlleyTest& test){
 const int a=test.a,b=test.b;
 const auto& in=network.links[a];const auto& out=network.links[b];
 const auto vertex=network.nodes[in.b].p;
 if(!pilotStream(pt(vertex)))return false;
 const auto from=pilotCatalog.points[test.origin].road;
 const auto ids=pilotPlan->route(from);
 int at=1;
 while(at<int(ids.size())&&(ids[at-1]!=a||ids[at]!=b))at++;
 if(at==int(ids.size()))return false;
 // Retain neighbouring joins, even when the street between turns is short.
 int surveyFirst=at,surveyLast=at;
 double entry=0.,exit=0.;
 while(surveyFirst>0&&entry<45.){--surveyFirst;entry+=network.links[ids[surveyFirst]].len-(surveyFirst==0?from.s:0.);}
 while(surveyLast<int(ids.size())&&exit<45.){exit+=surveyLast+1==int(ids.size())?pilotPlan->end.s:network.links[ids[surveyLast]].len;++surveyLast;}
 std::vector<int> route(ids.begin()+surveyFirst,ids.begin()+surveyLast);
 const double start=(surveyFirst==0?from.s:0.)+std::max(0.,entry-45.);
 const double finish=(surveyLast==int(ids.size())?pilotPlan->end.s:network.links[route.back()].len)-std::max(0.,exit-45.);
 struct Trial{double score=-10.,x=0.,y=0.,reserve=-1.,error=0.,unsupported=0.;};
 auto grade=[&](double x,double y){
  gps=pilotRules.trace(network,route,start,finish);
  Trial t;t.x=x;t.y=y;
  if(gps.track.size()<2)return t;
  const double middle=gps.nearest(vertex).s;
  const double low=std::max(0.,middle-18.),high=std::min(middle+18.,gps.length());
  constexpr double pad[]={0.,.04,.09,.15,.22,.30,.39,.49};
  int rating=7;
  double checked=0.,outside=0.;
  auto surveyCheck=[&](SeoulRoads::XY position,SeoulRoads::XY axis,double s){
   const auto p=pt(position),n=pt(axis)*1.49;
   const double h=terrain(p)+.137;
   while(rating>=0&&(!roadClear(p,.92+pad[rating],h,false)||
    !roadClear(p+n,.85+pad[rating],h,false)||!roadClear(p-n,.85+pad[rating],h,false)))--rating;
   if(rating<0)return false;
   checked++;
   if(!laneRoomForCrawl(position,s))outside++;
   return true;
  };
  for(double s=low;s<=high;s+=.23)if(!surveyCheck(gps.at(s).p,gps.heading(s),s))return t;
  SeoulPilot::Controller driver;driver.begin(network,gps);
  driver.s=std::max(0.,middle-26.);
  Hongdae::Motion m;m.metropolitan=true;
  const auto p=gps.at(driver.s).p,fwd=driver.s>.1?gps.heading(driver.s):network.dir(route.front());
  m.x=p.x;m.y=p.y;m.heading=std::atan2(fwd.y,fwd.x);m.speed=driver.s>.1?5.:0.;
  for(int n=0;n<360;n++){
   auto keys=driver.command(m,gps,{},.075);
   if(driver.offPath||driver.peak>1.8)return t;
   if(driver.s>=low&&!surveyCheck({m.x,m.y},{std::cos(m.heading),std::sin(m.heading)},driver.s))return t;
   if(driver.s>high||driver.arrived)break;
   CityFleet::tune(0,m,keys);
   m.Step(.075,keys,[](double,double){return true;});
  }
  if(!driver.arrived&&driver.s<high)return t;
  t.reserve=pad[rating];t.error=driver.peak;t.unsupported=outside/std::max(1.,checked);
  t.score=t.reserve-.025*(x*x+y*y)-.13*t.error-4.*t.unsupported;
  return t;
 };
 auto surveyCurrent=grade(0.,0.);
 ++bendPairs;
 const auto key=SeoulPilot::pairId(a,b);
 if(surveyCurrent.reserve>=.09)return true;
 const auto old=pilotRules.cornerShift.extract(key);
 const auto lead=pilotRules.cornerLead.extract(key);
 const auto fitted=pilotRules.cornerFit.extract(key);
 Trial best=surveyCurrent;
 for(int i=-10;i<=10;++i)for(int j=-10;j<=10;++j){
  if(i*i+j*j>144)continue;
  const double x=.2*i,y=.2*j;
  pilotRules.cornerFit[key]={x,y};
  auto t=grade(x,y);
  if(t.score>best.score)best=t;
 }
 pilotRules.cornerFit.erase(key);
 if(old)pilotRules.cornerShift[key]=old.mapped();
 if(lead)pilotRules.cornerLead[key]=lead.mapped();
 if(fitted)pilotRules.cornerFit[key]=fitted.mapped();
 if(best.reserve<0)++bendFailures;
 if(best.score>surveyCurrent.score)++bendFit;
 UE_LOG(LogTemp,Display,TEXT("ALLEY_TURN %d %d %llu %llu %d %.2f %.2f %.2f %.2f %.3f %.3f %.2f"),a,b,
  (unsigned long long)in.way,(unsigned long long)out.way,test.origin,surveyCurrent.reserve,
  best.x,best.y,best.reserve,best.error,best.unsupported,old?old.mapped():0.);
 return true;
}
void measureAlleyTurns(){
 if(!stage){
  if(!beginAlleyTests()){UE_LOG(LogTemp,Error,TEXT("ALLEY_FAIL load"));stage=99;FPlatformMisc::RequestExit(false);return;}
  stage=1;
 }
 for(int n=0;n<24&&pilotCursor<alleyTests.Num();++n){
  if(!testAlley(alleyTests[pilotCursor++])){
   UE_LOG(LogTemp,Error,TEXT("ALLEY_FAIL test %d"),pilotCursor-1);
   stage=99;FPlatformMisc::RequestExit(false);return;
  }
 }
 if(pilotCursor>=alleyTests.Num()){
  UE_LOG(LogTemp,Display,TEXT("ALLEY_RESULT pairs=%d fit=%d held=%d seconds=%.2f"),bendPairs,bendFit,bendFailures,FPlatformTime::Seconds()-pilotClock);
  stage=99;FPlatformMisc::RequestExit(false);
 }
}
