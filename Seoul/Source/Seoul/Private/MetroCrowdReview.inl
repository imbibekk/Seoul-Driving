// Each shortcut stands on a sidewalk facing the turn. The two nearest walkers
// use the same motion, obstacle and collision checks as the rest of the city.
struct StreetTurn{int id;double enter,leave;};
StreetTurn crossingBend{};
int streetChoice=0,streetLead=0,opposite=1;
bool crowdFilm=false,crowdReview=false;
P watchPoint=P::ZeroVector,watchAim=P::ZeroVector;
bool streetStart(int district){
 if(district<0||district>=25)return false;
 static const StreetTurn starts[25][36]={
 #include "FootwayStarts.inl"
 };
 int attempt=-1;
 for(const StreetTurn& bend:starts[district]){
  ++attempt;
  if(bend.enter<1||!walks.IsValidIndex(bend.id))continue;
  auto at=[&](double s){return walkAt(bend.id,s);};
  double mid=bend.leave+.72;
  P goal=at(mid),u=(at(mid+2.)-goal).GetSafeNormal(),side(-u.Y,u.X);
  if(!jump(goal,district))continue;
  P seat=goal+u*3.68+side*1.37;
  if(!walkSpace(seat))seat-=side*2.74;
  if(!walkSpace(seat)||!within(seat))continue;
  bool open=true;
  for(double s=mid-7.5;s<=mid+7.5;s+=.3){
   if(!walkSpace(at(s))){open=false;break;}
   if(FMath::Abs(s-mid)<2.5&&(!walkSpace(at(s)+side*.54)||!walkSpace(at(s)-side*.54))){open=false;break;}
  }
  if(!open)continue;
  car.walking=true;headView=true;first=false;aerial=false;car.x=seat.X;car.y=seat.Y;
  watchPoint=seat;watchAim=goal;car.heading=atan2(goal.Y-seat.Y,goal.X-seat.X);
  tilt=-.107;orbit=0;bool deck=false;lastZ=surface(seat,deck,true);if(deck)continue;
  if((parked-goal).Size()<3.1){
   P f(cos(parkYaw),sin(parkYaw));
   for(double offset:{5.,-5.,9.,-9.}){
    P atCar=parked+f*offset;
    if(free(atCar,1.08)&&free(atCar+f*1.8,.93)&&free(atCar-f*1.8,.93)){parked=atCar;break;}
   }
  }
  focus=P(1.e7,1.e7);illuminate(0);locate();bustle(0);footfall(0);
  streetLead=(district*7)%30;opposite=(streetLead+11)%30;
  for(auto& w:walkers)if(w.live&&((w.p-goal).Size()<9.||w.pathId==bend.id)){w.live=false;w.visible(false);}
  crossingBend=bend;streetChoice=attempt;
  auto populate=[&](){
   for(int j:{streetLead,opposite}){
    auto& w=walkers[j];
    double dir=j==streetLead?1.:-1.;
    placeWalker(w,bend.id,goal,goal,mid-dir*w.pace*4.51,dir);
   }
  };
  populate();
  // Reject blocked shortcuts, including occupied zebra crossings and street props.
  double nearest=100;
  for(int i=0;i<216;i++){
   for(int j:{streetLead,opposite})stepWalker(walkers[j],1./24.,(walkers[j].p-seat).SizeSquared());
   nearest=FMath::Min(nearest,(walkers[streetLead].p-walkers[opposite].p).Size());
  }
  if(nearest<.74||nearest>1.45||walkers[streetLead].s<mid+4.1||walkers[opposite].s>mid-4.1)continue;
  populate();footfall(0);camera(0);return true;
 }
 return false;
}
int streetTick=0,settleStreet=0;
double minSpace=100.,maxStep=0.,paceError=0.;
void crowdView(double t,int style){
 const auto& a=walkers[streetLead];const auto& b=walkers[opposite];
 P across=(watchPoint-watchAim).GetSafeNormal(),right(-across.Y,across.X);
 P eye=watchPoint,aim=watchAim;double height=1.52,look=1.02,streetFOV=60;
 if(style==0){
  aim=a.p;eye=watchPoint+right*(.54-.14*t);
  streetFOV=40.+17.*FMath::SmoothStep(0.,4.,t);look=1.06;
 }else if(style==1){
  eye=watchAim+across*3.58+right*(.56-.13*t);
  aim=FMath::Lerp(a.p,b.p,FMath::SmoothStep(3.5,5.5,t));
  look=.94;height=1.04+.41*FMath::SmoothStep(4.,8.,t);streetFOV=59.;
 }else if(style==2){
  aim=b.p;eye=watchPoint-right*.95;look=1.3;streetFOV=48.;
 }else if(style==3){
  eye=watchAim+across*1.52+right*.6;aim=watchAim;look=.4;height=6.;streetFOV=59.;
 }
 V e=pos(eye,terrain(eye)+height),to=pos(aim,terrain(aim)+look);
 owner->Eye->SetWorldLocationAndRotation(e*100.,(to-e).Rotation());owner->Eye->SetFieldOfView(streetFOV);
}
bool footStudy=false;
void groundView(const Local& who,int view,double sweep=0){
 P u(cos(who.yaw),sin(who.yaw)),v(-u.Y,u.X);
 double side=who.sidestep|v;
 if(side<0)v=-v;
 V aim=who.mesh->GetComponentLocation();
 V e=aim+pos(u*.29+v*.88,.23)*100.;
 double fov=61.;
 if(view==0){
  e=aim+pos(u*(.56+.34*sweep)+v*1.095,.308)*100.;aim.Z+=21.;fov=58.;
 }else if(view==1){
  e=aim+pos(-u*(1.34+.32*sweep)+v*.61,.32)*100.;aim.Z+=27.;fov=56.;
 }else{
  e=aim+pos(u*2.31+v*(1.98+.39*sweep),.94)*100.;aim.Z+=91.;fov=66.;
 }
#if WITH_EDITOR
 if(FParse::Param(FCommandLine::Get(),TEXT("ShoeRecut"))){
  if(view==1){
   e=who.mesh->GetComponentLocation()+pos(-u*.95-v*.75,.55)*100.;
   aim=who.mesh->GetComponentLocation()+V(0,0,20);fov=61.;
  }
  if(view==2){
   e=who.mesh->GetComponentLocation()+pos(u*2.5-v*1.36,1.13)*100.;
   aim=who.mesh->GetComponentLocation()+V(0,0,90);fov=69.;
  }
 }
#endif
 owner->Eye->SetWorldLocationAndRotation(e,(aim-e).Rotation());owner->Eye->SetFieldOfView(fov);
}
bool contactAudit(int district){
 auto count=[](USceneComponent* body){
  int n=0;
  for(USceneComponent* child:body->GetAttachChildren())if(auto* d=Cast<UDecalComponent>(child)){
   if(!d->IsRegistered()||d->IsVisible()!=body->IsVisible()||!d->GetDecalMaterial())return -10000;
   ++n;
  }
  return n;
 };
 int moving=0,parkedCount=0,crowdCount=0;
 for(auto& carSlot:traffic){
  if(count(carSlot.body)!=1)return false;
  if(carSlot.body->IsVisible())++moving;
 }
 for(auto& row:stillCars){
  if(count(row.mesh)!=1)return false;
  if(row.mesh->IsVisible())++parkedCount;
 }
 for(auto* batch:{&walkers,&commuters})for(auto& person:*batch){
  if(count(person.mesh)!=3)return false;
  if(person.mesh->IsVisible())++crowdCount;
 }
 if(count(owner->CarBody)!=5||count(coach)!=5||count(cycleParts[0])!=3||count(hero)!=2)return false;
 UE_LOG(LogTemp,Display,TEXT("CONTACT_TEST %d %d %d %d %d %d"),district,moving,parkedCount,crowdCount,traffic.Num(),stillCars.Num());
 return true;
}
void crowdTest(double dt){
 footStudy=FParse::Param(FCommandLine::Get(),TEXT("ShoeReview"));
 if(stage==9||FScreenshotRequest::IsScreenshotRequested())return;
 auto fail=[&](const TCHAR* reason){
  UE_LOG(LogTemp,Error,TEXT("CROWD_FAIL %d %s"),shot,reason);
  if(FParse::Param(FCommandLine::Get(),TEXT("StreetAudit"))){shot++;stage=0;return;}
  stage=9;FPlatformMisc::RequestExit(false);
 };
 constexpr int scenes[]={15,7,20,12};
#if WITH_EDITOR
 if(!crowdFilm&&footStudy&&FParse::Param(FCommandLine::Get(),TEXT("ShoeRecut"))){
  while(shot<25&&shot!=1&&shot!=7&&shot!=14)++shot;
 }
#endif
 if(shot>=(crowdFilm?4:25)){
  if(crowdFilm){
   if(frame!=864||!FFileHelper::SaveArrayToFile(pcm,*(review/TEXT("Street.pcm")))){fail(TEXT("write"));return;}
   UE_LOG(LogTemp,Display,TEXT("CROWD_FILM_OK %d %d %s"),shot,frame,*review);
  }
#if WITH_EDITOR
  else if(FParse::Param(FCommandLine::Get(),TEXT("ShoeRecut"))) {UE_LOG(LogTemp,Display,TEXT("SHOE_RECUT %d %s"),int(oldFeet),*review);}
#endif
  else UE_LOG(LogTemp,Display,TEXT("CROWD_OK %d %s"),shot,*review);
  stage=9;FPlatformMisc::RequestExit(false);return;
 }
 int district=crowdFilm?scenes[shot]:shot;
 int32 focusDistrict=0;
 if(footStudy&&!crowdFilm&&FParse::Value(FCommandLine::Get(),TEXT("ShoeDistrict="),focusDistrict)&&focusDistrict>=1&&focusDistrict<=25){
  if(shot>=1){UE_LOG(LogTemp,Display,TEXT("SHOE_SAMPLE %d %s"),focusDistrict,*review);stage=9;FPlatformMisc::RequestExit(false);return;}
  district=focusDistrict-1;
 }
 if(!stage){
  if(!streetStart(district)){fail(TEXT("spawn"));return;}
  if(crowdFilm)illuminate(shot==1?1:shot==3?2:0);
  hide=true;stage=1;streetTick=0;settleStreet=0;clock=0;minSpace=100.;maxStep=paceError=0;return;
 }
 auto& a=walkers[streetLead];auto& b=walkers[opposite];auto bend=crossingBend;
 if(!crowdFilm||stage==1){
  clock+=FMath::Min(dt,.1);if(clock<(stage==1?.51:.14))return;
  if(crowdFilm)stage=2;
 }
 auto sample=[&](){
  constexpr double walkStep=1./24.;
  P pa=a.p,pb=b.p;double phase=a.phase;
  if(crowdFilm){bustle(walkStep);footfall(walkStep);camera(walkStep);}
  else {
   for(int j:{streetLead,opposite})stepWalker(walkers[j],walkStep,(walkers[j].p-here()).SizeSquared());
   animationTime+=walkStep;
  }
  ++streetTick;
  minSpace=FMath::Min(minSpace,(a.p-b.p).Size());
  double moved=(a.p-pa).Size();
  maxStep=FMath::Max(maxStep,FMath::Max(moved,(b.p-pb).Size()));
  paceError=FMath::Max(paceError,FMath::Abs(moved-(a.phase-phase)*people.clips[people.people[a.outfit].cycle].stride));
  if(streetTick%4==0||streetTick==1)
   UE_LOG(LogTemp,Display,TEXT("CROWD_XY %d %d %.3f %.3f %.3f %.3f"),district,streetTick,a.p.X,a.p.Y,b.p.X,b.p.Y);
 };
 if(crowdFilm){
  sample();crowdView(streetTick/24.,1);
  if(footStudy){
   if(streetTick<=62)groundView(a,shot%2,streetTick/62.);
   else if(streetTick>=155)groundView(b,shot%2?0:2,(streetTick-155)/61.);
  }
  int16 samples[1000];streetSound(samples,1000,0.,false);pcm.Append(reinterpret_cast<uint8*>(samples),sizeof(samples));
  shutter(review/FString::Printf(TEXT("Street_%04d.png"),++frame));
  if(streetTick<216)return;
 }else if(stage<=4){
  const int when[]={0,57,108,109,174};const TCHAR* tag[]={TEXT(""),TEXT("Turn"),TEXT("Pass"),TEXT("Above"),TEXT("After")};
  while(streetTick<when[stage])sample();
  a.delay=b.delay=0.;footfall(0);camera(0);
  crowdView(streetTick/24.,stage==1?0:stage==2?1:stage==3?3:2);
  if(footStudy){
   if(stage==1)groundView(a,0);
   if(stage==3)groundView(b,1);
   if(stage==4)groundView(b,2);
  }
  if(++settleStreet<(footStudy?10:5))return;
  settleStreet=0;
  if(footStudy){
   if(stage==2&&!oldFeet&&!contactAudit(district)){fail(TEXT("contact"));return;}
   const Local& w=stage<=2?a:b;
   const auto* section=w.mesh->GetProcMeshSection(2);
   UE_LOG(LogTemp,Display,TEXT("SOLE_CONTACT %d %d %d %d %d %d"),w.pair.colour,section?section->ProcVertexBuffer.Num():0,int(w.mesh->IsVisible()),int(w.pair.both[0].contact!=nullptr),int(w.pair.both[0].contact&&w.pair.both[0].contact->IsVisible()),int(w.shadow!=nullptr));
   if(!oldFeet&&(!section||section->ProcVertexBuffer.Num()<1000||!w.mesh->IsVisible()||!w.pair.both[0].contact||!w.pair.both[0].contact->IsVisible())){fail(TEXT("shoe"));return;}
   UE_LOG(LogTemp,Display,TEXT("SHOE_VIEW %d %d %d %d %d %d %.6f"),district,stage,w.outfit,int(people.clips[people.people[w.outfit].cycle].model),w.pair.colour,section?section->ProcVertexBuffer.Num():0,w.phase);
  }
  shutter(review/FString::Printf(TEXT("%s_%02d.png"),tag[stage],shot));clock=0.;stage++;return;
 }else while(streetTick<216)sample();
 UE_LOG(LogTemp,Display,TEXT("CROWD_PASS %d %d %d %.4f %.4f %.4f %.4f %.7f"),district,streetChoice,bend.id,a.s-bend.leave,b.s-bend.leave,minSpace,maxStep,paceError);
 if(a.s-bend.leave<4.6||b.s-bend.leave> -3.3||minSpace<.73||minSpace>1.6||maxStep>.113||paceError>.00001){fail(TEXT("pass"));return;}
 shot++;stage=0;
}
