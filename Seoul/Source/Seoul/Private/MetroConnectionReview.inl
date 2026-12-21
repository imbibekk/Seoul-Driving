// End-to-end checks use the same streamed city, GPS and collision callbacks as
// normal play. The driver supplies accelerator, steering and brake only. Isolate
// the static road test from other vehicles, then check traffic in the views.
bool connectionReview=false,connectionViews=false;
int roadCase=0,roadStep=0,roadHalt=0,roadSeams=0;
double measuredTrip=0,routeMetres=0,nextLog=0,worstGradeStep=0,worstLateral=0;
P roadEnd,roadStream;
int roadKinds=0,gradedFrames=0;
void connectionError(const TCHAR* why){
 auto h=layerAt(here(),lastZ,3.,3.);
 UE_LOG(LogTemp,Error,TEXT("CONNECTION_ERROR %s route %d tick %d metres %.2f vehicle %.3f %.3f %.3f angle %.4f terrain %.3f strip %d lateral %.3f gap %.3f"),
   why,roadCase,roadStep,gpsS,car.x,car.y,lastZ,car.heading,terrain(here()),h.strip,h.lateral,h.road?h.half-h.distance:-1.);
 for(double s:{-1.49,0.,1.49}){
  P at=here()+P(cos(car.heading),sin(car.heading))*(s+.12);
  bool deck=false;double z=surface(at,deck);
  UE_LOG(LogTemp,Display,TEXT("ROAD_OBSTACLE %.2f %.2f z %.3f ground %.3f free %d deck %d clear %d island %d dock %d"),at.X,at.Y,z,terrain(at),
   int(free(at,.9)),int(deck),int(roadClear(at,.9,lastZ,deck)),int(islandOverlap(at,1.49,P(cos(car.heading),sin(car.heading)))),int(hitsDock(at,.89)));
 }
 stage=99;FPlatformMisc::RequestExit(false);
}
bool connectionSetup(int n){
 if(n<3)return westStart(n==1,n==2);
 bool rail=n>=5,reverse=n%2==0;
 auto stripId=[&](uint64 way){
  for(int i=0;i<int(levels.strips.size());++i)if(levels.strips[i].way==way)return i;
  return -1;
 };
 int from=stripId(rail?1495371406:reverse?142077711:37399752);
 int to=stripId(rail?1495371406:reverse?37399752:142077711);
 if(from<0||to<0)return false;
 auto insideLane=[&](int i,bool end){
  const auto& strip=levels.strips[i];
  const auto& v=strip.samples[(end!=reverse)?strip.samples.size()-2:1];
  return v.p+v.n*((reverse?-1.:1.)*strip.half*(rail?.75:.50));
 };
 auto xy0=insideLane(from,false),xy1=insideLane(to,true);
 const auto& r=levels.strips[from];
 auto v0=r.samples[reverse?r.samples.size()-2:1];
 XY dir{v0.n.y,-v0.n.x};if(reverse)dir=dir*(-1.);
 if(rail){
  xy0=reverse?XY{-3235.77,1573.21}:XY{-3225.,1634.};
  xy1=reverse?XY{-3235.3,1636.}:XY{-3231.,1554.};
 }
 if(!jump(pt(xy0),-1))return false;
 car.x=xy0.x;car.y=xy0.y;car.heading=atan2(dir.y,dir.x);lastZ=(rail?terrain(here()):v0.z)+.137;
 headView=false;first=false;aerial=false;orbit=tilt=0.;showKeys=false;
 bool deck=false;lastZ=surface(here(),deck);locate();readLimit();camera(0);
 if(!guide(pt(xy1),rail?TEXT("Sinchon"):TEXT("Jungang")))return false;
 return gps.length()<(rail?95.:280.);
}
void connectionCheck(){
 if(stage==99)return;
 if(!stage){
  if(!roadCase)FParse::Value(FCommandLine::Get(),TEXT("RoadCase="),roadCase);
  if(roadCase<0||roadCase>6||!connectionSetup(roadCase)){connectionError(TEXT("start"));return;}
  pulseHour(3056);roadStep=roadHalt=roadSeams=roadKinds=gradedFrames=0;nextLog=measuredTrip=worstGradeStep=worstLateral=0;
  routeMetres=gps.length();roadEnd=marker();roadStream=here();
  UE_LOG(LogTemp,Display,TEXT("ROAD_BEGIN %d %.2f %.2f %.2f %.2f %.2f"),roadCase,car.x,car.y,roadEnd.X,roadEnd.Y,routeMetres);
  for(const auto& node:gps.track){
   if(network.links[node.id].flags&SeoulRoads::Network::busOnlyFlag){connectionError(TEXT("bus-only lane"));return;}
  }
  stage=1;
 }
 for(int j=0;j<145;j++){
  ++roadStep;
  if((here()-roadStream).SizeSquared()>16.*16.){
   if(!stream(here())){connectionError(TEXT("stream"));return;}
   roadStream=here();
  }
  auto near=gps.nearest(xy(here()),FMath::Max(0.,gpsS-8.),gpsS+27.);
  if(near.id<0||near.score>10.*10.){connectionError(TEXT("off route"));return;}
  worstLateral=FMath::Max(worstLateral,sqrt(near.score));
  double v=car.speed,at=near.s;
  double horizon=FMath::Clamp(4.3+v*.49,5.5,10.);
  auto aim=pt(gps.at(at+horizon).p)-here();
  P u(cos(car.heading),sin(car.heading));
  double curvature=2.*cross(u,aim)/FMath::Max(1.,aim.SizeSquared());
  double maxAngle=FMath::Min(.52,atan(car.wheelbase*car.lateralLimit/FMath::Max(1.,v*v)));
  double steer=FMath::Clamp(atan(curvature*car.wheelbase)/maxAngle,-1.,1.);
  double speed=11.9;
  for(double f=0.;f<=26.;f+=3.){
   double cosine=gps.heading(at+f).dot(gps.heading(at+f+6.));
   double intensity=FMath::Sqrt(FMath::Max(0.,2.-2.*cosine))/6.;
   if(intensity>.008)speed=FMath::Min(speed,sqrt(3.8/intensity+f*6.));
  }
  speed=FMath::Max(3.85,speed);
  Hongdae::Input keys;keys.turn=steer;keys.drive=FMath::Clamp((speed-v)*.8,0.,1.);keys.brake=v>speed+1.;
  P old=here();double prev=lastZ;
  drive(.04,keys);
  if(cell(here())!=cell(old))++roadSeams;
  auto layer=layerAt(here(),lastZ);
  if(layer.road){
   roadKinds|=1<<layer.road->kind;++gradedFrames;
   if(layer.road->covered()&&!layer.inside(.79)){connectionError(TEXT("clearance"));return;}
  }
  double delta=(here()-old).Size();measuredTrip+=delta;
  if(delta<.0001)++roadHalt;else roadHalt=0;
  if(roadHalt>20||roadStep>31000){connectionError(TEXT("stopped"));return;}
  worstGradeStep=FMath::Max(worstGradeStep,FMath::Abs(lastZ-prev));
  if(measuredTrip>=nextLog){
   UE_LOG(LogTemp,Display,TEXT("ROAD_AT %d %.2f %.3f %.3f %.3f %.3f %.3f %d %d"),roadCase,measuredTrip,car.x,car.y,lastZ,terrain(here()),car.speed,layer.strip,gps.at(at).id);
   nextLog+=4.;
  }
  navigator(.04);
  if(!routing()){
   if((here()-roadEnd).Size()>13.1||measuredTrip<routeMetres*.94-14.||worstGradeStep>.3){connectionError(TEXT("arrival"));return;}
   if(roadCase<3&&((roadKinds&7)!=7||gradedFrames<300||roadSeams<5)){connectionError(TEXT("coverage"));return;}
   if(roadCase>=3&&!(roadKinds&(1<<(roadCase<5?3:4)))){connectionError(TEXT("underpass"));return;}
   UE_LOG(LogTemp,Display,TEXT("ROAD_FINISH %d gps %.2f drove %.2f goal %.2f vertical %.4f lateral %.2f seams %d kinds %d graded %d ticks %d"),
    roadCase,routeMetres,measuredTrip,(here()-roadEnd).Size(),worstGradeStep,worstLateral,roadSeams,roadKinds,gradedFrames,roadStep);
   if(++roadCase==7||FParse::Param(FCommandLine::Get(),TEXT("OneDrive"))){
    UE_LOG(LogTemp,Display,TEXT("CONNECTION_END %s"),*review);stage=99;FPlatformMisc::RequestExit(false);return;
   }
   stage=0;return;
  }
 }
}
// Fixed camera stations are for visual inspection only. They do not contribute
// to the odometer above. Count traffic that moves on grade-separated sections.
int viewIndex=-1,lastView=-1,viewRoute=-1;
double trafficOnGrade=0.;
// Measure the whole covered road, including the ungraded ends beyond
// strip 383. The route planner deliberately never sends public traffic here.
bool accessPoint(double at,P& point,P& direction,double& z)const{
 using namespace SeoulRoads::Venezia;
 if(at<0.)return false;
 for(size_t j=0;j<std::size(links);++j){
  const auto& e=network.links[links[j]];
  if(at<=e.len){
   auto a=network.nodes[e.a].p;
   auto axis=(network.nodes[e.b].p-a).unit();
   point=planar(a+axis*at);direction=planar(axis);
   z=network.zAt(links[j],at)+.137;
   return true;
  }
  at-=e.len;
 }
 return false;
}
// Sample the actual tile line in both directions, including every
// subdivision of the access bridge. Physical clearance is checked at
// the centre and both wheel tracks. Keep the upper aisles out of
// public route planning, even though the renderer follows their slope.
bool checkTerminal(){
 using namespace SeoulRoads::Terminal;
 if(!stream(pt(meshes[0].a),true))return false;
 int rampPoints=0,bad=0,sections=0;
 double worst=0.;
 for(auto& mesh:meshes){
  double za=network.nodes[mesh.from].z,zb=network.nodes[mesh.to].z;
  P a=pt(mesh.a),b=pt(mesh.b),d=b-a;
  int steps=FMath::Max(2,FMath::CeilToInt(d.Size()/.55));
  int segmentErrors=0;
  for(int side:{-1,1}){
   P heading=d.GetSafeNormal()*side;
   P across(-heading.Y,heading.X);
   lastZ=(side>0?za:zb)+.137;
   for(int i=0;i<=steps;i++){
    double at=double(side>0?i:steps-i)/steps;
    P p=a+d*at;
    bool deck=false;
    double actual=surface(p,deck);
    double expected=FMath::Lerp(za,zb,at)+.137;
    double gap=FMath::Abs(actual-expected);
    worst=FMath::Max(worst,gap);
    bool bodyClear=roadClear(p,.90,actual,deck),clear=bodyClear;
    for(double track:{-.78,.78}){
     bool wheel=false;
     double road=surface(p+across*track,wheel);
     clear=clear&&FMath::Abs(road-actual)<.24;
    }
    if(gap>.08||!clear){
     ++bad;
     if(segmentErrors++<2)UE_LOG(LogTemp,Error,TEXT("ROAD_BAD_TERMINAL %d %d %.2f %.3f %.3f deck=%d free=%d body=%d"),mesh.road,mesh.segment,at,actual,expected,int(deck),int(clear),int(bodyClear));
    }
    ++rampPoints;lastZ=actual;
   }
  }
  ++sections;
 }
 UE_LOG(LogTemp,Display,TEXT("ROAD_TERMINAL %d segments %d positions %d blocked %.3f peak"),sections,rampPoints,bad,worst);
 return sections==43&&bad==0;
}
bool checkAccess(){
 int failures=0,steps=0;
 for(int i=0;i<=652;i++){
  P point,heading;double known;
  if(!accessPoint(i*.5,point,heading,known)){
   UE_LOG(LogTemp,Error,TEXT("ROAD_ACCESS_SAMPLE %.2f"),i*.5);
   return false;
  }
  if(!i&&!stream(point,true)){
   UE_LOG(LogTemp,Error,TEXT("ROAD_ACCESS_STREAM %.3f %.3f"),point.X,point.Y);
   return false;
  }
  lastZ=known;bool deck=false;
  double z=surface(point,deck);
  for(double offset:{-1.49,0.,1.49}){
   P q=point+heading*offset;
   if(!roadClear(q,offset==0.?.92:.85,z,deck)){
    if(failures++<8)UE_LOG(LogTemp,Display,TEXT("ROAD_BAD_ACCESS %.2f %.3f %.3f %.2f %d"),i*.5,q.X,q.Y,z,int(deck));
   }
  }
  ++steps;
 }
 UE_LOG(LogTemp,Display,TEXT("ROAD_ACCESS %d positions %d contacts %d blocked"),steps,steps*3,failures);
 return failures==0;
}
void connectionShots(){
 if(stage==99||FScreenshotRequest::IsScreenshotRequested())return;
 // Route 8 uses the fraction along a directed link and its source way.
 // These camera stations exercise the mapped road with no path rewriting.
 struct RoadView{int route;double station;const TCHAR* title;int link=-1;uint64_t way=0;};
 static const RoadView views[]={
  {0,0,TEXT("Plaza")},{0,65,TEXT("Junction")},{0,360,TEXT("SajikRo")},
  {0,1090,TEXT("SajikSplit")},{0,1215,TEXT("Sajik")},{0,1315,TEXT("Arch")},
  {0,1377,TEXT("SajikExit")},{0,1485,TEXT("Tongil")},{0,1680,TEXT("Hyeonjeo")},
  {0,1926,TEXT("Merge")},{0,2190,TEXT("Geumhwa")},{0,2239,TEXT("WestPortal")},
  {0,2465,TEXT("GeumhwaInside")},{0,2810,TEXT("Valley")},{0,2943,TEXT("BongwonFork")},
  {0,3082,TEXT("Bongwon")},{0,3300,TEXT("Seongsan")},{0,3509,TEXT("Landing")},
  {0,3995,TEXT("Sinchon")},{0,-54,TEXT("Yonsei")},
  {1,0,TEXT("Return")},{1,1300,TEXT("EastRamp")},{1,1530,TEXT("EastPortal")},
  {1,2580,TEXT("EastDeck")},{1,2950,TEXT("NewSajik")},{1,-72,TEXT("Palace")},
  {3,1,TEXT("Underpass")},{3,45,TEXT("Ramp")},{3,104,TEXT("UnderPlaza")},
  {3,165,TEXT("UnderpassExit")},{4,7,TEXT("UpperStreet")},{5,1,TEXT("Rail")},
  {7,2,TEXT("CoveredEntry")},{7,15,TEXT("CoveredPortal")},{7,62,TEXT("CoveredLane")},
  {7,202,TEXT("CoveredLower")},{7,301,TEXT("CoveredExit")},
  {8,0.25,TEXT("JongnoMarket"),416440,238535896},
  {8,0.11,TEXT("SeokgwanApproach"),631589,379747415},
  {8,0.45,TEXT("Nuwon"),557845,382009814},
  {8,0.2,TEXT("RailRoof"),623753,519907023},
  {8,0.5,TEXT("ParkingAccess"),647395,633149411},
  {8,0.01,TEXT("RailUnderpass"),78655,645881639},
  {8,0.45,TEXT("Nohae"),587773,712243710},
  {8,0.4,TEXT("SanggyeUnder"),589066,712243712},
  {8,0.25,TEXT("SanggyeExit"),588847,712243717},
  {8,0.4,TEXT("SanggyeBend"),587963,712243719},
  {8,0.05,TEXT("Wolgye"),604574,712245634},
  {8,0.05,TEXT("ExpressTerminal"),427641,715692652},
  {8,0.1,TEXT("AirportApproach"),61855,855898990},
  {8,0.28,TEXT("SanggyeStation"),657724,914196456},
  {8,0.4,TEXT("SanggyeLower"),624906,982150248},
  {8,0.25,TEXT("SanggyeJoin"),624382,982150250},
  {8,0.3,TEXT("SanggyeSplit"),657735,982150251},
  {8,0.1,TEXT("NohaeStation"),570249,1130868966},
  {8,0.12,TEXT("Dongbu"),555758,1208256717},
  {8,0.5,TEXT("NuwonRoof"),557859,1441898598},
  {8,0.5,TEXT("AirportTerminal"),62930,855898990},
  {8,0.4,TEXT("RailUnderpassReturn"),78664,645881639},
  {8,0.59,TEXT("TerminalLane"),427641,715692652},
  {8,0.87,TEXT("DeongneungQueue"),447426,1042497009},
  {8,0.05,TEXT("CheonhoMerge"),570891,183521199},
  {8,0.22,TEXT("Noksapyeong"),396169,37402815},
  {8,0.25,TEXT("Dongil"),589190,37399899},
  {8,0.18,TEXT("Samcheong"),286659,551184628},
  {8,0.3,TEXT("Bulgwang"),138699,516137122},
  {8,0.45,TEXT("Seolleung"),582962,210328491},
  {8,0.18,TEXT("Bogwang"),396340,37400823},
  {8,0.25,TEXT("Garak"),325116,391710900},
  {8,0.45,TEXT("Jungnang"),633092,482218023},
  {8,0.360,TEXT("EunpyeongIn"),712804,97937000},
  {8,0.360,TEXT("EunpyeongBack"),712865,97937000},
  {8,0.360,TEXT("GongneungIn"),712962,199637113},
  {8,0.360,TEXT("GongneungBack"),713003,199637113},
  {8,0.360,TEXT("OpaesanIn"),713208,380240545},
  {8,0.360,TEXT("OpaesanBack"),713377,380240545},
  {8,0.360,TEXT("DongbuRailIn"),713580,414842971},
  {8,0.360,TEXT("DongbuRailBack"),713617,414842971},
  {8,0.360,TEXT("JungnangRailIn"),713660,468219628},
  {8,0.360,TEXT("JungnangRailBack"),713665,468219628},
  {8,0.360,TEXT("SolsaemIn"),713702,536369056},
  {8,0.360,TEXT("SolsaemBack"),713733,536369056},
  {8,0.360,TEXT("GungdongIn"),713790,776660278},
  {8,0.360,TEXT("GungdongBack"),713815,776660278},
  {8,0.360,TEXT("SeokgwanIn"),713868,801008454},
  {8,0.360,TEXT("SeokgwanBack"),713895,801008454},
  {8,0.070,TEXT("WestRoofEntry"),232137,37402343},
  {8,0.720,TEXT("WestRoofPortal"),232137,37402343},
  {8,0.490,TEXT("WestRoofReturn"),232139,37402343},
  {8,0.160,TEXT("WestRoofOutside"),232741,378948426},
  {8,0.230,TEXT("SolsaemGrade0"),411627,380312333},
  {8,0.230,TEXT("SolsaemGrade1"),411629,380312333},
  {8,0.230,TEXT("SeokgwanSlope0"),630682,379747415},
  {8,0.31,TEXT("JungnangNorth"),629023,468219629},
  {8,0.08,TEXT("JungnangSouth"),630000,1077846892},
  {8,0.360,TEXT("Bore51ParkTrail"),693460,370736544},
  {8,0.360,TEXT("Bore52ParkTrail"),693478,381941448},
  {8,0.360,TEXT("Bore55ParkTrail"),693548,469280634},
  {8,0.360,TEXT("Bore57ParkTrail"),693594,522941410},
  {8,0.360,TEXT("Bore62Boulevard"),693301,554727794},
  {8,0.360,TEXT("Bore62ParkTrail"),693783,554727794},
  {8,0.360,TEXT("Bore64ParkTrail"),693832,590233055},
  {8,0.360,TEXT("Bore65ParkTrail"),693864,590233099},
  {8,0.360,TEXT("Bore69ParkTrail"),693312,1122019323},
  {8,0.360,TEXT("Bore160PavementField"),705147,204146817},
  {8,0.360,TEXT("Bore424SeoulFront"),713070,380240545},
  {8,0.360,TEXT("Bore425Boulevard"),713632,414842971},
  {8,0.360,TEXT("Bore425Heritage"),713560,414842971},
  {8,0.35,TEXT("TerminalAscent"),428191,715692653},
  {8,0.35,TEXT("TerminalCrest"),428202,715692653},
  {8,0.35,TEXT("TerminalBays"),427566,356129685},
  {8,0.35,TEXT("TerminalOffices"),427582,356129687},
  {8,0.35,TEXT("RampBanpo"),713938,97847425},
  {8,0.35,TEXT("RampGonghang"),713949,204261526},
  {8,0.35,TEXT("RampAnyangcheon"),713951,204261534},
  {8,0.35,TEXT("RampYeonhui"),713955,219137020},
  {8,0.35,TEXT("RampJeongneung"),713962,380851174},
  {8,0.35,TEXT("RampSowol"),713974,428544127},
  {8,0.35,TEXT("RampGuro"),713980,554600454},
  {8,0.35,TEXT("RampJinhwang"),713930,908313111},
  {8,0.35,TEXT("RampSinjeong"),713988,910060853},
  {8,0.35,TEXT("RampDorimcheon"),714002,911166322},
  {8,0.35,TEXT("RampSanggye"),714011,982150253},
  {8,0.35,TEXT("YangjaeSplit"),704333,481002249}
 };
 if(viewIndex<0){
  viewIndex=0;lastView=int(UE_ARRAY_COUNT(views))-1;
  FParse::Value(FCommandLine::Get(),TEXT("FirstView="),viewIndex);
  FParse::Value(FCommandLine::Get(),TEXT("LastView="),lastView);
  if(viewIndex<0||viewIndex>lastView||lastView>=int(UE_ARRAY_COUNT(views))){connectionError(TEXT("view index"));return;}
 }
 if(stage==2){
  if(++viewIndex>lastView){
   UE_LOG(LogTemp,Display,TEXT("CONNECTION_VIEWS %.2f %s"),trafficOnGrade,*review);
   stage=99;FPlatformMisc::RequestExit(false);return;
  }
  stage=0;
 }
 auto v=views[viewIndex];
 if(!stage){
  if(v.route!=viewRoute){
   if(v.route>=7)clearRoute();
   else if(!connectionSetup(v.route)){connectionError(TEXT("view setup"));return;}
   int hour=3056;FParse::Value(FCommandLine::Get(),TEXT("ViewHour="),hour);pulseHour(hour);
   viewRoute=v.route;
  }
  if(v.route>=7){
   P point,direction;
   if(v.route==7){
    if(!accessPoint(v.station,point,direction,lastZ)){connectionError(TEXT("covered position"));return;}
   }else{
    if(v.link<0||v.link>=int(network.links.size())||network.links[v.link].way!=v.way||
       !(v.station>=0.&&v.station<=1.)){connectionError(TEXT("camera link"));return;}
    const double s=v.station*network.links[v.link].len;
    point=planar(network.laneAt(v.link,s));direction=planar(network.dir(v.link));
    lastZ=network.zAt(v.link,s)+.137;
   }
   car.x=point.X;car.y=point.Y;car.heading=atan2(direction.Y,direction.X);
   headView=false;first=false;aerial=false;orbit=tilt=0.;
   if(!stream(here(),true)){connectionError(TEXT("covered view stream"));return;}
   bool deck=false;lastZ=surface(here(),deck);locate();readLimit();
  }else gpsS=FMath::Clamp(v.station>=0?v.station:gps.length()+v.station,0.,gps.length()-1.);
  if(v.route<7&&v.station!=0.){
   auto point=gps.at(gpsS);auto ahead=gps.heading(gpsS);
   car.x=point.p.x;car.y=point.p.y;car.heading=atan2(ahead.y,ahead.x);
   if(!stream(here(),true)){connectionError(TEXT("view stream"));return;}
   lastZ=point.z+.137;bool deck=false;
   lastZ=surface(here(),deck);locate();readLimit();
  }
  for(auto& m:traffic)m.retire();
  resetZebras();resetPeople();refill=0;generation=0;postCentre=P(1.e8,1.e8);
  ticks=0;stage=1;headView=false;hide=!FParse::Param(FCommandLine::Get(),TEXT("RoadHUD"));
  if(auto* pc=Cast<APlayerController>(owner->GetController()))if(pc->PlayerCameraManager)pc->PlayerCameraManager->SetGameCameraCutThisFrame();
 }
 for(int i=0;i<3;i++){
  bustle(.033);footfall(.033);
  for(auto& m:traffic)if(m.live&&m.speed>1.&&layerAt(m.point,m.z+.137).road)trafficOnGrade+=m.speed*.033;
 }
 camera(.033);skyGrade(.033);rainField(.033);leafFall(.033);
 if(++ticks<14)return;
 UE_LOG(LogTemp,Display,TEXT("ROAD_VIEW %d %s %.2f %.2f %.2f %.2f"),viewIndex,v.title,car.x,car.y,lastZ,terrain(here()));
 FScreenshotRequest::RequestScreenshot(review/FString::Printf(TEXT("Drive_%02d_%s.png"),viewIndex,v.title),false,false);
 stage=2;
}
// Exercise all lanes, including those the quickest routes bypass. Probe the
// front and rear along the lane tangent and compare wheel heights to the deck.
bool connectionSurvey=false;
// Rebuilding the entire city inside one frame retains the discarded meshes
// and Metal messages until the frame ends. Yield between sets of strips so
// component destruction, render completion and collection can make progress.
struct FSurveyProgress{
 double maxWheel=0.,maxDelta=0.;
 int bad=0,count=0,nose=0,pairs=0,wheels=0,wallPasses=0,above=0,upper=0,lower=0;
 int wrongLevel=0,missingGrade=0,exposed=0;
 P built=P(1.e8,1.e8);
 int next=0,rebuilds=0,only=-1;
} stripSurvey;
// Extra inspection path for the locally streamed mesh. Check authored
// scenery before constructing the road slabs, walls and light fixtures.
// A physics audit by itself cannot see a hanging awning or an overhead
// facade. Check the vertices and independently clip every candidate triangle.
TSet<FIntPoint> testedSections;
TMap<int32,int32> sectionIntrusions;
TMap<int32,int32> faceIntrusions;
int64 testedVertices=0,testedFaces=0;
void inspectBores(const Builder& b,FIntPoint key){
 if(testedSections.Contains(key))return;
 testedSections.Add(key);
 using Map=RoadLevels::Map;
 for(int material=0;material<Count;material++){
  const auto& vertices=b.parts[material].ProcVertexBuffer;
  for(const auto& vertex:vertices){
   const V point=vertex.Position*.01+b.base;
   SeoulRoads::XY p{point.X,point.Y};
   const auto it=levels.bins.find(Map::id(Map::bin(p.x),Map::bin(p.y)));
   if(it==levels.bins.end())continue;
   ++testedVertices;
   for(const auto& [i,k]:it->second){
    const auto& r=levels.strips[i];if(!r.covered())continue;
    const auto& a=r.samples[k-1];const auto& c=r.samples[k];
    auto d=c.p-a.p;
    double t=(p-a.p).dot(d)/d.size2();
    if(t<0.||t>1.)continue;
    const double safeWidth=r.half-.17;
    if((p-a.p-d*t).size2()>safeWidth*safeWidth)continue;
    double dz=point.Z-(a.z+(c.z-a.z)*t+.137);
    if(dz<.20||dz>FMath::Min(3.77,r.headroom()-.50))continue;
    const int32 code=i*Count+material;
    int32& n=sectionIntrusions.FindOrAdd(code);
    if(n++<2)UE_LOG(LogTemp,Display,TEXT("BORE_VERTEX %d %d %s %.3f %.3f %.3f above %.3f"),
        i,k,names[material],point.X,point.Y,point.Z,dz);
    break;
   }
  }
 }
 // Inspect actual indexed triangles before the tunnel walls, lamps and
 // asphalt are added. Candidate lookup covers every overlapped 24 m bin.
 for(int material=0;material<Count;material++){
  const auto& part=b.parts[material];
  const auto& ids=part.ProcIndexBuffer;
  for(int h=0;h+2<ids.Num();h+=3){
   RoadLevels::TestPoint tri[3],at;
   for(int v=0;v<3;++v){
    V q=part.ProcVertexBuffer[ids[h+v]].Position*.01+b.base;
    tri[v]={{q.X,q.Y},q.Z};
   }
   auto faceX0=Map::bin(std::min({tri[0].p.x,tri[1].p.x,tri[2].p.x}));
   auto faceX1=Map::bin(std::max({tri[0].p.x,tri[1].p.x,tri[2].p.x}));
   auto faceY0=Map::bin(std::min({tri[0].p.y,tri[1].p.y,tri[2].p.y}));
   auto faceY1=Map::bin(std::max({tri[0].p.y,tri[1].p.y,tri[2].p.y}));
   bool found=false,nearBore=false;
   for(int by=faceY0;by<=faceY1&&!found;++by)for(int bx=faceX0;bx<=faceX1&&!found;++bx){
    auto it=levels.bins.find(Map::id(bx,by));
    if(it==levels.bins.end())continue;
    for(const auto& [i,k]:it->second){
     const auto& strip=levels.strips[i];if(!strip.covered())continue;
     nearBore=true;
     if(!RoadLevels::crossesBore(strip,k,tri,at))continue;
     int32& n=faceIntrusions.FindOrAdd(i*Count+material);
     if(n++<3)UE_LOG(LogTemp,Display,TEXT("BORE_FACE %d %d %s %.3f %.3f %.3f tile %d %d triangle %d"),
        i,k,names[material],at.p.x,at.p.y,at.z,key.X,key.Y,h);
     found=true;break;
    }
   }
   if(nearBore)++testedFaces;
  }
 }
}
void connectionSweep(){
 if(stage==99)return;
 auto& [maxWheel,maxDelta,bad,count,nose,pairs,wheels,wallPasses,above,upper,lower,
        wrongLevel,missingGrade,exposed,built,nextStrip,rebuilds,onlyStrip]=stripSurvey;
 if(!nextStrip&&FParse::Value(FCommandLine::Get(),TEXT("CheckRoadStrip="),onlyStrip)){
  if(onlyStrip<0||onlyStrip>=int(levels.strips.size())){connectionError(TEXT("invalid strip"));return;}
  nextStrip=onlyStrip;
 }
 int stop=onlyStrip>=0?onlyStrip+1:int(levels.strips.size());
 int startingRebuilds=rebuilds;
 for(;nextStrip<stop;++nextStrip){
  if(rebuilds-startingRebuilds>=3){
   if(GEngine)GEngine->ForceGarbageCollection(false);
   return;
  }
  int idx=nextStrip;
  const auto& r=levels.strips[idx];
  int shown=0;
  for(int k=1;k<int(r.samples.size());k++){
   const auto& a=r.samples[k-1];const auto& b=r.samples[k];
   P m=planar((a.p+b.p)*.5),axis=planar((b.p-a.p).unit()),across(-axis.Y,axis.X);
   if((m-built).Size()>225.){
    if(!stream(m,true)){connectionError(TEXT("sweep stream"));return;}
    built=m;++rebuilds;
   }
   double base=(a.z+b.z)*.5+.137;
   bool deck=false;
   for(int i=0;i<r.lanes;i++){
    ++count;P p=m+planar((a.n+b.n)*.5)*((2.*i+1.-r.lanes)*r.half/r.lanes);
    lastZ=base;
    double hit=surface(p,deck);
    if(!deck||!roadClear(p,.92,hit,deck)||FMath::Abs(hit-base)>.31){
     if(shown++<4)UE_LOG(LogTemp,Display,TEXT("ROAD_BAD_CENTRE %d %d %d %.2f %.2f %.3f %.3f"),idx,k,i,p.X,p.Y,hit,base);
     bad++;
    }
    maxDelta=FMath::Max(maxDelta,FMath::Abs(hit-base));
    for(double offset:{-1.49,1.49}){
     P end=p+axis*offset;++pairs;
     if(!roadClear(end,.85,hit,deck)){
      if(shown++<4)UE_LOG(LogTemp,Display,TEXT("ROAD_BAD_NOSE %d %d %d %.2f %.2f %.3f"),idx,k,i,end.X,end.Y,hit);
      ++nose;
     }
     for(double l:{-.85,.85}){
      P wheel=end+across*l;
      double hz=surface(wheel,deck),jumpZ=FMath::Abs(hz-base);
      if(jumpZ>.31){
       auto at=layerAt(wheel,base);
       if(shown++<4)UE_LOG(LogTemp,Display,TEXT("ROAD_BAD_WHEEL %d %d %d %.2f %.2f %.3f %.3f %d"),idx,k,i,wheel.X,wheel.Y,base,hz,at.strip);
       ++wheels;
      }
      maxWheel=FMath::Max(maxWheel,jumpZ);
     }
    }
   }
   // In the same XY column, only the correct level may advance GPS.
   double groundLevel=terrain(m)+.137;
   if(r.kind!=RoadLevels::Open&&FMath::Abs(groundLevel-base)>3.){
    auto link=network.snap(xy(m),{},12.,base,true);
    if(link.id<0||!(network.links[link.id].flags&SeoulRoads::Network::gradedFlag)){
     if(missingGrade++<60)
      UE_LOG(LogTemp,Display,TEXT("ROAD_BAD_GPS %d %d %llu %.2f %.2f %.3f %.3f link=%d flags=%d"),idx,k,
       static_cast<unsigned long long>(r.way),m.X,m.Y,base,groundLevel,link.id,link.id<0?0:network.links[link.id].flags);
    }else{
     SeoulRoads::Sample onRoad{xy(m),network.zAt(link.id,link.s),0.,link.id};
     if(!routeLevel(onRoad,m,base)||routeLevel(onRoad,m,groundLevel)){
      if(wrongLevel++<60)
       UE_LOG(LogTemp,Display,TEXT("ROAD_BAD_GRADE %d %d %.2f %.2f %.3f %.3f %.3f link=%d"),idx,k,m.X,m.Y,base,groundLevel,onRoad.z,link.id);
     }
    }
    if(groundLevel>base)++upper;else ++lower;
   }
   if(r.covered()){
    lastZ=base;
    for(double sign:{-1.,1.}){
     P wall=m+across*(sign*(r.half-.1));
     if(roadClear(wall,.92,base,true))++wallPasses;
    }
    if(terrain(m)-base>3.){
     lastZ=terrain(m)+.137;double z=surface(m,deck);
     if(z<base+2.5&&exposed++<60)
      UE_LOG(LogTemp,Display,TEXT("ROAD_BAD_ROOF %d %d %.3f %.3f %.3f %.3f"),idx,k,m.X,m.Y,base,z);
     ++above;
    }
   }
  }
  if(idx==47)UE_LOG(LogTemp,Display,TEXT("ROAD_CORE %d positions %d ends %d above %d below"),count,pairs,upper,lower);
 }
 UE_LOG(LogTemp,Display,TEXT("ROAD_BINDS %d missing %d grade %d roofs"),missingGrade,wrongLevel,exposed);
 UE_LOG(LogTemp,Display,TEXT("ROAD_AUDIT %d positions %d ends %d above %d centres %d noses %d wheels %d walls %.3f max %.3f hubs"),
  count,pairs,above,bad,nose,wheels,wallPasses,maxDelta,maxWheel);
 if(testedVertices>0){
  int64 total=0;
  for(const auto& pair:sectionIntrusions){
   total+=pair.Value;
   UE_LOG(LogTemp,Display,TEXT("BORE_HITS %d %s %d"),pair.Key/Count,names[pair.Key%Count],pair.Value);
  }
  int64 rejected=0;
  for(auto pair:faceIntrusions){
   rejected+=pair.Value;
   UE_LOG(LogTemp,Display,TEXT("BORE_OVERLAP %d %s %d"),pair.Key/Count,names[pair.Key%Count],pair.Value);
  }
  UE_LOG(LogTemp,Display,TEXT("BORE_FACES %lld triangles %lld flags"),(long long)testedFaces,(long long)rejected);
  UE_LOG(LogTemp,Display,TEXT("BORE_SCREEN %lld vertices %lld flags %d tiles"),(long long)testedVertices,(long long)total,testedSections.Num());
  if(total||rejected||testedVertices==0||testedFaces==0){connectionError(TEXT("tunnel scenery"));return;}
 }
 UE_LOG(LogTemp,Display,TEXT("ROAD_GPS_LEVELS %d above %d below"),upper,lower);
 if(missingGrade||wrongLevel||exposed||bad||nose||wheels||wallPasses||
    (onlyStrip<0&&(above<100||upper<100||lower<50))){connectionError(TEXT("clearance audit"));return;}
 if((onlyStrip<0||onlyStrip==383)&&!checkTerminal()){connectionError(TEXT("terminal ramp"));return;}
 if((onlyStrip<0||onlyStrip==383)&&!checkAccess()){connectionError(TEXT("covered access"));return;}
 if(onlyStrip>=0){
  UE_LOG(LogTemp,Display,TEXT("CONNECTION_STRIP %d %d positions"),onlyStrip,count);
  stage=99;FPlatformMisc::RequestExit(false);return;
 }
 UE_LOG(LogTemp,Display,TEXT("CONNECTION_SWEEP %d"),count);stage=99;FPlatformMisc::RequestExit(false);
}
