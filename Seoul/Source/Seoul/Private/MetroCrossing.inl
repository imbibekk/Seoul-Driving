// A site belongs to the immutable sidewalk database. Only nearby pairs have
// meshes, walking state and a demand-actuated signal phase.
 struct Stripe {
  P p,u,v;double half,depth,exits[2];bool signal;int siteIndex=-1;
 };
 TMap<FIntPoint,TArray<Stripe>> stripes;
 struct Junction {
  const Stripe* lane=nullptr;
  SeoulWalk::Crossing phase;
  SeoulWalk::Commuter legs[2];
  int lamp=-1;
 };
 Junction junctions[6]{};
 int traversals=0,yieldTicks=0,occupiedFrames=0,walkCycles=0;
 P lastSearch{1.e8,1.e8};
 UProceduralMeshComponent* walkHeads=nullptr;
 bool loadZebras(){
  Bytes f;if(!f.load(TEXT("crossings.bin"))||f.i()!=0x53435731)return false;
  int n=f.i();if(n<1||n>40281||f.b.Num()!=8+n*36)return false;
  for(int i=0;i<n;i++){
   Stripe z;z.siteIndex=i;z.p=f.point();z.u=f.point();z.v=P(-z.u.Y,z.u.X);z.half=f.f();z.depth=f.f();
   z.exits[0]=f.f();z.exits[1]=f.f();z.signal=f.f()>1.5f;
   if(z.p.ContainsNaN()||z.u.ContainsNaN()||FMath::Abs(z.u.SizeSquared()-1.)>.001||z.half<2.4||z.depth>13.||z.depth<=z.half)return false;
   stripes.FindOrAdd(cell(z.p)).Add(z);
  }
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
   if(FMath::Abs(d|z.u)<6.4&&FMath::Abs(d|z.v)<z.depth)return false;
  }
  return true;
 }
 double stopBeforeStripes(P p,P dir,double ground,double speed)const{
  double limit=1.e6;
  for(auto& j:junctions)if(j.lane&&j.phase.hold()){
   auto& z=*j.lane;P d=p-z.p;
   if(d.SizeSquared()>71.*71.||FMath::Abs(ground-terrain(z.p))>4.8)continue;
   limit=FMath::Min(limit,SeoulWalk::Crossing::gap(d|z.u,d|z.v,dir|z.u,dir|z.v,z.depth,speed,j.phase.permit()));
  }
  return limit;
 }
 bool unoccupied(const Stripe& z)const{
  auto blocks=[&](P p,double h,double margin){
   P d=p-z.p;
   return FMath::Abs(d|z.u)<margin&&FMath::Abs(d|z.v)<z.depth+1.&&FMath::Abs(h-terrain(z.p))<2.8;
  };
  if(service>=0)for(double x:{-3.,0.,3.})if(blocks(busP+busU*x,busZ,3.25))return false;
  if(!car.walking&&blocks(here(),lastZ,3.82))return false;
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
    if(!jobStripe(z.p)&&(d.SizeSquared()>122.*122.||!free(z.p,.41)))continue;
    near.Add({&z,d.Size()-.57*(d|facing)-(jobStripe(z.p)?900.:0.)});
   }
  }
  near.Sort([](const Candidate& a,const Candidate& b){return a.score<b.score;});
  for(int k=0;k<6;k++){
   auto& j=junctions[k];
   if(j.lane&&(jobStripe(j.lane->p)||(j.lane->p-here()).SizeSquared()<151.*151.))continue;
   if(j.lane){
    for(int n=0;n<2;n++){auto& q=commuters[k*2+n];q.live=false;q.visible(false);}
    j=Junction{};removed=true;
   }
   for(auto& candidate:near){
    const auto& z=*candidate.s;
    bool taken=false;
    for(auto& o:junctions)if(o.lane&&(o.lane->p-z.p).SizeSquared()<(jobStripe(z.p)?.25:23.*23.))taken=true;
    if(taken)continue;
    for(int bank=0;bank<2;bank++){
     P edge=z.p+z.v*(2*bank-1)*z.depth;
     if(!jobStripe(z.p)&&(!free(edge,.46)||!free(edge+z.u*z.exits[bank],.47)))taken=true;
    }
    if(taken)continue;
    j.lane=&z;j.phase.controlled=z.signal;
    for(int n=0;n<2;n++){
     auto& q=commuters[2*k+n];auto& leg=j.legs[n];
     leg.start(2*n-1,z.depth,z.exits[n],1.24+.067*((k*2+n*3)%7),3.4+.61*((k+n*2)%6));
     q.p=z.p+z.u*leg.x+z.v*leg.y;
     q.u=z.u*leg.ux;q.yaw=atan2(q.u.Y,q.u.X);
     q.blend=1.;q.pause=0.;q.delay=0.;q.live=true;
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
   bool pending=j.legs[0].waiting()&&j.legs[1].waiting();
   bool complete=j.legs[0].clear()&&j.legs[1].clear();
   bool empty=unoccupied(z);auto previous=j.phase.phase;
   // If queued traffic occupies the stripes throughout clearance, reopen for vehicles,
   // then retry the pending request. Never move queued walkers onto an occupied lane.
   if((service>=0||jobStripe(z.p))&&j.phase.phase==Phase::Clear&&!empty&&j.phase.elapsed>7.){
    j.phase.phase=Phase::Drive;j.phase.elapsed=j.phase.quiet=0.;
   }
   j.phase.step(dt,pending,empty,complete&&!keepLaneClosed(z.p));
   if(previous!=j.phase.phase&&j.phase.permit()){walkCycles++;if(!empty)occupiedFrames++;}
   for(int n=0;n<2;n++){
    auto& leg=j.legs[n];auto& q=commuters[2*k+n];
    auto old=leg.state;
    leg.step(dt,z.depth,z.exits[0],z.exits[1],j.phase.permit());
    if(old==Stage::Traverse&&leg.state==Stage::Depart)traversals++;
    q.p=z.p+z.u*leg.x+z.v*leg.y;
    q.u=z.u*leg.ux+z.v*leg.uy;
    double goal=atan2(q.u.Y,q.u.X);
    q.yaw+=FMath::Clamp(std::remainder(goal-q.yaw,2.*PI),-dt*6.,dt*6.);
    q.phase+=leg.metres/people.clips[people.people[q.outfit].cycle].stride;
    q.blend+=(double(leg.metres>.0001)-q.blend)*(1.-exp(-dt*11.));
    double clearance=FMath::SmoothStep(z.half-.55,z.half,FMath::Abs(leg.y));
    q.mesh->SetWorldLocationAndRotation(pos(q.p,terrain(q.p)+.197-.086*clearance)*100.,FRotator(0,FMath::RadiansToDegrees(q.yaw),0));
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
  if(changed||(!active&&walkHeads)){poleTimer=0.;renderCrossings();}
 }
 int remainingBars(const Junction& j)const{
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
    P post=kerb+forward*2.52;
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
