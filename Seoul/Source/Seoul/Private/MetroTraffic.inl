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
  double along=0,speed=0,z=0,pace=0;
  int tailSlot=-1;bool lit=false;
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
 struct Approach{P p,u;double w,z;int group,phase;};
 TArray<Approach> approaches;
 uint32 lastLampHash=0;
 void fleet(){
  for(int i=0;i<36;i++){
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
    for(const auto& prior:approaches)if((prior.u|u)>.92&&(prior.p-p).SizeSquared()<18.*18.)return;
    approaches.Add({p,u,e.width,terrain(p),group,network.phase(group,dir)});
   });
  }
  auto shown=[&](const Approach& a){
   auto state=lamp(signalClock,a.group,a.phase);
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
  Builder b(pos(postCentre,0.));
  for(const auto& a:approaches){
   P u=a.u,v(-u.Y,u.X),post=a.p+v*(a.w*.5+.38);
   double reach=FMath::Clamp(a.w*.31,2.35,5.8);
   P head=post-v*reach;double z=a.z;
   b.beam(Metal,post,u,terrain(post)-.25,.17,.17,z+5.69-terrain(post));
   b.beam(Metal,(head+post)*.5,v,z+5.21,reach+1.32,.125,.15);
   b.beam(Rubber,head,v,z+4.63,1.82,.32,.56);
   auto state=shown(a);
   for(int n=0;n<4;n++){
    P axis=head+v*((n-1.5)*.433)-u*.182;
    int mat=n==0&&state==Lamp::Red?RedLight:n==1&&state==Lamp::Amber?AmberLight:n==3&&state==Lamp::Green?GreenLight:Slate;
    // Short circular lens and projecting top visor, facing approaching traffic.
    auto rim=[&](int k){double t=k*PI/6.;return pos(axis+v*(.169*cos(t)),z+4.916+.169*sin(t));};
    for(int k=0;k<12;k++)b.face(mat,pos(axis,z+4.916),rim(k+1),rim(k),rim(k),P(0,0),P(1,1),true);
    b.beam(Rubber,axis-u*.044,v,z+5.09,.368,.245,.049);
   }
   double length=FMath::Clamp(a.w*.45,2.25,8.);
   auto h=[&](double x,double y){P r=a.p-u*(x+2.7)+v*y;return pos(r,terrain(r)+.178);};
   b.face(Paint,h(0,.13),h(0,length),h(.35,length),h(.35,.13),P(0,0),P(1,1),false,true);
  }
  trafficHeads=b.finish(owner);
 }
 void replenish(){
  struct Start{int id;double s,score;unsigned lane;};
  TArray<Start> pool;TSet<int> seen;
  P forward(cos(car.heading),sin(car.heading));
  unsigned serial=++generation;
  network.around(xy(here()),218.,[&](int id){
   const auto& e=network.links[id];
   if(e.width<5.5||e.len<5.||seen.Contains(id))return;
   seen.Add(id);
   int n=FMath::Clamp(int(e.len/27.),1,14);
   for(int i=0;i<n;i++){
    double s=e.len*(i+.35)/n;
    unsigned lane=1+((serial*131u+unsigned(id)*7u+unsigned(i))%6u);
    P delta=pt(network.laneAt(id,s,lane))-here();double dist=delta.Size();
    if(dist<(generation==1?24.:112.)||dist>218.)continue;
    pool.Add({id,s,dist-.38*(delta|forward)-FMath::Min(27.,e.width*1.6),lane});
   }
  });
  pool.Sort([](const Start& a,const Start& b){return a.score<b.score;});
  int ix=0;
  int remainingCars=demand.cars;
  for(auto& motor:traffic)if(motor.live)--remainingCars;
  for(int j=0;j<traffic.Num()&&remainingCars>0;j++){
   auto& m=traffic[j];if(m.live)continue;
   while(ix<pool.Num()){
    Start a=pool[ix++];auto& e=network.links[a.id];
    P p=pt(network.laneAt(a.id,a.s,a.lane));
    bool full=false;
    for(auto& other:traffic)if(other.live&&(other.point-p).SizeSquared()<104.){full=true;break;}
    if(full||reserved(p,3.6)||!free(p,1.05,e.flags&2)||nearCommuter(p,3.)||!openForSpawn(p))continue;
    auto seq=network.cruise(a.id,serial*1709+unsigned(ix)*1237,930.);
    auto route=network.trace(seq,a.s,network.links[seq.back()].len,a.lane);
    if(route.length()<115.)continue;
    m.path=MoveTemp(route);m.along=0;m.point=p;m.heading=pt(m.path.heading(0));
    m.z=network.zAt(a.id,a.s);m.speed=FMath::Min(8.4,e.speed*.72);m.pace=.71+.039*(j%7);
    m.rig.motion={};m.live=true;--remainingCars;m.braking=false;m.body->SetVisibility(true,true);break;
   }
  }
 }
 void bustle(double dt){
  using namespace SeoulRoads;
  if(year25)sampleDemand(dt);
  dt=FMath::Clamp(dt,0.,.14);signalClock+=dt;railTick(dt);
  crossStreet(dt);signals(dt);if(dutyMode)dutyAdvance(dt);else transitTick(dt);refill-=dt;
  if(refill<=0){replenish();refill=.92;}
  for(int j=0;j<traffic.Num();j++){
   auto& m=traffic[j];if(!m.live)continue;
   if((m.point-here()).SizeSquared()>264.*264.){m.retire();continue;}
   const auto& path=m.path;
   auto currentStep=path.at(m.along);
   double goal=FMath::Min(network.links[currentStep.id].speed*m.pace,16.7);
   if(year25)goal=vehicleCeiling(m.point,m.heading,goal);
   double hardGap=path.length()-m.along;
   double zebraLimit=stopBeforeStripes(m.point,m.heading,m.z,m.speed);
   if(zebraLimit<56.){
    hardGap=FMath::Min(hardGap,zebraLimit);
    if(zebraLimit<2.&&m.speed<.38)yieldTicks++;
   }
   int turnSignal=0;
   for(auto& turn:path.cues){
    double gap=turn.s-m.along;if(gap< -5.)continue;if(gap>37.)break;
    if(gap<FMath::Clamp(m.speed*3.,12.,32.))turnSignal=turn.angle>0?1:-1;
    goal=FMath::Min(goal,4.25+FMath::Max(0.,gap-4.)*.25);break;
   }
   for(auto& stop:path.stops){
    double gap=stop.s-m.along;
    if(gap<0)continue;
    if(gap>51.)break;
    Lamp state=lamp(signalClock,stop.group,stop.phase);
    if(state==Lamp::Red||(state==Lamp::Amber&&gap>m.speed*.73)){
     hardGap=FMath::Min(hardGap,FMath::Max(0.,gap-4.98));
     if(gap<8&&m.speed<.35)redWaits++;
    }
    break;
   }
   auto follow=[&](P other,double speed,double gap){
    P d=other-m.point;double ahead=d|m.heading;
    if(ahead<=0||ahead>40.||FMath::Abs(cross(m.heading,d))>2.22)return;
    hardGap=FMath::Min(hardGap,FMath::Max(0.,ahead-gap));
    goal=FMath::Min(goal,FMath::Max(0.,speed+(ahead-gap-1.65-m.speed*.92)*.72));
   };
   if(service>=0&&FMath::Abs(m.z-busZ)<2.8){
    for(double x:{-4.,-2.,0.,2.,4.})follow(busP+busU*x,trip.velocity*FMath::Max(0.,busU|m.heading),5.2);
   }
   if(!riding&&FMath::Abs(lastZ-m.z)<2.7)follow(here(),FMath::Max(0.,car.speed*(m.heading|P(cos(car.heading),sin(car.heading)))),car.walking?3.7:5.3);
   if(!withBus&&car.walking&&FMath::Abs(terrain(parked)-m.z)<3.)follow(parked,0.,5.4);
   for(int k=0;k<traffic.Num();k++){
    const auto& other=traffic[k];if(k==j||!other.live||FMath::Abs(other.z-m.z)>2.8)continue;
    P delta=other.point-m.point;if(delta.SizeSquared()>1600)continue;
    double same=other.heading|m.heading;
    if(same>.55)follow(other.point,other.speed*same,5.2);
    else if(same>-.82){
     double det=cross(m.heading,other.heading);
     if(FMath::Abs(det)<.2)continue;
     double ours=cross(delta,other.heading)/det,theirs=cross(delta,m.heading)/det;
     if(ours>0&&ours<23.&&theirs> -3.&&theirs<22.){
      double t=ours/FMath::Max(m.speed,3.),q=theirs/FMath::Max(other.speed,3.);
      if((theirs<3.||other.speed>.75)&&FMath::Abs(t-q)<1.95&&(q<t-.12||(FMath::Abs(q-t)<=.12&&k<j)))hardGap=FMath::Min(hardGap,FMath::Max(0.,ours-4.));
     }
    }
   }
   goal=FMath::Min(goal,safeVelocity(hardGap,0.));
   double old=m.speed;m.speed=approach(old,goal,dt);m.braking=(goal+.45<old||m.speed<.45);
   double progress=FMath::Min(hardGap,dt*(old+m.speed)*.5);
   auto target=path.at(m.along+progress);
   P p=pt(target.p);bool deck=network.links[target.id].flags&2;
   if((reserved(p,2.54,m.heading)&&!reserved(m.point,2.54,m.heading))||busBlock(p,1.17)||!free(p,.92,deck)||hitsPerson(p,m.point,m.heading,m.z))progress=0;
   if(progress>0){
    for(const auto& other:traffic)if(other.live&& &other!=&m&&FMath::Abs(m.z-other.z)<2.7){
     P d=other.point-p;
     if(FMath::Abs(d|m.heading)<4.6&&FMath::Abs(cross(m.heading,d))<1.96&&d.SizeSquared()<(other.point-m.point).SizeSquared()){progress=0;break;}
    }
   }
   double arc=0.;
   if(progress<1.e-5&&dt>0){m.speed=0;queued++;}
   else{
    if(target.id!=currentStep.id)passes++;
    m.along+=progress;trafficMetres+=progress;
    P nextHeading=pt(path.heading(m.along));
    if(progress>.0001)arc=atan2(cross(m.heading,nextHeading),m.heading|nextHeading)/progress;
    m.point=p;m.heading=nextHeading;m.z=deck?FMath::Max(terrain(p),target.z):terrain(p);
   }
   if(m.along>=path.length()-.12&&(m.point-here()).SizeSquared()>98.*98.){m.retire();continue;}
   if(m.speed<.3)m.braking=true;
   if(m.lit!=m.braking&&m.tailSlot>=0){
    m.lit=m.braking;
    m.body->SetMaterial(m.tailSlot,owner->Palette[m.lit?BrakeLamp:RearDiode].Get());
   }
   double slope=(path.at(m.along+1.5).z-path.at(m.along-1.5).z)/3.;
   m.rig.indicators(owner,fmod(signalClock+j*.14,.74)<.37?turnSignal:0);
   m.rig.roll(progress,arc,dt,m.speed,old);
   m.rig.stance(m.body,m.point,m.z+.135,atan2(m.heading.Y,m.heading.X),slope);
  }
 }
