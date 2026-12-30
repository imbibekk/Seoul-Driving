// A site belongs to the immutable sidewalk database. Only nearby pairs have
// meshes, walking state and a demand-actuated signal phase.
 struct Stripe {
  P p,u,v;double half,depth,exits[2];bool signal;int siteIndex=-1,siteRecord=-1;
  bool actors=true,registered=false;
  SeoulFlow::WalkClock paired;
  uint64 fittedWay=0;
  double width=3.12;
  double extra()const{return FMath::Max(0.,(width-3.12)*.5);}
 };
 TMap<FIntPoint,TArray<Stripe>> stripes;
 // The bridge approach can rise a few centimetres above its terrain
 // bank. Follow only the short slab bound to this surveyed crossing.
 // A parallel road, overpass or tunnel is never a substitute.
 double stripeSeat(const Stripe& z,P foot)const{
  const double base=terrain(foot);
  if(!namsanActive)return base;
  auto* tile=tiles.Find(cell(z.p));
  if(!tile||tile->landingRoads.IsEmpty())return base;
  const auto* fit=crossingFit(z.siteIndex);
  if(!fit)return base;
  double limit=.125,level=base;
  for(const auto& pair:tile->landingRoads)if(pair.Value==fit->road){
   const auto& e=tile->roads[pair.Key];
   const P d=e.b-e.a;
   const double s=project(z.p,e.a,d);
   const double error=(e.a+d*s-z.p).Size();
   if(error>limit||FMath::Abs(d.GetSafeNormal()|z.u)<.995||FMath::Abs(z.half-e.w)>.08)continue;
   limit=error;
   level=deckProfile(base,e.a,e.b,e.za,e.zb,project(foot,e.a,d),foot);
  }
  return level;
 }
 struct Junction {
  const Stripe* lane=nullptr;
  SeoulWalk::Crossing phase;
  SeoulWalk::Commuter legs[2];
  int lamp=-1;bool actors=false;
  double nextRequest=0.;
  SeoulFlow::WalkClock clock;
 };
 Junction junctions[6]{};
 int traversals=0,yieldTicks=0,occupiedFrames=0,walkCycles=0;
 P lastSearch{1.e8,1.e8};
 UProceduralMeshComponent* walkHeads=nullptr;
 bool loadZebras(){
  if(readZebras())return true;
  // Refuse a mixed snapshot at startup. Never run with a half-applied
  // set of crossings, and identify the failed layer to the packager.
  UE_LOG(LogTemp,Error,TEXT("Invalid Seoul crossing data. Check Banks, PilotWalkSites, PilotWalkLinks and the corresponding road survey."));
  return false;
 }
 bool readZebras(){
  Bytes f;if(!f.load(TEXT("crossings.bin"))||f.i()!=0x53435731)return false;
  int n=f.i();if(n<1||n>SeoulRoads::Network::crossingRecordCount||f.b.Num()!=8+n*36)return false;
  Bytes banks;
  if(!banks.load(TEXT("Footways/Banks.bin"))||banks.i()!=0x46424B31||banks.i()!=n)return false;
  int extra=banks.i();
  if(extra<0||extra>20000||banks.b.Num()!=12+n*12+extra*40)return false;
  Bytes walkPairs;SeoulFlow::WalkAssignment binding;
  int linksLeft=0;
  if(!originalRoutes&&!priorSurvey){
   if(!walkPairs.load(TEXT("PilotWalkLinks.bin"))||walkPairs.i()!=0x314c5750)return false;
   linksLeft=walkPairs.i();
   if(linksLeft<1||linksLeft>n+extra||walkPairs.b.Num()!=8+40*linksLeft||
      !binding.read(walkPairs,0,n+extra))return false;
  }
  Bytes records;
  if(!records.load(TEXT("PilotWalkSites.bin"))||records.i()!=0x31575150)return false;
  int remainingRecords=records.i();
  if(remainingRecords<1||remainingRecords>n||records.b.Num()!=8+remainingRecords*32)return false;
  int nextRecord=records.i();
  groundMarks.Empty();adjustedCrossings=0;
  int bindings=0,enabled=0;
  for(int i=0;i<n+extra;i++){
   auto& source=i<n?f:banks;
   Stripe z;z.siteIndex=i;z.p=source.point();z.u=source.point();z.v=P(-z.u.Y,z.u.X);z.half=source.f();z.depth=source.f();
   z.exits[0]=source.f();z.exits[1]=source.f();z.signal=source.f()>1.5f;
   if(i<n){
    int use=banks.i();if(use<0||use>1)return false;
    z.actors=use==1;z.exits[0]=banks.f();z.exits[1]=banks.f();
    if(i==nextRecord){
     z.siteRecord=records.i();
     P centre=records.point(),axis=records.point();
     double half=records.f(),width=records.f();
     if(!z.actors||!z.signal||z.siteRecord<0||z.siteRecord>=SeoulRoads::Network::crossingRecordCount||
        centre.ContainsNaN()||axis.ContainsNaN()||(centre-z.p).SizeSquared()>.001*.001||
        (axis-z.u).SizeSquared()>.0001*.0001||!(FMath::Abs(z.half-half)<.001&&FMath::Abs(width-z.width)<.001))return false;
     if(!originalRoutes&&!priorSurvey)
      SeoulFlow::WalkClock::fitBanks(network,z.siteRecord,z.half,z.depth);
     nextRecord=--remainingRecords?records.i():n;
     if(nextRecord<=i||nextRecord>n)return false;
    }
   }else{
    z.registered=true;z.width=banks.f();
   }
   if(linksLeft&&i==binding.site){
    z.paired=binding.bind(network,i,xy(z.p),xy(z.u),z.half,z.width);
    if(!z.signal||!z.actors||z.paired.group<0||z.siteRecord>=0)return false;
    if(--linksLeft&&!binding.read(walkPairs,0,n+extra))return false;
   }
   if(!applyCrossingFit(z))return false;
   if(namsanActive&&i==479){
    // One signalized crossing at the former CJ gate. The retired district
    // marker was projected across the entire road beyond the intersection.
    // Replace its two commuters before the active junction list is built.
    if(!z.actors||z.signal||z.registered||z.paired.group>=0||z.siteRecord>=0||
       (z.p-P(-11702.576,802.530)).Size()>.02||FMath::Abs(z.half-10.1)>.01)return false;
    if(network.links.size()<=19564||network.links[19560].way!=517278694||
       network.links[19564].way!=517278694||network.nodes[network.links[19560].b].signal!=7029||
       network.nodes[network.links[19564].b].signal!=7029)return false;
    int aspect=network.phase(7029,network.dir(19560));
    if(aspect!=network.phase(7029,network.dir(19564)))return false;
    z.p=P(SeoulReturns::gx,SeoulReturns::gy);
    z.u=P(SeoulReturns::ux,SeoulReturns::uy);z.v=P(-z.u.Y,z.u.X);
    z.signal=true;z.paired={7029,aspect};z.depth=11.50;z.width=SeoulReturns::width;
   }
   if(z.actors)enabled++;
   if(z.p.ContainsNaN()||z.u.ContainsNaN()||FMath::Abs(z.u.SizeSquared()-1.)>.001||
      !(z.half>=2.4&&z.depth>z.half&&z.depth<=(z.registered?28.:13.)&&z.width>=(surveyedCrossings()&&crossingFit(i)?2.4:3.1)&&z.width<60.)||
      !FMath::IsFinite(z.exits[0]+z.exits[1]))return false;
   if(auto* key=walkSignals.Find(i)){
    if(!z.signal||!monitored.IsValidIndex(key->X)||(z.p-monitored[key->X].centre).Size()>54.)return false;
    ++bindings;
   }
   stripes.FindOrAdd(cell(z.p)).Add(z);
  }
  if(remainingRecords||records.n!=records.b.Num()||bindings!=walkSignals.Num()||banks.n!=banks.b.Num()||f.n!=f.b.Num())return false;
  if(linksLeft||adjustedCrossings!=(surveyedCrossings()?SeoulCrossings::count:0))return false;
  UE_LOG(LogTemp,Display,TEXT("CROSSING_GROUND_LOADED %d"),adjustedCrossings);
  UE_LOG(LogTemp,Display,TEXT("FOOTWAY_CROSSINGS %d active, %d registered additions"),enabled,extra);
  if(checking)UE_LOG(LogTemp,Display,TEXT("WALK_DATABASE %d tiles %d"),n,stripes.Num());
  return true;
 }
 void resetZebras(){
  for(auto& pair:junctions)pair=Junction{};
  for(auto& q:commuters){q.live=false;q.visible(false);}
  if(walkHeads){walkHeads->DestroyComponent();walkHeads=nullptr;}
  lastSearch=P(1.e8,1.e8);
 }
 bool nearCommuter(P p,double r)const{
  for(auto& q:commuters)if(q.live&&(q.p-p).SizeSquared()<r*r)return true;
  return false;
 }
 bool hitsPerson(P p,P old,P dir,double z)const{
  auto intersects=[&](const Local& w){
   P d=w.p-p;
   return w.live&&d.SizeSquared()<9.1&&FMath::Abs(d|dir)<2.66&&FMath::Abs(cross(dir,d))<1.24&&
    d.SizeSquared()<(w.p-old).SizeSquared()&&FMath::Abs(z-terrain(w.p))<2.55;
  };
  for(const auto& c:commuters)if(intersects(c))return true;
  for(const auto& c:walkers)if(intersects(c))return true;
  return false;
 }
 bool openForSpawn(P p)const{
  for(auto& j:junctions)if(j.lane){
   auto& z=*j.lane;P d=p-z.p;
   if(FMath::Abs(d|z.u)<6.4+z.extra()&&FMath::Abs(d|z.v)<z.depth)return false;
  }
  return true;
 }
 double stopBeforeStripes(P p,P dir,double ground,double speed,SeoulFlow::StripeHold::Limit* stripeResult=nullptr)const{
  SeoulFlow::StripeHold::Limit nearestStripe;
  for(auto& j:junctions)if(j.lane&&j.phase.hold()){
   auto& z=*j.lane;P d=p-z.p;
   if(d.SizeSquared()>71.*71.||FMath::Abs(ground-terrain(z.p))>4.8)continue;
   double extra=z.extra();
   if(z.registered&&(z.p-measuredZebra).SizeSquared()<.25&&FMath::Abs(dir.X)>.82){
    // The two incoming bars are located independently in the lane survey.
    // Project to the actual bar on this approach and leave bumper clearance.
    double centre=-(d|z.u)/(dir|z.u);
    double bar=(paintLimits[dir.X>0.?1:2]-p.X)/dir.X;
    extra=FMath::Max(extra,centre-bar+3.18-5.48);
   }
   const double gap=SeoulWalk::Crossing::gap(d|z.u,d|z.v,dir|z.u,dir|z.v,z.depth,speed,j.phase.permit(),extra);
   nearestStripe.consider(gap,j.clock,z.signal,d|z.u,d|z.v,dir|z.u,dir|z.v,z.half,z.width);
  }
  if(stripeResult)*stripeResult=nearestStripe;
  return nearestStripe.gap;
 }
 bool unoccupied(const Stripe& z)const{
  auto blocks=[&](P p,double h,double margin){
   P d=p-z.p;
   return FMath::Abs(d|z.u)<margin+z.extra()&&FMath::Abs(d|z.v)<z.depth+1.&&FMath::Abs(h-terrain(z.p))<2.8;
  };
  if(service>=0)for(double x:{-3.,0.,3.})if(blocks(busP+busU*x,busZ,3.25))return false;
  if((!car.walking||runPhase==RunPhase::Ride)&&blocks(here(),lastZ,3.82))return false;
  if(car.walking&&blocks(parked,owner->CarBody->GetComponentLocation().Z*.01,3.82))return false;
  for(const auto& m:traffic)if(m.live&&blocks(m.point,m.z,3.82))return false;
  return true;
 }
 bool populateCrossings(){
  bool removed=false;
  lastSearch=here();
  auto centre=cell(here());P facing(cos(car.heading),sin(car.heading));
  struct Candidate{const Stripe* s;double score;};
  TArray<Candidate> near;
  for(int i=-1;i<=1;i++)for(int l=-1;l<=1;l++){
   auto* list=stripes.Find(centre+FIntPoint(i,l));if(!list)continue;
   for(const auto& z:*list){
    P d=z.p-here();
    if(!jobStripe(z.p)&&(!z.actors||d.SizeSquared()>122.*122.||!free(z.p,.41)))continue;
    near.Add({&z,d.Size()-.57*(d|facing)-(jobStripe(z.p)?900.:0.)});
   }
  }
  near.Sort([](const Candidate& a,const Candidate& b){return a.score<b.score;});
  for(int k=0;k<6;k++){
   auto& j=junctions[k];
   if(j.lane&&(jobStripe(j.lane->p)||(j.actors&&(j.lane->p-here()).SizeSquared()<151.*151.)))continue;
   if(j.lane){
    for(int n=0;n<2;n++){auto& q=commuters[k*2+n];q.live=false;q.visible(false);}
    j=Junction{};removed=true;
   }
   for(auto& candidate:near){
    const auto& z=*candidate.s;
    bool taken=false;
    for(auto& o:junctions)if(o.lane&&(o.lane->p-z.p).SizeSquared()<(jobStripe(z.p)?.25:23.*23.))taken=true;
    if(taken)continue;
    bool usable=z.actors;
    for(int bank=0;bank<2&&usable;bank++){
     P edge=z.p+z.v*(2*bank-1)*z.depth;
     double a=FMath::Min(-.72,z.exits[bank]),h=FMath::Max(.72,z.exits[bank]);
     int steps=FMath::CeilToInt((h-a)*2.);
     for(int sampleIndex=0;sampleIndex<=steps;sampleIndex++){
      P bankPoint=edge+z.u*FMath::Lerp(a,h,double(sampleIndex)/steps);
      // A waiting person needs room beside the outer corner of a
      // turning vehicle, even when the lane centre stops at the junction.
      if(!clearOfTraffic(bankPoint,.67)||inReservation(bankPoint)||!free(bankPoint,.41)){usable=false;break;}
     }
    }
    // Retain the mission's right of way if the waiting area is obstructed.
    // No actor can be created on an unverified landing, even during a job.
    if(!usable&&!jobStripe(z.p))continue;
    j.lane=&z;j.phase.controlled=z.signal;j.actors=usable;
    j.clock=usable&&z.paired.group>=0?z.paired:usable&&(z.registered||z.siteRecord>=0)&&z.signal?
     SeoulFlow::WalkClock::match(network,xy(z.p),xy(z.u),z.half,z.width,z.siteRecord,z.fittedWay):SeoulFlow::WalkClock{};
    if(!usable)break;
    for(int n=0;n<2;n++){
     auto& q=commuters[2*k+n];auto& leg=j.legs[n];
     leg.start(2*n-1,z.depth,z.exits[n],1.24+.067*((k*2+n*3)%7),3.4+.61*((k+n*2)%6));
     q.p=z.p+z.u*leg.x+z.v*leg.y;
     q.u=z.u*leg.ux;q.yaw=atan2(q.u.Y,q.u.X);
     q.blend=1.;q.pause=0.;q.delay=0.;q.velocity=0.;q.live=true;
     q.visible(true);
    }
    break;
   }
  }
  return removed;
 }
 void crossStreet(double dt){
  using namespace SeoulWalk;
  bool changed=(here()-lastSearch).SizeSquared()>12.*12.&&populateCrossings(),active=false;
  for(int k=0;k<6;k++){
   auto& j=junctions[k];if(!j.lane)continue;
   active=true;auto& z=*j.lane;
   bool pending=j.actors?(j.legs[0].waiting()&&j.legs[1].waiting()):jobStripe(z.p);
   bool complete=j.actors?(j.legs[0].clear()&&j.legs[1].clear()):j.phase.elapsed>5.;
   bool empty=unoccupied(z);auto previous=j.phase.phase;
   // If queued traffic occupies the stripes throughout clearance, reopen for vehicles,
   // then retry the pending request. Never move queued walkers onto an occupied lane.
   if(j.phase.phase==Phase::Clear&&!empty&&j.phase.elapsed>7.){
    j.phase.phase=Phase::Drive;j.phase.elapsed=j.phase.quiet=0.;
   }
   if(previous!=Phase::Drive&&j.phase.phase==Phase::Drive)
    j.nextRequest=signalClock+(z.signal?15.:8.);
   int gate=-1;
   if(j.actors&&fieldNow>0&&z.signal&&!jobStripe(z.p)){
    if(auto* key=walkSignals.Find(z.siteIndex)){
     const auto& site=monitored[key->X];
     double delay=previous==Phase::Drive?3.6:previous==Phase::Slow?3.6-j.phase.elapsed:
        previous==Phase::Clear?.7-j.phase.quiet:0.;
     double needed=FMath::Max(0.,delay)+2.*z.depth/FMath::Min(j.legs[0].rate,j.legs[1].rate)+.35;
     gate=site.packet.walking(key->Y,fieldNow,needed);
     if(gate>=0)++governedWalks;
     if(gate==0&&pending)++governedHolds;
    }
   }
   // A simulated pedestrian call must leave a usable vehicle interval.
   // Real controller windows and task crossings retain their own timing.
   bool paced=!jobStripe(z.p)&&gate<0;
   if(paced&&pending&&j.phase.phase==Phase::Drive){
    const auto* live=j.clock.group>=0?byGroup.Find(j.clock.group):nullptr;
    pending=j.clock.due(signalClock,j.nextRequest,live&&monitored[*live].blending,junctionClock);
   }
   j.phase.step(dt,pending,empty,complete&&!keepLaneClosed(z.p),gate!=0);
   if(paced&&previous==Phase::Release&&j.phase.phase==Phase::Drive)
    j.nextRequest=signalClock+(z.signal?15.:8.);
   if(gate==2&&previous!=j.phase.phase&&j.phase.permit())++governedStarts;
   if(previous!=j.phase.phase&&j.phase.permit()){walkCycles++;if(!empty)occupiedFrames++;}
   if(j.actors)for(int n=0;n<2;n++){
    auto& leg=j.legs[n];auto& q=commuters[2*k+n];
    auto old=leg.state;
    leg.step(dt,z.depth,z.exits[0],z.exits[1],j.phase.permit());
    if(old==Stage::Traverse&&leg.state==Stage::Depart)traversals++;
    q.p=z.p+z.u*leg.x+z.v*leg.y;
    q.u=z.u*leg.ux+z.v*leg.uy;
    // Forecast the actual move, including a short final step. Never
    // report a resting pedestrian as walking into the next traffic lane.
    q.velocity=dt>1.e-6?leg.metres/dt:0.;
    // Look both ways from the kerb. The signal and occupancy check
    // remain the only authorities to enter the crossing.
    if(old!=leg.state)q.nextGlance=0.;
    q.nextGlance+=dt;
    const bool atKerb=leg.waiting();
    const double scan=atKerb?.84*sin((q.nextGlance+.33*n)*2.85):0.;
    q.glance.advance(dt,scan,atKerb?-.035:0.,0.);
    double goal=atan2(q.u.Y,q.u.X);
    q.yaw+=FMath::Clamp(std::remainder(goal-q.yaw,2.*PI),-dt*6.,dt*6.);
    q.phase+=leg.metres/people.clips[people.people[q.outfit].cycle].stride;
    q.blend+=(double(leg.metres>.0001)-q.blend)*(1.-exp(-dt*11.));
    if(pilotFleet)continue; // Only pose and mesh placement remain.
    double clearance=FMath::SmoothStep(z.half-.07,z.depth,FMath::Abs(leg.y));
    double floorZ=FMath::Lerp(stripeSeat(z,q.p)+.197,pavementLevel(q.p)+.012,clearance);
    q.mesh->SetWorldLocationAndRotation(pos(q.p,floorZ)*100.,FRotator(0,FMath::RadiansToDegrees(q.yaw),0));
    double d=(q.p-here()).Size();
    q.delay-=dt;
    if(!parade&&q.delay<=0&&!aerial&&(d<51.||q.mesh->WasRecentlyRendered(.2f))){
     q.delay=d<32.?1./36.:d<73.?1./18.:1./10.;pose(q,false);
    }
   }
   int code=int(j.phase.phase)*100;
   if(j.phase.permit())code+=remainingBars(j);
   if(j.lamp!=code){changed=true;j.lamp=code;}
  }
  if(changed||(!active&&walkHeads)){poleTimer=0.;if(!pilotFleet)renderCrossings();}
 }
 int remainingBars(const Junction& j)const{
  if(!j.actors)return j.phase.permit()?1:0;
  double remaining=0;
  for(const auto& q:j.legs)if(!q.clear())remaining=FMath::Max(remaining,j.lane->depth-q.y*(-q.side));
  if(keepLaneClosed(j.lane->p))remaining=FMath::Max(remaining,1.);return FMath::Clamp(FMath::CeilToInt(remaining*4./j.lane->depth),0,8);
 }
 void renderCrossings(){
  if(walkHeads){walkHeads->ClearAllMeshSections();walkHeads->DestroyComponent();walkHeads=nullptr;}
  Builder b(pos(here(),0));
  for(auto& j:junctions)if(j.lane){
   auto& z=*j.lane;
   for(double side:{-1.,1.}){
    P forward=z.u*side,axis=z.v*side;
    P kerb=z.p+axis*(z.half+.48);
    for(int t=-4;t<=4;t++){
     P p=kerb+forward*(t*.322);
     double h=terrain(p)+.145;
     b.beam(Gold,p,forward,h,.312,.422,.012);
     for(double a:{-.104,0.,.104})for(double c:{-.12,0.,.12})
      b.beam(Gold,p+forward*a+axis*c,forward,h+.012,.044,.044,.008);
    }
    if(!z.signal)continue;
    P post=kerb+forward*(2.52+z.extra());
    if(z.registered&&!free(post,.38))continue;
    if(nativeSites)if(const auto* fixed=bankSites.Find(2*z.siteIndex+(side>0.?1:0)))post=*fixed;
    double base=terrain(post);
    b.beam(Metal,post,forward,base-.15,.145,.145,5.78);
    b.beam(Slate,post,forward,base+.08,.23,.22,.58);
    b.beam(Gold,post,forward,base+.76,.153,.153,.083);
    b.beam(Rubber,post,forward,base+2.14,.475,.287,.922);
    P face=post-axis*.155;
    // Pixel figures look across the road. Lower rows form a shrinking progress strip.
    const char* stand[]={"001100","001100","000000","011110","111111","101101","001100","001100","001100","001100"};
    const char* stride[]={"000110","000110","001100","011110","101101","001100","001100","010010","110011","100001"};
    int bars=remainingBars(j);
    bool walk=j.phase.permit()&&bars>0;
    for(int row=0;row<10;row++)for(int col=0;col<6;col++){
     if((walk?stride:stand)[row][col]=='0')continue;
     b.beam(walk?GreenLight:RedLight,face+forward*((col-2.5)*.054),forward,base+2.91-row*.052,.057,.035,.054);
    }
    for(int bit=0;bit<8;bit++)b.beam(walk&&bit<bars?GreenLight:Metal,face+forward*((bit-3.5)*.05),forward,base+2.244,.039,.038,.078);
    P head=post-axis*FMath::Min(z.half*.66+1.24,7.25);
    b.beam(Metal,(head+post)*.5,axis,base+5.38,(head-post).Size()+1.24,.108,.135);
    b.beam(Rubber,head,axis,base+4.825,1.76,.352,.58);
    int colour=j.phase.phase==SeoulWalk::Phase::Drive?2:j.phase.phase==SeoulWalk::Phase::Slow?1:0;
    for(int k=0;k<3;k++){
     auto centre=pos(head+axis*((k-1)*.526)-forward*.183,base+5.12);
     auto rim=[&](int r){double angle=r*PI/8;return centre+pos(axis*(.192*cos(angle)),.192*sin(angle));};
     int mat=k==colour?(k==0?RedLight:k==1?AmberLight:GreenLight):Slate;
     for(int r=0;r<16;r++)b.face(mat,centre,rim(r+1),rim(r),rim(r),P(0,0),P(1,1),true);
     b.beam(Rubber,head+axis*((k-1)*.526)-forward*.224,axis,base+5.322,.487,.288,.055);
    }
   }
  }
  if(b.parts[Gold].ProcVertexBuffer.Num())walkHeads=b.finish(owner);
 }
