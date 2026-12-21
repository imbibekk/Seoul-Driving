bool voiceOn=true;
double dispatchPing=9.;
FString dispatchText;
void riderLine(int index){
 const char* ko[]={"원두가 도착했어요. 카페 안으로 부탁해요.","공연 시작 전에 지하 일 층으로 부탁해요.","조심히 다녀오세요.","여기서 내려서 입구로 와 주세요.","계단을 내려오세요. 무대 앞에 있어요.","고마워요. 이제 문을 열 수 있겠네요.","딱 맞춰 오셨네요. 이제 공연을 시작할게요.","오늘 구운 빵이에요. 카운터까지 부탁해요.","새 메뉴판이에요. 카페 안으로 부탁해요."};
 const TCHAR* en[]={TEXT("Bring the coffee beans inside. We're roasting today."),TEXT("Soundcheck soon. Bring the cables to the B1 desk."),TEXT("Ride safe. I'll see you there."),TEXT("Leave the scooter here and walk to the entrance."),TEXT("Take the stairs. I'm at the desk by the stage."),TEXT("Thanks for the delivery. We're ready to open."),TEXT("Right on time. Let's start the show!"),TEXT("Fresh bread for the morning rush. Take it inside."),TEXT("The new menus are here. Bring them to the counter.")};
 if(!index)index=specialRun()?1:runId%3==1?7:runId%3==2?8:0;
 dispatchText=en[index];dispatchPing=0.;
 if(!checking&&voiceOn&&!muted)CurbVoice(ko[index]);
}
bool buildWalk(P from){
 const auto& site=runSite();P door=site.at(0.,-1.3);
 Route path;auto add=[&](P p){path.add(xy(p),terrain(p),0);};
 auto clear=[&](P a,P b){
  int n=FMath::Max(1,FMath::CeilToInt((a-b).Size()/.128));
  for(int i=0;i<=n;i++){
   P p=FMath::Lerp(a,b,double(i)/n);
   if(!free(p,.242)||hitsDock(p,.242))return false;
  }return true;
 };
 add(from);
 if(!clear(from,door)){
  bool found=false;
  for(double h:{.24,.5,.75})for(int j=1;j<=20&&!found;++j){
   P mid=FMath::Lerp(from,door,h)+site.axis()*(j%2?-1.:1.)*(.31*((j+1)/2));
   if(clear(from,mid)&&clear(mid,door)){add(mid);found=true;}
  }
  if(!found)return false;
 }
 add(door);
 if(!specialRun()){
  P counter=site.at(0.,3.66);
  if(!clear(door,counter))return false;
  add(counter);
 }
 footRoute=MoveTemp(path);stageS=0.;return true;
}
double stopGap()const{return (here()-pt(ridePath.track.back().p)).Size();}
bool parkRide(){
 if(stopGap()>8.4){riderFlash(TEXT("Ride closer to the drop-off"));return false;}
 if(car.speed>.87){riderFlash(TEXT("Brake to a stop first"));return false;}
 const auto& site=runSite();P door=site.at(0.,-1.3);
 P dir=(door-here()).GetSafeNormal();
 if(dir.IsNearlyZero())dir=site.inward();
 for(double reach:{1.33,1.04,.82,1.79})for(double side:{0.,-.79,.79,-1.33,1.33}){
  P start=here()+dir*reach+P(-dir.Y,dir.X)*side;
  if(!free(start,.29)||busBlock(start,.33)||hitsDock(start,.34)||!buildWalk(start))continue;
  scooterSpot=here();scooterZ=lastZ;scooterBearing=car.heading;
  scooterLean=-.085;scooterTurn=.34;scootPose(false,scooterSpot,scooterZ,scooterBearing);
  bool deck=false;seatAt(start,(pt(footRoute.at(.72).p)-start).GetSafeNormal(),surface(start,deck));
  headView=true;hideHero();tilt=-.032;orbit=0.;legTime=0.;runPhase=RunPhase::Carry;
  riderLine(3);return true;
 }
 riderFlash(TEXT("No space to dismount   /   Move closer"));return false;
}
bool atCounter()const{
 if(specialRun())return atVenue()&&(here()-soundBooth()).Size()<1.07;
 auto q=runSite().local(here());return SeoulCoffee::counter(q.X,q.Y);
}
void dismountStep(double dt,double wish,double steer,bool follow){
 double dx=wish*dt*2.68;
 P start=here(),p=start;
 if(follow){
  auto fixAt=footRoute.nearest(xy(start));
  stageS=fixAt.s;
  P to=pt(footRoute.at(FMath::Min(stageS+.31,footRoute.length())).p)-p;
  if(to.Size()>.001){
   double turn=FMath::UnwindRadians(atan2(to.Y,to.X)-car.heading);
   car.heading+=FMath::Clamp(turn,-dt*6.1,dt*6.1);
   p+=to.GetSafeNormal()*FMath::Min(dt*2.68,to.Size());
  }
 }else{
  car.heading+=steer;
  p+=P(cos(car.heading),sin(car.heading))*dx;
 }
 if(atVenue()){
  if(!boothFree(p))p=start;
  lastZ=stairHeight(runSite().local(p).Y);
 }else{
  if(!free(p,.24)||hitsDock(p,.24)||busBlock(p,.32)||(p-scooterSpot).Size()<.69||(p-runSite().origin()).Size()>47.)p=start;
  bool deck=false;lastZ=surface(p,deck);
 }
 car.x=p.X;car.y=p.Y;car.speed=(p-start).Size()/dt;
 stageS=footRoute.nearest(xy(p)).s;
}
void curbAction(){
 const auto& site=runSite();
 if(runPhase==RunPhase::Brief){
  runPhase=RunPhase::Ride;legTime=0.;riderLine(2);return;
 }
 if(runPhase==RunPhase::Ride){parkRide();return;}
 if(runPhase==RunPhase::Receipt){
  int next=(runId+1)%26;
  if(!startRide(next))riderFlash(TEXT("Route unavailable"));
  return;
 }
 if(runPhase==RunPhase::Exchange)return;
 if(runPhase==RunPhase::Carry&&specialRun()){
  if((here()-site.at(0,-1.3)).Size()>1.747){riderFlash(TEXT("Find the B1 sign above the entrance"));return;}
  P at=site.at(0.,.59);seatAt(at,site.inward(),stairHeight(.59));
  footRoute=Route{};footRoute.add(xy(at),lastZ,0);footRoute.add(xy(soundBooth()),floorB1,0);
  stageS=tilt=legTime=0.;hideHero();headView=true;runPhase=RunPhase::Club;riderLine(4);return;
 }
 if(!atCounter()){riderFlash(TEXT("Bring the parcel to the counter"));return;}
 car.speed=0.;legTime=0.;headView=true;runPhase=RunPhase::Exchange;
 car.heading=atan2(site.inward().Y,site.inward().X);tilt=-.17;riderLine(specialRun()?6:5);
}
void runWorld(double dt){
 const auto& site=runSite();
 if(!atVenue()){
  stream(here());bustle(dt);footfall(dt);
 }else animationTime+=dt;
 if(runPhase==RunPhase::Ride||runPhase==RunPhase::Brief){
  scootView(dt);cargoBox->SetVisibility(false);return;
 }
 if(atVenue())boothView();
 else{camera(dt);owner->CarBody->SetVisibility(false,true);}
 bool trading=runPhase==RunPhase::Exchange,done=runPhase==RunPhase::Receipt;
 V eye=owner->Eye->GetComponentLocation()*.01;
 V init=eye+owner->Eye->GetForwardVector()*.525+owner->Eye->GetRightVector()*.132-V(0,0,.422);
 if(!headView)init=pos(here()+P(cos(car.heading),sin(car.heading))*.43,lastZ+1.04);
 V end=atVenue()?pos(site.at(.34,10.14),floorB1+1.07):pos(site.at(.32,4.67),coffeeLevel(site)+1.014);
 double progress=done?1.:trading?FMath::SmoothStep(0.,1.12,legTime):0.;
 V at=FMath::Lerp(init,end,progress)+V(0,0,.23*sin(progress*PI));
 cargoBox->SetVisibility(true);cargoBox->SetWorldLocationAndRotation(at*100.,FRotator(0,car.heading*180./PI,0));
 if(trading&&legTime>1.75){
  runPhase=RunPhase::Receipt;legTime=0.;stars[runId]=FMath::Max(stars[runId],rateRide());runScore(true);
 }
}
void riderKeys(APlayerController* pc,double dt){
 auto press=[pc](FKey k){return pc->WasInputKeyJustPressed(k);};
 auto held=[pc](FKey k){return pc->IsInputKeyDown(k);};
 if(press(EKeys::Escape)){endRide();CurbVoice(nullptr);return;}
 if(press(EKeys::B))hide=!hide;
 if(press(EKeys::N)){voiceOn=!voiceOn;if(!voiceOn)CurbVoice(nullptr);riderFlash(voiceOn?TEXT("Korean voice on"):TEXT("Voice off"));}
 if(press(EKeys::R)){
  if(runPhase==RunPhase::Ride)recoverRide();
  else if(runPhase==RunPhase::Carry||runPhase==RunPhase::Club){
   auto at=footRoute.track.front();seatAt(pt(at.p),pt(footRoute.heading(0)),atVenue()?stairHeight(.59):terrain(pt(at.p))+.14);
   stageS=0;
  }else if(runPhase==RunPhase::Receipt)startRide(runId);
 }
 if(press(EKeys::V)){
  if(runPhase==RunPhase::Ride)cycleCam=(cycleCam+1)%3;
  else if(runPhase==RunPhase::Carry)headView=!headView;
 }
 if(press(EKeys::E)||press(EKeys::Enter))curbAction();
 float mx=0,my=0;pc->GetInputMouseDelta(mx,my);
 double elapsed=FMath::Clamp(dt,.0001,.13);
 legTime+=elapsed;dispatchPing+=elapsed;riderNote-=elapsed;
 if(runPhase==RunPhase::Ride||runPhase==RunPhase::Carry||runPhase==RunPhase::Club)tripSeconds+=elapsed;
 double gas=held(EKeys::W)-held(EKeys::S),turn=held(EKeys::D)-held(EKeys::A);
 bool follow=held(EKeys::SpaceBar)&&!turn&&!gas;
 if(runPhase==RunPhase::Ride)steerLook=held(EKeys::LeftMouseButton)?steerLook+.004*mx:steerLook*exp(-dt*6.);
 if(runPhase!=RunPhase::Brief&&runPhase!=RunPhase::Receipt&&runPhase!=RunPhase::Exchange)tilt=FMath::Clamp(tilt-.0023*my,-.58,.51);
 int n=FMath::CeilToInt(elapsed/.022);
 for(int k=0;k<n;k++){
  double stepTime=elapsed/n;
  if(runPhase==RunPhase::Ride)rideStep(stepTime,gas,turn,held(EKeys::LeftShift)||held(EKeys::S),follow);
  else if(runPhase==RunPhase::Carry||runPhase==RunPhase::Club)dismountStep(stepTime,gas,turn*stepTime*2.31+mx*.003/n,follow);
 }
 runWorld(elapsed);audio(gas,serviceBrake);
}
