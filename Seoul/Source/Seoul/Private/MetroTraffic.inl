// Directed street traffic. Every car owns a continuous lane path, even across cell boundaries.
 using Route=SeoulRoads::Path;
 using XY=SeoulRoads::XY;
 static XY xy(P p){return {p.X,p.Y};}
 static P pt(XY q){return P(q.x,q.y);}
 SeoulRoads::Network network;
 bool loadRoads(){
  Bytes src;
  return corrected(src,TEXT("lanes.bin"),true)&&network.load(src.b.GetData(),src.b.Num());
 }
 struct Motor {
  Rig rig;
  UStaticMeshComponent* body=nullptr;
  P point=P::ZeroVector,heading=P(1,0);
  Route path;
  std::vector<int> itinerary;
  double along=0,speed=0,z=0,pace=0,nextTry=0;
  unsigned lane=0,serial=0;
  double checkedTo=0.,bendTried=-1.,mergeFrom=0.,mergeUntil=0.;
  int mergeSign=0;
  int waitFor=0;double stationary=0.;
  SeoulFlow::StripeHold stripe;
  SeoulDynamics::Response driver;
  double clearPast=0.,easeBack=0.,yieldUntil=0.,lastYield=-30.,queueReset=0.,queueTo=0.,queueUntil=0.;
  int tailSlot=-1;bool lit=false;
  int courtesyFrom=-1;double crawlUntil=-1.,steerUntil=-1.;
  bool live=false,braking=false;
  P direction()const{return heading;}
  void retire(){live=false;body->SetVisibility(false,true);}
 };
 TArray<Motor> traffic;
 double refill=0,signalClock=0,poleTimer=0;
 int generation=0;
 int redWaits=0,queued=0,passes=0;
 double trafficMetres=0;
 P postCentre=P(1.e8,1.e8);
 UProceduralMeshComponent* trafficHeads=nullptr;
 struct Approach{P p,u;double w,z;int group,phase;const CityMast* mast;P bar;int mark;};
 TArray<Approach> approaches;
 uint32 lastLampHash=0;
 void fleet(){
  for(int i=0;i<driverSlot;i++){
   auto& vehicle=traffic.AddDefaulted_GetRef();
   vehicle.body=NewObject<UStaticMeshComponent>(owner);
   int model=SeoulMotor::traffic(i);
   fitWheels(vehicle.rig,vehicle.body,model,(i*3+i/7)%8);
   vehicle.body->SetCanEverAffectNavigation(false);vehicle.body->SetCollisionEnabled(ECollisionEnabled::NoCollision);
   vehicle.tailSlot=vehicle.body->GetMaterialIndex(FName(TEXT("M_Diode")));
   int plate=vehicle.body->GetMaterialIndex(FName(TEXT("M_Plate20")));
   if(plate>=0&&model!=5){
    FString asset=FString::Printf(TEXT("/Game/Seoul/Materials/M_Plate%02d.M_Plate%02d"),i%20,i%20);
    if(auto* registration=LoadObject<UMaterialInterface>(nullptr,*asset))vehicle.body->SetMaterial(plate,registration);
   }
   vehicle.body->SetCastShadow(true);vehicle.body->RegisterComponent();shadeMotor(vehicle.body);vehicle.retire();
  }
  if(checking){int lamps=0;for(auto& m:traffic)if(m.tailSlot>=0)lamps++;
   UE_LOG(LogTemp,Display,TEXT("TRAFFIC_BRAKES %d"),lamps);}
 }
 void signals(double dt){
  using namespace SeoulRoads;
  poleTimer-=dt;
  bool moved=(postCentre-here()).SizeSquared()>29.*29.;
  if(!moved&&poleTimer>0)return;
  poleTimer=.1;
  if(moved){
   postCentre=here();approaches.Reset();TSet<int> seen;
   network.around(xy(postCentre),209,[&](int id){
    if(seen.Contains(id))return;
    seen.Add(id);
    const auto& e=network.links[id];
    const auto& n=network.nodes[e.b];int group=n.signal;
    if(group<0||network.nodes[e.a].signal==group||e.width<5.4||e.flags&2||(pt(n.p)-postCentre).SizeSquared()>209.*209.)return;
    XY dir=network.dir(id);P u=pt(dir);
    P p=pt(n.p)-u*FMath::Clamp(e.width*.51+3.,7.,13.);
    auto* mast=cityMasts.Find(id);
    if(mast){
     auto* tile=tiles.Find(cell(mast->foot));
     if(!tile||!pulseClear(*tile,mast->foot,.08)||tile->type(mast->foot)==2)mast=nullptr;
    }
    auto hit=network.stopBars.find(id);
    int mark=hit!=network.stopBars.end()?hit->second.mark:-1;
    Approach entry{p,u,e.width,terrain(p),group,network.phase(group,dir),mast,pt(n.p)-u*network.barDistance(id),mark};
    for(auto& prior:approaches)if((prior.u|u)>.92&&(prior.p-p).SizeSquared()<18.*18.){
     if((mark>=0&&prior.mark<0)||(mast&&!prior.mast&&(mark>=0||prior.mark<0)))prior=entry;
     return;
    }
    approaches.Add(entry);
   });
  }
  if(pilotFleet)return; // Traffic still queries observedLight. Skip the signal mesh only.
  auto shown=[&](const Approach& a){
   auto state=observedLight(a.group,a.phase);
   for(const auto& j:junctions)if(j.lane&&j.phase.hold()){
    const auto& z=*j.lane;P d=z.p-a.p;
    if(FMath::Abs(z.u|a.u)>.77&&FMath::Abs(d|a.u)<16.+a.w*.5&&FMath::Abs(cross(d,a.u))<z.half+1.5&&FMath::Abs(terrain(z.p)-a.z)<3.)
     return j.phase.phase==SeoulWalk::Phase::Slow&&state!=Lamp::Red?Lamp::Amber:Lamp::Red;
   }
   return state;
  };
  uint32 hash=17;
  for(const auto& a:approaches)hash=hash*131+uint32(shown(a));
  if(!moved&&hash==lastLampHash)return;
  lastLampHash=hash;
  if(trafficHeads){trafficHeads->ClearAllMeshSections();trafficHeads->DestroyComponent();trafficHeads=nullptr;}
  if(approaches.IsEmpty())return;
  Builder b(pos(postCentre,0.));actualMasts=actualHeads=0;
  for(const auto& a:approaches){
   P u=a.u,v(-u.Y,u.X),post=a.p+v*(a.w*.5+.38);
   double reach=FMath::Clamp(a.w*.31,2.35,5.8);
   int lamps=4,heads=1;P rail=v;
   if(a.mast){
    post=a.mast->foot;reach=(a.mast->tip-post).Size();
    rail=(post-a.mast->tip).GetSafeNormal();lamps=a.mast->lamps;
    heads=FMath::Min(a.mast->heads,FMath::Max(1,int(reach/(lamps*.44+.43))));
    ++actualMasts;actualHeads+=heads;
   }
   const bool cj=namsanActive&&a.group==7029&&a.w>19.9&&a.w<20.4&&!a.mast;
   if(cj){lamps=3;heads=2;reach=9.03;}
   // The 0.7-lane import gap may have put an estimated signal base
   // directly on a slip lane. Keep its head on the original approach
   // and extend the arm to a verified piece of adjacent pavement. The
   // source record and signal logic remain unchanged.
   if(network.atJoin(xy(post),terrain(post),.56)){
    bool movedBase=false;
    for(int extension=1;extension<=25;++extension){
     P candidate=post+rail*(extension*.29);
     double ground=terrain(candidate);
     if(FMath::Abs(ground-a.z)>1.65||network.atJoin(xy(candidate),ground,.48))continue;
     const auto* lot=tiles.Find(cell(candidate));
     if(!lot||lot->type(candidate)==2||!free(candidate,.26))continue;
     bool pavement=true;
     network.around(xy(candidate),.7,[&](int index){
      if(!pavement)return;
      auto& link=network.links[index];
      SeoulRoads::XY q=xy(candidate)-network.nodes[link.a].p,axis=network.dir(index);
      double at=FMath::Clamp(q.dot(axis),0.,link.len);
      double edge=link.width*.5+.26;
      if((q-axis*at).size2()<edge*edge&&FMath::Abs(ground-network.zAt(index,at))<1.75)pavement=false;
     });
     if(!pavement)continue;
     post=candidate;reach+=extension*.29;movedBase=true;break;
    }
    if(!movedBase)continue;
   }
   double z=a.z,baseZ=terrain(post);
   if(FMath::Abs(z-baseZ)>1.4)z=baseZ;
   b.beam(Metal,post,u,baseZ-.25,.166,.166,z+5.825-baseZ);
   b.ink(0x505654);b.beam(MetalTint,post,u,baseZ+.046,.279,.28,.48);
   for(double y:{.55,.91,5.03,5.38})b.beam(MetalTint,post,u,baseZ+y,.191,.193,.066);
   b.ink(0xbbbdad);b.beam(MetalTint,post-rail*reach*.5,rail,z+5.25,reach,.136,.142);
   b.beam(MetalTint,post-rail*reach*.41,rail,z+5.497,reach*.82,.036,.035);
   for(double d:{.2,.52,.81})b.beam(MetalTint,post-rail*reach*d,rail,z+5.39,.055,.056,.112);
   auto state=shown(a);
   for(int unit=0;unit<heads;++unit){
    double offset=cj?reach-1.1-unit*4.36:a.mast?reach-.5*lamps*.433-unit*(reach-1.2)/heads:reach;
    P head=post-rail*offset;
    b.color=FColor::White;
    b.beam(Rubber,head,rail,z+4.631,.433*lamps+.074,.307,.538);
    for(double d:{-.13,.13})b.beam(Metal,head+rail*(d*lamps),rail,z+5.12,.072,.109,.178);
    for(int n=0;n<lamps;n++){
     P axis=head+rail*((n-(lamps-1)*.5)*.433)-u*.172;
     int mat=n==0&&state==Lamp::Red?RedLight:n==1&&state==Lamp::Amber?AmberLight:n==lamps-1&&state==Lamp::Green?GreenLight:Slate;
     auto rim=[&](int k,double r){double t=k*PI/8.;return pos(axis+rail*(r*cos(t)),z+4.904+r*sin(t));};
     for(int k=0;k<16;k++){
      b.face(mat,pos(axis,z+4.904),rim(k+1,.152),rim(k,.152),rim(k,.152),P(0,0),P(1,1),true);
      if(k<8){
       V lip(u.X*.201,u.Y*.201,0.);
       b.face(Rubber,rim(k,.179),rim(k+1,.179),rim(k+1,.179)-lip,rim(k,.179)-lip);
      }
     }
    }
   }
   double length=FMath::Clamp(a.w*.45,2.25,8.);
   auto h=[&](double x,double y){P r=a.p-u*(x+2.7)+v*y;return pos(r,terrain(r)+.178);};
   b.face(Paint,h(0,.13),h(0,length),h(.35,length),h(.35,.13),P(0,0),P(1,1),false,true);
  }
  trafficHeads=b.finish(owner);
 }
 SeoulFlow::ThroughRoads cruiseRoutes;
 std::vector<int> carStreets(int entryRoad,unsigned seed,double length,unsigned variant,const Route* past=nullptr)const{
  // Keep a rolling history at a route splice. Otherwise cars approaching
  // a small roundabout could choose a new lap just after the old route ends.
  std::unordered_set<int> used;
  if(past&&!originalRoutes){
   for(auto it=past->track.rbegin();it!=past->track.rend()&&it->s>past->length()-225.;++it)
    used.emplace(network.links[it->id].a);
  }
  auto allowed=[&](int a,int b){
   return cruiseRoutes.has(b)&&!used.count(network.links[b].b)&&pilotRules.turn(network,a,b)&&
          SeoulBend::permits(network,a,b,variant);
  };
  auto seq=originalRoutes?network.cruise(entryRoad,seed,length):
    SeoulFlow::throughPlan(network,entryRoad,seed,length,allowed);
  if(!originalRoutes){
   for(size_t idx=1;idx<seq.size();++idx){
    size_t cursor=idx;
    if(!pilotRules.legalSuffix(network,seq[idx-1],seq[idx],[&](int){return ++cursor<seq.size()?seq[cursor]:-1;})){
     seq.resize(idx);break;
    }
   }
  }
  return seq;
 }
 // Inspect the next section of an NPC's own lane, including later extensions
 // of the route. Cartographic reservations can begin well beyond the spawn tile.
 // Unbridged road meshes follow the terrain between graph nodes. On long
 // grades a chord through those nodes can miss the actual road by metres.
 double motorHeight(P point,int id,double field)const{
  auto flags=network.links[id].flags;
  if(flags&SeoulRoads::Network::gradedFlag){
   const auto floorHit=layerAt(point,field+.137,.46,1.55);
   if(floorHit.road)return floorHit.level;
  }
  double floorZ=terrain(point);
  if((flags&2)||spanGround.approach(id)){
   const auto& link=network.links[id];
   const auto& a=network.nodes[link.a];const auto& b=network.nodes[link.b];
   P basePoint=pt(a.p),end=pt(b.p);
   return deckProfile(floorZ,basePoint,end,a.z,b.z,project(point,basePoint,end-basePoint),point);
  }
  return floorZ;
 }
 SeoulFlow::DeckExits bridgeEnds;
 bool motorLaneFree(const SeoulRoads::Sample& at,P heading)const{
  P q=pt(at.p);
  if(!tiles.Contains(cell(q)))return false;
  const auto& edge=network.links[at.id];
  int support=bridgeEnds.support(network,at);
  if(!roadClear(q,.98,motorHeight(q,support,at.z)+.137,network.links[support].flags&2))return false;
  if(edge.flags&SeoulRoads::Network::coveredFlag)return true;
  // A measured median lane can start on a bridge or its approach.
  // Scan for it before spawning as well as while driving the route.
  if(edge.flags&2)return !busReserve(q,heading,1.44)&&!clearBay(q)&&!islandOverlap(q,2.58,heading);
  return !hitsDock(q,.98)&&!islandOverlap(q,2.58,heading)&&!busReserve(q,heading,1.44)&&!clearBay(q);
 }
 bool mergeMotor(Motor& m,double trouble){
  using namespace SeoulRoads;
  const Route& path=m.path;
  if(trouble<m.along+13.||!tiles.Contains(cell(pt(path.at(trouble).p))))return false;
  auto site=path.at(trouble);
  auto& road=network.links[site.id];
  if((road.flags&Network::gradedFlag)||road.width<5.6)return false;
  int count=(road.flags&8)?road.lanes:FMath::Max(1,road.lanes/2);
  double pitch=(road.flags&8?road.width:road.width*.5)/count;
  double lane=FMath::Clamp(pitch,2.77,3.7);
  // Try a complete lane first. A smaller correction is only for a curb.
  double last=trouble;
  for(double s=trouble+1.;s<path.length()&&s<last+22.&&s<trouble+140.;s+=1.)
   if(!motorLaneFree(path.at(s),pt(path.heading(s))))last=s;
  for(double side:{lane,-lane,.38,-.38,.66,-.66,1.1,-1.1,1.56,-1.56}){
   bool edgeFit=FMath::Abs(side)<2.;
   double length=edgeFit?FMath::Clamp(6.+6.*FMath::Abs(side),8.4,16.):32.;
   double startS=FMath::Max(m.along+1.,trouble-length);
   if(trouble-startS<(edgeFit?length-.1:17.))continue;
   double finish=last+length;
   if(finish>=path.length()-.1)continue;
   Route adjusted;
   std::vector<std::pair<double,double>> metres;
   for(const auto& p:path.track){
    if(p.s>=startS)break;
    adjusted.track.push_back(p);
   }
   bool valid=true;
   for(double s=startS;s<finish-.01;s+=.55){
    auto p=path.at(s);
    XY u=path.heading(s);
    double margin=edgeFit?1.85:4.;
    double weight=FMath::Min((s-startS)/(trouble-startS-margin),(finish-s)/(length-margin));
    weight=std::clamp(weight,0.,1.);
    p.p=p.p+u.right()*(side*weight*weight*(3.-2.*weight));
    // Near a corner the label can have advanced to the next link while
    // the car is still on the permitted approach. Check both, never an
    // unrelated road underneath, an opposite lane, or a pedestrian path.
    auto supports=[&](int id){
     const auto& e=network.links[id];
     auto f=network.dir(id);
     if((e.flags&Network::gradedFlag)||f.dot(u)<(edgeFit?.58:.84))return false;
     XY delta=p.p-network.nodes[e.a].p;
     double t=f.dot(delta),crossTrack=f.det(delta);
     double limit=e.width*.5-1.02;
     return t>=-1.&&t<=e.len+1.&&crossTrack<=limit&&crossTrack>=((e.flags&8)?-limit:.56);
    };
    bool supported=supports(p.id)||supports(path.at(s-6.).id)||supports(path.at(s+6.).id)||
       (edgeFit&&(supports(path.at(s-3.).id)||supports(path.at(s+3.).id)));
    if(!supported||!motorLaneFree(p,pt(u))){
     if(measureCosts&&FMath::Abs(side)<1.&&FMath::Abs(site.p.x-car.x)<200.&&FMath::Abs(site.p.y-car.y)<200.)
      UE_LOG(LogTemp,Display,TEXT("PILOT_TRY %d edge=%d id=%d side=%.2f point=%.2f,%.2f s=%.1f support=%d"),
       int(&m-traffic.GetData()),site.id,p.id,side,p.p.x,p.p.y,s-trouble,int(supported));
     valid=false;break;
    }
    adjusted.add(p.p,p.z,p.id);metres.emplace_back(s,adjusted.length());
   }
   if(!valid)continue;
   auto endAt=path.at(finish);
   adjusted.add(endAt.p,endAt.z,endAt.id);
   metres.emplace_back(finish,adjusted.length());
   for(auto& p:path.track)if(p.s>finish)adjusted.add(p.p,p.z,p.id);
   auto updated=[&](double s){
    if(s<=startS)return s;
    if(s>=finish)return s+metres.back().second-finish;
    auto it=std::lower_bound(metres.begin(),metres.end(),s,[](auto pair,double at){return pair.first<at;});
    auto prior=it-1;
    double t=(s-prior->first)/(it->first-prior->first);
    return prior->second+t*(it->second-prior->second);
   };
   for(auto stop:path.stops){stop.s=updated(stop.s);adjusted.stops.push_back(stop);}
   for(auto cue:path.cues){cue.s=updated(cue.s);adjusted.cues.push_back(cue);}
   m.mergeFrom=startS;m.mergeUntil=trouble;m.mergeSign=side>0.?1:-1;
   m.path=MoveTemp(adjusted);
   return true;
  }
  return false;
 }
 // A lateral shift in the instantaneous tangent can still steer into
 // a shop at a sharp corner. Try a continuous second line through the
 // same turn and check three body probes against the loaded geometry.
 bool clearBend(const SeoulRoads::Sample& pose,XY u)const{
  if(!motorLaneFree(pose,pt(u)))return false;
  for(double d:{-1.31,1.31}){
   P p=pt(pose.p+u*d);
   if(!roadClear(p,.98,terrain(p)+.137,false))return false;
  }
  return true;
 }
 bool refitBend(Motor& m,double trouble){
  if(trouble<=m.bendTried)return false;
  auto bend=SeoulBend::corner(network,m.path,trouble);
  if(bend.entry<0)return false;
  m.bendTried=bend.centre+5.1;
  const bool fitted=SeoulBend::fit(network,m.path,bend,m.along,[&](const auto& pose,XY u){return clearBend(pose,u);});
  if(measureCosts)UE_LOG(LogTemp,Display,TEXT("PILOT_BEND %d %d %d adjusted=%.2f"),
   int(&m-traffic.GetData()),bend.entry,bend.exit,bend.distance);
  return fitted;
 }
 // A measured approach can have a clear centre but a front or rear
 // overhang touching a corner. Inspect the real lane at streaming time.
 // Never edit a section occupied by an active motorist.
 bool checkBendApproaches(Route& path,unsigned variant,double driven,double begin,double end){
  if(originalRoutes)return true;
  for(size_t i=FMath::Max<size_t>(1,path.upper(begin-6.));i<path.track.size()&&path.track[i].s<end+6.;++i){
   const int a=path.track[i-1].id,b=path.track[i].id;
   if(a==b)continue;
   const auto* hint=SeoulBend::profile(network,a,b);
   if(!hint||!(hint->inspect&SeoulBend::bit(variant)))continue;
   const auto vertex=network.nodes[network.links[a].b].p;
   if(!tiles.Contains(cell(pt(vertex))))continue;
   const double station=path.track[i].s;
   double centre=path.nearest(vertex,station-8.,station+8.).s;
   if(centre<12.||centre+12.>=path.length())continue;
   for(double d=centre-5.;d<=centre+5.;d+=.19){
    if(clearBend(path.at(d),path.heading(d)))continue;
    auto curve=SeoulBend::corner(network,path,d);
    if(curve.entry!=a||curve.exit!=b||!SeoulBend::fit(network,path,curve,driven,
       [&](const auto& probe,XY axis){return clearBend(probe,axis);}))return false;
    if(measureCosts)UE_LOG(LogTemp,Display,TEXT("PILOT_TURN_FIT %d %d variant=%d shift=%.2f"),a,b,int(variant),curve.distance);
    break;
   }
  }
  return true;
 }
 void scoutMotor(Motor& m){
  if(originalRoutes||m.checkedTo>m.along+55.)return;
  checkBendApproaches(m.path,m.lane,m.along,FMath::Max(m.checkedTo,m.along+12.),m.along+88.);
  double limit=FMath::Min(m.path.length(),m.along+88.);
  for(double s=FMath::Max(m.checkedTo,m.along+12.);s<limit;s+=.6){
   if(motorLaneFree(m.path.at(s),pt(m.path.heading(s))))continue;
   if(refitBend(m,s)||mergeMotor(m,s)){m.checkedTo=s+4.;return;}
   if(measureCosts&&tiles.Contains(cell(pt(m.path.at(s).p))))UE_LOG(LogTemp,Display,TEXT("PILOT_SIGHT %d point=%.2f,%.2f route=%d at=%.1f space=%.1f"),
    int(&m-traffic.GetData()),m.path.at(s).p.x,m.path.at(s).p.y,m.path.at(s).id,s,s-m.along);
   // Do not let an unresolved obstruction obscure hazards further along.
   m.checkedTo=s+2.;
  }
  m.checkedTo=limit;
 }
 Route motorPath(const std::vector<int>& seq,double at,unsigned lane)const{
  double end=network.links[seq.back()].len;
  if(originalRoutes)return network.trace(seq,at,end,lane);
  return pilotRules.trace(network,seq,at,end,lane);
 }
 void continueMotor(Motor& m){
  // Extend before reaching the end of a cruise, retaining the occupied part
  // of the old path exactly. Drop old samples so long convoys remain bounded.
  auto& path=m.path;
  if(path.length()-m.along>145.||signalClock<m.nextTry||path.track.empty())return;
  m.nextTry=signalClock+2.;
  int from=path.track.back().id;
  auto seq=carStreets(from,++m.serial*887u,950.,m.lane,&path);
  // At the city boundary a legal turnaround may rejoin a previous
  // street in the opposite direction. The long, loop-free horizon can
  // rule out *every* continuation there. Try a shorter search while
  // retaining the rolling history and the same access and turn rules.
  if(!originalRoutes&&seq.size()<2){
   for(double horizon:{430.,255.,165.}){
    seq=carStreets(from,m.serial*887u,horizon,m.lane,&path);
    if(seq.size()>=2)break;
   }
  }
  if(seq.size()<2)return;
  if(!originalRoutes&&!pilotRules.chains.empty()){
   std::vector<int> tail;
   for(auto it=path.track.rbegin();it!=path.track.rend()&&tail.size()<66;++it)
    if(tail.empty()||network.links[it->id].way!=network.links[tail.back()].way)tail.push_back(it->id);
   std::reverse(tail.begin(),tail.end());
   size_t n=tail.size();
   tail.insert(tail.end(),seq.begin()+1,seq.end());
   for(size_t ixTurn=1;ixTurn<n;++ixTurn){
    size_t cursor=ixTurn;
    if(!pilotRules.legalSuffix(network,tail[ixTurn-1],tail[ixTurn],[&](int){return ++cursor<tail.size()?tail[cursor]:-1;}))return;
   }
  }
  // Start the new trace on an unoccupied straight part of the old road.
  // Joining exactly at a junction lost the preceding turn arc and left
  // no space to transition out of a bus-platform lane on the approach.
  Route add;
  size_t retain=path.track.size();
  if(!originalRoutes&&!m.itinerary.empty())for(size_t r=path.track.size();r>=2;--r){
   const auto& sample=path.track[r-1];
   if(path.length()-sample.s<43.)continue;
   if(sample.s<m.along+40.)break;
   auto axis=network.dir(sample.id);
   const auto& edge=network.links[sample.id];
   double along=axis.dot(sample.p-network.nodes[edge.a].p);
   if(along<4.||along>edge.len-6.||axis.dot(path.heading(sample.s))<.999)continue;
   auto seam=pilotRules.cruisePosition(network,sample.id,along,m.lane);
   if((seam-sample.p).size2()>.0081)continue;
   auto match=std::find(m.itinerary.rbegin(),m.itinerary.rend(),sample.id);
   if(match==m.itinerary.rend())continue;
   std::vector<int> throughRoad(match.base()-1,m.itinerary.end());
   throughRoad.insert(throughRoad.end(),seq.begin()+1,seq.end());
   auto trial=motorPath(throughRoad,along,m.lane);
   if(trial.length()<115.||trial.heading(0.).dot(axis)<.98)break;
   retain=r;seq=MoveTemp(throughRoad);add=MoveTemp(trial);break;
  }
  if(add.track.empty())add=motorPath(seq,network.links[from].len,m.lane);
  if(add.length()<115.||(path.track[retain-1].p-add.track.front().p).length()>.35)return;
  m.itinerary=MoveTemp(seq);
  path.track.resize(retain);
  m.checkedTo=FMath::Min(m.checkedTo,path.length()-1.);
  double spliceAt=path.length();
  auto entryRoad=std::lower_bound(path.track.begin(),path.track.end(),m.along-12.,[](const auto& s,double pos){return s.s<pos;});
  if(entryRoad==path.track.end())return;
  double shift=entryRoad->s;
  path.track.erase(path.track.begin(),entryRoad);
  m.along-=shift;m.checkedTo-=shift;m.bendTried-=shift;m.mergeFrom-=shift;m.mergeUntil-=shift;
  for(auto& s:path.track)s.s-=shift;
  double finalS=path.length();
  auto splice=[&](auto& dest,auto& src){
   dest.erase(std::remove_if(dest.begin(),dest.end(),[&](const auto& s){return s.s<shift||s.s>=spliceAt-.01;}),dest.end());
   for(auto& s:dest)s.s-=shift;
   for(auto s:src){s.s+=finalS;dest.push_back(s);}
  };
  splice(path.stops,add.stops);splice(path.cues,add.cues);
  for(size_t i=1;i<add.track.size();++i){
   auto q=add.track[i];q.s+=finalS;path.track.push_back(q);
  }
 }
 void replenish(){
  int remainingCars=demand.cars;
  for(auto& motor:traffic)if(motor.live)--remainingCars;
  if(remainingCars<=0)return;
  if(!originalRoutes&&cruiseRoutes.available.empty())cruiseRoutes.build(network,pilotRules);
  struct Start{int id;double s,score;unsigned lane;};
  TArray<Start> pool;TSet<int> seen;
  P forward(cos(car.heading),sin(car.heading));
  unsigned serial=++generation;
  network.around(xy(here()),218.,[&](int id){
   const auto& e=network.links[id];
   bool graded=e.flags&SeoulRoads::Network::gradedFlag;
   if((!originalRoutes&&!cruiseRoutes.has(id))||(e.flags&SeoulRoads::Network::busOnlyFlag)||e.width<5.5||(graded?id%7!=0:e.len<5.)||seen.Contains(id))return;
   seen.Add(id);
   int n=FMath::Clamp(int(e.len/27.),1,14);
   for(int i=0;i<n;i++){
    double s=e.len*(i+.35)/n;
    unsigned lane=1+((serial*131u+unsigned(id)*7u+unsigned(i))%6u);
    P delta=pt(network.laneAt(id,s,lane))-here();double dist=delta.Size();
    if(dist<(generation==1?27.:129.)||dist>218.)continue;
    // Spread new arrivals over the perimeter, rather than refilling just
   // ahead of the player every time another actor leaves the district.
   uint32 pick=uint32(id)*0x9e3779b9u+serial*0x85ebca6bu+uint32(i)*277u;
   pick=(pick^(pick>>16))*0x7feb352du;pick^=pick>>15;
   pool.Add({id,s,.26*dist-.14*(delta|forward)-FMath::Min(17.,e.width)+.0019*(pick&65535u),lane});
   }
  });
  pool.Sort([](const Start& a,const Start& b){return a.score<b.score;});
  int ix=0;
  // An oncoming pair on the same narrow connector cannot pass. Detect
  // conflicting corridors before admitting another driver, keeping normal
  // crossing and same-direction traffic on busy streets.
  // One point array with a linked list per grid cell avoids many small
  // heap allocations each time a car enters the neighbourhood.
  struct FutureLane{P p,axis;double z;int previous;};
  TArray<FutureLane> dots;dots.Reserve(4200);
  TMap<FIntPoint,int> flow;flow.Reserve(650);
  auto flowCell=[](P q){return FIntPoint(FMath::FloorToInt(q.X/9.),FMath::FloorToInt(q.Y/9.));};
  auto claim=[&](const Route& plan,double progress,double distance=287.){
   double end=FMath::Min(plan.length(),progress+distance);
   size_t cursor=0;
   for(double s=progress;s<end;s+=2.8){
    auto dot=plan.scan(s,cursor);P q=pt(dot.p);
    int& head=flow.FindOrAdd(flowCell(q),0);
    dots.Add({q,pt(plan.bearing(s,cursor)),dot.z,head});
    head=dots.Num();
   }
  };
  for(const auto& other:traffic)if(other.live)claim(other.path,other.along);
  if(routing())claim(gps,gpsS,490.);
  if(service>=0)claim(lines[service].path,trip.along,172.);
  auto opposing=[&](P p,P axis,double z){
   // A 2.6 x 2.51 m half-extent fits inside a 3.62 m radius.
   // Fall back to the whole neighbourhood for a degenerate tangent.
   double reach=axis.SizeSquared()>.999?3.63:9.;
   auto low=flowCell(p-P(reach,reach)),high=flowCell(p+P(reach,reach));
   for(int j=low.Y;j<=high.Y;j++)for(int i=low.X;i<=high.X;i++)if(auto* sites=flow.Find(FIntPoint(i,j))){
    for(int id=*sites;id;id=dots[id-1].previous){
     const auto& x=dots[id-1];
     if((axis|x.axis)>-.42||FMath::Abs(x.z-z)>2.65)continue;
     P dist=x.p-p;
     if(FMath::Abs(dist|axis)<2.6&&FMath::Abs(cross(dist,axis))<2.51)return true;
    }
   }
   return false;
  };
  int tries=0;const int budget=FMath::Max(8,remainingCars*4);
  for(int j=0;j<traffic.Num()&&remainingCars>0;j++){
   auto& m=traffic[j];if(m.live)continue;
   while(ix<pool.Num()){
    Start a=pool[ix++];auto& e=network.links[a.id];
    P p=pt(originalRoutes?network.laneAt(a.id,a.s,a.lane):pilotRules.cruisePosition(network,a.id,a.s,a.lane));
    bool full=false;
    double z=motorHeight(p,a.id,network.zAt(a.id,a.s));
    bool separated=(e.flags&SeoulRoads::Network::gradedFlag)&&FMath::Abs(terrain(p)-z)>2.5;
    P orientation=pt(network.dir(a.id));
    int close=0;
    for(auto& other:traffic)if(other.live&&FMath::Abs(other.z-z)<3.){
     P delta=other.point-p;
     double ds=delta.SizeSquared();
     if(ds<15.*15.||(ds<65.*65.&&++close>=5)||
        (ds<42.*42.&&(other.heading|orientation)>.73&&FMath::Abs(cross(delta,orientation))<2.44)){
      full=true;break;
     }
    }
    // An ambient coach has a physical body even when no passenger
    // mission has reserved its lane. Allow a clear braking distance when a
    // new vehicle joins the stream, including side roads and bus stops.
    if(service>=0&&FMath::Abs(busZ-z)<2.8&&(busP-p).SizeSquared()<15.*15.)continue;
    if(full||(!separated&&(reserved(p,3.6)||nearCommuter(p,3.)||!openForSpawn(p)))||!roadClear(p,1.05,z+.137,e.flags&2))continue;
    if(++tries>budget)return;
    auto seq=carStreets(a.id,serial*1709+unsigned(ix)*1237,1060.,a.lane);
    if(seq.empty()||(!originalRoutes&&SeoulFlow::entersPastStop(network,seq,a.s)))continue;
    auto route=motorPath(seq,a.s,a.lane);
    if(route.length()<710.||!checkBendApproaches(route,a.lane,0.,0.,795.))continue;
    // A moving vehicle needs room to brake before the first stop line.
    // Otherwise it can appear inside a merge with no approach to yield on.
    double entrySpeed=FMath::Min(8.4,e.speed*.72);
    if(!route.stops.empty()&&SeoulRoads::safeVelocity(route.stops.front().s,SeoulRoads::MotorStop)<entrySpeed)continue;
    // An itinerary circling one small block would fill the block indefinitely.
    if((pt(route.at(380.).p)-p).SizeSquared()<146.*146.)continue;
    bool blockedLane=false;
    double checked=0.;
    size_t cursor=0;
    for(double distance=0.;distance<FMath::Min(795.,route.length());distance+=.6){
     auto part=route.scan(distance,cursor);
     P q=pt(part.p);if(!tiles.Contains(cell(q)))break;
     checked=distance;
     P direction=pt(route.bearing(distance,cursor));
     if(!motorLaneFree(part,direction)||(distance<440.&&opposing(q,direction,part.z))){
      blockedLane=true;break;
     }
    }
    if(blockedLane)continue;
    // Avoid creating long queues on a mission lane. Other lanes and crossing traffic
    // are still active. Never remove a live vehicle to clear the player's path.
    if(runPhase==RunPhase::Ride||runPhase==RunPhase::Brief){
     bool overlap=false;
     for(double s=0.;s<route.length()&&s<420.;s+=5.){
      auto point=route.at(s);
      auto nearRide=ridePath.nearest(point.p,FMath::Max(0.,roadS-10.),roadS+370.);
      if(nearRide.score>2.89)continue;
      if(FMath::Abs(ridePath.heading(nearRide.s).dot(route.heading(s)))>.71||ridePath.length()-nearRide.s<6.){overlap=true;break;}
     }
     if(overlap)continue;
    }
    // No previous agreement belongs to a new occupant of this slot.
    if(coachPassing==j)coachPassing=-1;
    for(auto& peer:traffic)if(peer.courtesyFrom==j){
     peer.courtesyFrom=-1;peer.crawlUntil=-1.;
    }
    claim(route,0.);
    m.courtesyFrom=-1;m.crawlUntil=-1.;
    m.driver={};m.stripe={};m.checkedTo=checked;m.bendTried=-1.;m.steerUntil=-1.;m.mergeFrom=m.mergeUntil=0.;m.mergeSign=0;m.waitFor=0;m.stationary=0.;
    m.clearPast=m.easeBack=m.yieldUntil=m.queueReset=m.queueTo=m.queueUntil=0.;m.lastYield=-30.;
    m.lane=a.lane;m.serial=serial*1709+unsigned(ix)*1237;m.nextTry=0.;
    m.path=MoveTemp(route);m.itinerary=MoveTemp(seq);m.along=0;m.point=p;m.heading=pt(m.path.heading(0));
    m.z=z;m.speed=entrySpeed;m.pace=.71+.039*(j%7);
    m.rig.motion={};m.live=true;--remainingCars;m.braking=false;m.body->SetVisibility(true,true);break;
   }
  }
 }
 #include "MetroFlow.inl"
 void bustle(double dt){
  double tickAt=timingStart();
  using namespace SeoulRoads;
  if(year25)sampleDemand(dt);
  dt=FMath::Clamp(dt,0.,.14);signalClock+=dt;fieldTick(dt);railTick(dt);
  timingMark(5,tickAt);
  crossStreet(dt);signals(dt);if(dutyMode)dutyAdvance(dt);else transitTick(dt);refill-=dt;
  timingMark(6,tickAt);
  if(refill<=0){replenish();refill=.92;reservationIn=0.;}
  timingMark(7,tickAt);
  assignCrossings(dt);
  timingMark(8,tickAt);
  const auto localRoad=pavement(false);
  for(int j=0;j<traffic.Num();j++){
   auto& m=traffic[j];if(!m.live)continue;
   if((m.point-here()).SizeSquared()>264.*264.){m.retire();continue;}
   if(m.easeBack<=0.){continueMotor(m);scoutMotor(m);}
   const auto& path=m.path;
   size_t cursor=0;
   auto currentStep=path.scan(m.along,cursor);
   double goal=FMath::Min(network.links[currentStep.id].speed*m.pace,16.7);
   if(year25)goal=vehicleCeiling(m.point,m.heading,goal,currentStep.id);
   auto tyreState=localRoad;
   if(network.links[currentStep.id].flags&Network::coveredFlag)tyreState={};
   goal*=tyreState.caution();
   if(m.crawlUntil>signalClock)goal=FMath::Min(goal,1.05);
   double hardGap=path.length()-m.along;
   m.waitFor=hardGap<.5?-1:0;
   if(j<driverSlot&&grants[j].gap<hardGap){
    hardGap=grants[j].gap;
    int by=grants[j].by;
    if(hardGap<1.8)m.waitFor=by==coachSlot?-4:by==driverSlot?-5:by+1;
   }
   SeoulFlow::StripeHold::Limit governing;
   double zebraLimit=stopBeforeStripes(m.point,m.heading,m.z,m.speed,&governing);
   if(zebraLimit<56.){
    hardGap=FMath::Min(hardGap,zebraLimit);if(zebraLimit<.6)m.waitFor=-2;
    if(zebraLimit<2.&&m.speed<.38)yieldTicks++;
   }
   int turnSignal=m.along>=m.mergeFrom-12.&&m.along<m.mergeUntil?m.mergeSign:0;
   for(auto& turn:path.cues){
    double gap=turn.s-m.along;if(gap< -5.)continue;if(gap>37.)break;
    if(gap<FMath::Clamp(m.speed*3.,12.,32.))turnSignal=turn.angle>0?1:-1;
    goal=FMath::Min(goal,4.25+FMath::Max(0.,gap-4.)*.25);break;
   }
   const auto priorStripe=m.stripe;
   bool waitingForGreen=false;
   m.stripe={};
   for(auto& stop:path.stops){
    double gap=stop.s-m.along;
    if(gap<0){
     if(gap< -1.5||stop.group<0||stop.group>=int(network.lights.size()))continue;
     double ahead=(network.lights[stop.group].p-xy(m.point)).dot(xy(m.heading));
     if(m.speed>.10)continue;
     int wait=priorStripe.afterLine(stop,gap,zebraLimit,m.speed,ahead,governing.clock,observedLight(stop.group,stop.phase),governing.unbound);
     if(!wait)continue;
     m.stripe={stop.group,stop.phase,stop.mark,stop.s};
     hardGap=0.;m.waitFor=wait;
     break;
    }
    if(gap>51.)break;
    Lamp state=observedLight(stop.group,stop.phase);
    if(state==Lamp::Red||(state==Lamp::Amber&&gap>m.speed*.73)){
     hardGap=FMath::Min(hardGap,FMath::Max(0.,gap-SeoulRoads::MotorStop));
     if(gap<8&&m.speed<.35){redWaits++;m.waitFor=-3;waitingForGreen=true;}
    }else if(auto next=priorStripe.motor(stop,gap,zebraLimit,m.speed);next.held()){
     m.stripe=next;
     hardGap=FMath::Min(hardGap,FMath::Max(0.,gap-SeoulRoads::MotorStop));
     if(gap<5.58)m.waitFor=-2;
    }
    break;
   }
   // Traffic at the stop bar recognises a new green before the queue
   // starts to accelerate. A reserved crossing or a bus still has priority.
   if(m.driver.pause(waitingForGreen,m.speed,dt,m.serial)){goal=0.;m.waitFor=-3;}
   auto follow=[&](P other,double speed,double gap,int who=-4){
    P d=other-m.point;double ahead=d|m.heading;
    if(ahead<1.||ahead>40.||FMath::Abs(cross(m.heading,d))>2.08)return;
    if(j<driverSlot&&who>0&&who<=driverSlot&&motorHasTurn(j,who-1)){
     goal=FMath::Min(goal,1.05);return;
    }
    if(ahead>6.&&path.nearest(xy(other),m.along,m.along+43.).score>2.15*2.15)return;
   // A curved lane can bring a car alongside a queue, while a straight
   // projection would make it follow a vehicle on the other approach.
   // Recheck the whole turn before releasing the following distance.
   if(m.stationary>4.8&&ahead<8.2&&j<driverSlot&&who>0&&who<=driverSlot&&
      traffic[who-1].stationary>4.8&&SeoulFlow::canPass(footprint(traffic[who-1]),intents[j],.22)){
    goal=FMath::Min(goal,1.05);return;
   }
    // A stopped driver on another arm can lie in the forward bearing
    // but entirely outside the following turn. Check the actual curve.
    if(who==-5&&!car.walking&&driverWaiting>5.&&(m.stationary>4.5||signalClock<m.clearPast)&&
       j<driverSlot&&intents[driverSlot].active&&intents[j].active&&
       SeoulFlow::canPass(intents[driverSlot].shape,intents[j],.27)){
     if(m.stationary>4.5)m.clearPast=signalClock+5.;
     goal=FMath::Min(goal,1.05);return;
    }
    if(ahead-gap<1.75&&speed<.4)m.waitFor=who;
    hardGap=FMath::Min(hardGap,FMath::Max(0.,ahead-gap));
    goal=FMath::Min(goal,FMath::Max(0.,speed+(ahead-gap-1.65-m.speed*(.92+.32*tyreState.wet+.45*tyreState.snow))*.72));
   };
   if(service>=0&&FMath::Abs(m.z-busZ)<2.8){
    if(passingCoach(j)&&j<driverSlot&&intents[j].active&&
       SeoulFlow::canPass(intents[coachSlot].shape,intents[j],.20)){
     // A single stopped coach granted this gap. Keep the full contact,
     // pedestrian, traffic light and following checks for all other actors.
     goal=FMath::Min(goal,1.05);
    }else{
    // The narrow follow corridor for two cars misses the rear corner
    // of a coach at a curve. Check the full tail with a small margin.
    P forwardGap=busP-m.point;
    double leadAlong=forwardGap|busU;
    // When the driver turns right the rear swings left. Reserve
    // extra lateral room on that side only, using the upcoming tangent.
    double lateralGap=cross(busU,forwardGap);
    double swingRoom=0.;
    if(leadAlong>0.&&leadAlong<19.&&FMath::Abs(lateralGap)<4.2){
     double change=cross(busU,lines[service].axis(trip.along+6.));
     if(change*lateralGap>0.)swingRoom=FMath::Min(1.5,5.38*FMath::Abs(change));
    }
    if(leadAlong>0.&&leadAlong<19.&&(m.heading|busU)>.68&&FMath::Abs(lateralGap)<2.62+swingRoom){
     hardGap=FMath::Min(hardGap,FMath::Max(0.,leadAlong-8.32));
     if(leadAlong<10.&&trip.velocity<.4)m.waitFor=-4;
    }
    for(double x:{-4.,-2.,0.,2.,4.})follow(busP+busU*x,trip.velocity*FMath::Max(0.,busU|m.heading),5.2);
    }
   }
   const bool roll=m.queueUntil>signalClock&&m.along+.011<m.queueTo&&
     pilotMode==PilotMode::Route&&driverWaiting>5.&&FMath::Abs(car.speed)<.055&&!car.walking;
   if(roll){
    // This is only a shorter following gap to the stopped player. A
    // new crossing claim, a person or a signal can still end it early.
    const auto& self=intents[driverSlot];
    auto at=m.path.at(m.queueTo);
    if(self.active&&SeoulFlow::Body{at.p,m.path.heading(m.queueTo)}.gap(self.shape)>=1.){
     goal=FMath::Min(goal,.62);hardGap=FMath::Min(hardGap,m.queueTo-m.along);
    }else{m.queueUntil=0.;hardGap=0.;}
   }else if(!riding&&SeoulFlow::sameSurface(lastZ-.137,m.z))follow(here(),FMath::Max(0.,car.speed*(m.heading|P(cos(car.heading),sin(car.heading)))),car.walking?3.7:5.3,-5);
   if(!withBus&&car.walking&&FMath::Abs(terrain(parked)-m.z)<3.)follow(parked,0.,5.4);
   for(int k=0;k<traffic.Num();k++){
    const auto& other=traffic[k];if(k==j||!other.live||!SeoulFlow::sameSurface(other.z,m.z))continue;
    P delta=other.point-m.point;if(delta.SizeSquared()>1600)continue;
    double same=other.heading|m.heading;
    if(same>.68)follow(other.point,other.speed*same,5.2,k+1);
   }
   goal=FMath::Min(goal,safeVelocity(hardGap,0.,3.85*tyreState.grip()));
   double old=m.speed;
   m.speed=m.driver.next(old,goal,hardGap,dt,tyreState);
   m.braking=m.driver.acceleration<-.84||m.speed<.45;
   double progress=FMath::Min(hardGap,dt*(old+m.speed)*.5);
   if(m.easeBack>0.||m.yieldUntil>signalClock){
    m.braking=true;m.speed=0.;turnSignal=0;
    progress=-FMath::Min(FMath::Min(m.along,m.easeBack),dt*.82);
   }
   auto target=path.scan(m.along+progress,cursor);
   int support=bridgeEnds.support(network,target);
   P p=pt(target.p);bool deck=network.links[support].flags&2;
   bool graded=network.links[target.id].flags&SeoulRoads::Network::gradedFlag;
   double height=motorHeight(p,support,target.z);
   bool separated=graded&&FMath::Abs(height-terrain(p))>2.5;
   if(!separated&&reserved(p,2.54,m.heading)&&!reserved(m.point,2.54,m.heading)){
    // A permitted turn can cross a painted bus lane. A dedicated bus-only
    // link cannot be selected, and islands and live buses still block motion.
    bool turningAcross=false;
    if(FMath::Abs(pt(network.dir(target.id))|m.heading)<.80)
     for(const auto& cue:path.cues)if(FMath::Abs(cue.s-m.along)<10.){turningAcross=true;break;}
    if(!turningAcross||reserved(p,2.54,m.heading,true)){progress=0.;m.waitFor=-6;}
   }
   if(!roadClear(p,.92,height+.137,deck)){
    if(measureCosts&&m.waitFor!=-8&&m.stationary<.15){
     const auto h=height+.137;
     const auto test=layerAt(p,h,1.12,.86);
     UE_LOG(LogTemp,Display,TEXT("PILOT_CONTACT motor=%d id=%d support=%d x=%.3f y=%.3f z=%.3f field=%.3f ground=%.3f edge=%d rail=%d bridge=%d fork=%d free=%d upper=%d strip=%d d=%.2f half=%.2f level=%.2f trench=%d"),
      j,target.id,support,p.X,p.Y,height,target.z,terrain(p),int(edgeHit(p,.92,h)),int(railwayHit(p,.92,h)),int(bridgeSolid(p,.92,h)),int(forkCushion(p,.92,h)),int(free(p,.92)),int(free(p,.92,true)),test.strip,test.distance,test.half,test.level,int(levels.aboveCut(target.p,height,.92)));
    }
    progress=0.;m.waitFor=-8;
   }
   else if(hitsPerson(p,m.point,m.heading,height)){progress=0.;m.waitFor=-9;}
   if(progress<0.&&!roomBehind(m,-progress))progress=0.;
   P bearing=m.heading;
   if(progress!=0.){
    auto prior=footprint(m);
    bearing=pt(path.bearing(m.along+progress,cursor));
    // When departing from rest, the route tangent can change abruptly
    // near a short merge. Limit the first metres to a physical turning
    // radius, then return to the normal lane tangent. Try this pose before
    // any of the vehicle, player and pedestrian clearance checks.
    if(progress>0.&&(m.stationary>2.5||m.steerUntil>m.along)){
     XY steered=SeoulFlow::rollingHeading(prior.u,xy(bearing),progress);
     if((steered-xy(bearing)).size2()>1.e-12)m.steerUntil=m.along+1.85;
     bearing=pt(steered);
    }
    SeoulFlow::Body next{xy(p),xy(bearing)};
    if(progress>0.&&m.speed<1.25&&(m.stationary>2.5||m.steerUntil>m.along)){
     for(const auto& other:traffic)if(other.live&& &other!=&m&&other.speed<.04&&other.stationary>2.5&&
        (other.point-p).SizeSquared()<36.&&SeoulFlow::sameSurface(m.z,other.z)){
      const auto neighbour=footprint(other);
      if(SeoulFlow::leaveStraight(prior,next,neighbour))next.u=prior.u;
      else if(!SeoulFlow::followApproach(prior,next,neighbour,progress))continue;
      bearing=pt(next.u);m.steerUntil=m.along+1.85;break;
     }
    }
    // Leave a gap around a slow or stopped car, even before steering. The
    // rear overhang can swing as it exits the junction. Otherwise a
    // merging driver can close to the hard body margin between two
    // updates, boxing the turning driver in. Always allow separation.
    auto interferes=[&](const SeoulFlow::Body& obstacle,bool slowDriver=false,const Motor* motorAhead=nullptr){
     if((obstacle.p-next.p).size2()>12.*12.)return false;
     double gap=next.gap(obstacle);
     double clearance=SeoulFlow::approachGap(next,obstacle,slowDriver,progress>0.);
     if(motorAhead&&progress>0.&&gap<.49&&!motorHasTurn(j,int(motorAhead-traffic.GetData())))
      clearance=FMath::Max(clearance,SeoulFlow::mergeGap(next,obstacle,motorAhead->speed));
     if(motorAhead&&progress>0.&&gap<1.8&&
        (SeoulFlow::tailSwing(prior,next,intents[motorAhead-traffic.GetData()])||
         (gap<.72&&SeoulFlow::closingCorner(prior,next,obstacle,motorAhead->speed,[&](double step){
          double at=motorAhead->along+step;
          return SeoulFlow::Body{motorAhead->path.at(at).p,motorAhead->path.heading(at)};
         })))&&
        // A stopped neighbour has explicitly granted this driver the
        // gap. Recheck its actual body over the next 8.4 m before we
        // ignore only its future swing. Current clearance still applies.
        !motorHasTurn(j,int(motorAhead-traffic.GetData())))return true;
     if(slowDriver&&progress>0.&&m.speed<1.2&&holdsForMotor(j)&&
        (obstacle.p-xy(here())).size2()<.0001){
      // The only relaxed forecast is the waiting agent's future swing.
      // Each actual pose must clear its stationary body by at least 15 cm.
      return gap<.15||SeoulFlow::blocksExit(gap,prior.gap(obstacle),true);
     }
     if(slowDriver&&progress>0.&&next.u.dot(obstacle.p-next.p)>1.&&
        std::abs(next.u.dot(obstacle.u))<.24)
      clearance=FMath::Max(clearance,.39);
     return gap<clearance&&gap<prior.gap(obstacle)-1.e-6;
    };
    if(!car.walking&&!riding&&!withBus&&SeoulFlow::sameSurface(lastZ-.137,m.z)&&interferes(personalSpace(here(),P(cos(car.heading),sin(car.heading))),std::abs(car.speed)<2.5)){
     m.waitFor=-5;progress=0.;
    }else if(service>=0&&FMath::Abs(m.z-busZ)<2.7&&interferes({xy(busP),xy(busU),5.38,1.33})){
     m.waitFor=-7;progress=0.;
    }
    for(const auto& other:traffic)if(other.live&& &other!=&m&&SeoulFlow::sameSurface(m.z,other.z)){
     if((other.point-p).SizeSquared()<36.&&interferes(footprint(other),false,&other)){m.waitFor=int(&other-traffic.GetData())+1;progress=0;break;}
    }
   }
   double arc=0.;
   if(m.easeBack>0.){
    if(progress>=-1.e-5||m.along+progress<=.001)m.easeBack=0.;
    else m.easeBack=FMath::Max(0.,m.easeBack+progress);
    if(m.easeBack<=.001){m.easeBack=0.;m.yieldUntil=FMath::Max(m.yieldUntil,signalClock+2.6);}
   }
   m.queueReset=FMath::Max(0.,m.queueReset-FMath::Max(0.,progress));
   m.stationary=FMath::Abs(progress)<dt*.12?m.stationary+dt:0.;
   if(FMath::Abs(progress)<1.e-5&&dt>0){m.speed=0;queued++;}
   else{
    if(target.id!=currentStep.id)passes++;
    m.along+=progress;trafficMetres+=FMath::Abs(progress);
    if(j<driverSlot)grants[j].consume(progress);
    P nextHeading=bearing;
    if(FMath::Abs(progress)>.0001)arc=atan2(cross(m.heading,nextHeading),m.heading|nextHeading)/progress;
    m.point=p;m.heading=nextHeading;m.z=height;
   }
   if(m.along>=path.length()-.12&&(m.point-here()).SizeSquared()>98.*98.){m.retire();continue;}
   if(m.speed<.3)m.braking=true;
   if(pilotFleet)continue; // The collision poses and braking have already advanced.
   if(m.lit!=m.braking&&m.tailSlot>=0){
    m.lit=m.braking;
    m.body->SetMaterial(m.tailSlot,owner->Palette[m.lit?BrakeLamp:RearDiode].Get());
   }
   double slope=(path.at(m.along+1.5).z-path.at(m.along-1.5).z)/3.;
   m.rig.indicators(owner,fmod(signalClock+j*.14,.74)<.37?turnSignal:0);
   m.rig.roll(progress,arc,dt,m.speed,old);
   // Match visible traffic wheels to the same profile as the player's
   // car. Keep the road layer, headway and collision tests independent.
   const double yawOnRoad=atan2(m.heading.Y,m.heading.X);
   const Tile* belowCar=tiles.Find(cell(m.point));
   if(!belowCar||belowCar->humpRows.IsEmpty()||FMath::Abs(m.z-terrain(m.point))>.12){
    m.rig.stance(m.body,m.point,m.z+.135,yawOnRoad,slope);
   }else{
    const auto dims=SeoulMotor::hub[m.rig.design];double contact[4];
    const P sideDir(-m.heading.Y,m.heading.X);
    for(int wh=0;wh<4;wh++){
     const double dx=wh<2?dims.front:dims.rear;
     const P hubAt=m.point+dx*m.heading+sideDir*(wh%2?dims.track:-dims.track);
     contact[wh]=m.z+.135+slope*dx+humpContact(hubAt);
    }
    const double aheadZ=.5*(contact[0]+contact[1]);
    const double gradeAtWheels=(aheadZ-.5*(contact[2]+contact[3]))/(dims.front-dims.rear);
    const double rollAt=(contact[1]+contact[3]-contact[0]-contact[2])/(4.*dims.track);
    m.rig.stance(m.body,m.point,aheadZ-dims.front*gradeAtWheels,yawOnRoad,gradeAtWheels,rollAt,contact);
   }
  }
  timingMark(9,tickAt);
 }
