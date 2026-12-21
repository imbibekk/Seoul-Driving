// One nearby cafe at a time. The same timer drives the staff, order, cup and sound.
Local barista;
UPointLightComponent* cafeKey=nullptr;
UProceduralMeshComponent* takeaway=nullptr;
int baristaId=-1,ordersDone=0;
uint32 tasted=0;
double brewAge=-1.,sipAge=-1.,steamTime=0.,baristaReach=0.,baristaYaw=0.;
uint32 espressoNoise=11239;
double hissLP=0;
const CoffeeSite* orderPoint()const{
 if(!car.walking||aerial||map||onBoat||onTrain||riding||rental>=0||heightSlot>=0||job.live())return nullptr;
 auto* site=nearCoffee(here());
 if(!site||site->id!=baristaId)return nullptr;
 P xy=site->local(here());
 return SeoulCoffee::counter(xy.X,xy.Y)?site:nullptr;
}
bool serveCoffee(){
 auto* site=orderPoint();if(!site)return false;
 if(sipAge>=0.&&sipAge<1.65)return true;
 if(brewAge<0.){brewAge=0.;sipAge=-1.;return true;}
 if(brewAge>=4.){
  sipAge=0.;
  const uint32 bit=1u<<site->id;
  if(!(tasted&bit)){tasted|=bit;ordersDone++;}
 }
 return true;
}
void makeCup(){
 Builder b(V::ZeroVector);
 auto rim=[&](uint32 rgb,double z,double r,double topR,double dz){
  b.ink(rgb);
  auto v=[&](int i,double radius,double zz){return V(radius*cos(2.*PI*i/32.),radius*sin(2.*PI*i/32.),zz);};
  for(int i=0;i<32;i++){
   V a=v(i,r,z),d=v(i+1,r,z),e=v(i,topR,z+dz),f=v(i+1,topR,z+dz);
   b.face(Heritage,a,d,f,e);b.tri(Heritage,e,f,V(0,0,z+dz));
  }
 };
 rim(0xffeed5,0.,.036,.05,.129);rim(0x315343,.036,.041,.048,.055);
 rim(0xfff5ea,.126,.052,.052,.006);rim(0x522a18,.132,.047,.047,.002);
 rim(0xd19459,.134,.043,.043,.001);rim(0xffe8bf,.135,.022,.022,.001);
 b.ink(0xe4c59b);b.beam(MetalTint,P(0,-.046),P(1,0),.05,.026,.006,.027);
 takeaway=b.finish(owner,false);takeaway->SetVisibility(false);
}
void coffeeUpdate(double dt){
 const CoffeeSite* site=nearCoffee(here(),18.);
 if(aerial||onTrain||onBoat||heightSlot>=0||!site||FMath::Abs(lastZ-coffeeLevel(*site))>7.){
  if(barista.mesh){barista.mesh->SetVisibility(false);cafeKey->SetVisibility(false);takeaway->SetVisibility(false);}
  brewAge=sipAge=-1.;baristaId=-1;return;
 }
 if(walkers.Num()<6)return;
 if(!barista.mesh){
  barista.outfit=walkers[5].outfit;
  auto* mesh=NewObject<UProceduralMeshComponent>(owner);
  mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);mesh->SetCanEverAffectNavigation(false);
  for(int i=0;i<2;i++)mesh->SetMaterial(i,walkers[5].mesh->GetMaterial(i));
  barista.mesh=mesh;mesh->RegisterComponent();barista.blend=0.;pose(barista,true);
  cafeKey=NewObject<UPointLightComponent>(owner);cafeKey->SetMobility(EComponentMobility::Movable);
  cafeKey->SetCastShadows(false);cafeKey->SetIntensityUnits(ELightUnits::Candelas);
  cafeKey->SetIntensity(2.8f);cafeKey->SetAttenuationRadius(357.f);cafeKey->SetSourceRadius(31.f);
  cafeKey->SetLightColor(FLinearColor(1.,.759,.511));cafeKey->RegisterComponent();
  makeCup();
 }
 const double levelZ=coffeeLevel(*site);
 if(baristaId!=site->id){
  brewAge=sipAge=-1.;baristaId=site->id;
  const int shifts[]={5,1,15,11,3,12,9,2,21,17,10,29};
  auto& localStaff=walkers[shifts[site->id%12]];
  barista.outfit=localStaff.outfit;
  barista.mesh->ClearAllMeshSections();
  barista.mesh->SetMaterial(0,localStaff.mesh->GetMaterial(0));
  pose(barista,true);
  cafeKey->SetWorldLocation(pos(site->at(.03,4.01),levelZ+2.19)*100.);
  cafeKey->SetVisibility(true);
 }
 if(brewAge>=0.)brewAge+=dt;
 if(sipAge>=0.){
  sipAge+=dt;
  if(sipAge>=1.65){sipAge=brewAge=-1.;}
 }
 // Turn to the espresso machine, work the group, turn back and set the drink down.
 auto ease=[](double t,double a,double b){return FMath::SmoothStep(a,b,t);};
 double making=ease(brewAge,.05,.92)-ease(brewAge,2.44,3.24);
 double hand=ease(brewAge,3.19,3.61)-ease(brewAge,3.8,4.27);
 double x=.013-.95*making+.022*sin(animationTime*1.49);
 double y=5.56-.217*hand;
 baristaReach=runPhase==RunPhase::Exchange?.94*FMath::SmoothStep(.15,.86,legTime)*(1.-FMath::SmoothStep(1.15,1.74,legTime)):hand+.51*making;
 P xy=site->local(here());
 double look=FMath::Clamp(atan2(x-xy.X,FMath::Max(.1,y-xy.Y)),-.5,.5);
 baristaYaw=(1.-making)*look+.19*making;
 const double angle=atan2(-site->u,site->v)+.48*making;
 barista.p=site->at(x,y);barista.yaw=angle;barista.blend=.0;
 barista.phase=animationTime*.88;
 barista.mesh->SetWorldLocationAndRotation(pos(barista.p,levelZ)*100.,FRotator(0,FMath::RadiansToDegrees(angle),0));
 barista.mesh->SetVisibility(true);
 pose(barista,false);
 bool present=brewAge>=2.52&&sipAge<1.06;
 takeaway->SetVisibility(present);
 if(present){
  double slide=ease(brewAge,2.52,3.35),deliver=ease(brewAge,3.27,3.99);
  double lift=ease(sipAge,0.,.76);
  P target=site->at(-.84+.79*slide,5.03-.484*deliver);
  target=target+(here()+P(cos(car.heading),sin(car.heading))*.286-target)*lift;
  double z=levelZ+.997+.121*sin(slide*PI)+lift*.473;
  takeaway->SetWorldLocationAndRotation(pos(target,z)*100.,FRotator(-23.*lift,FMath::RadiansToDegrees(car.heading),0));
 }
}
void espressoSound(int16* dest,int count){
 if(baristaId<0||brewAge<0.)return;
 double start=steamTime;steamTime+=count/24000.;
 for(int i=0;i<count;++i){
  double f=i/24000.,t=start+f,age=brewAge+f;
  espressoNoise=espressoNoise*1664525u+1013904223u;
  double noise=(espressoNoise>>8)/8388608.-1.;
  hissLP+=.11*(noise-hissLP);
  double hiss=FMath::SmoothStep(.85,1.07,age)-FMath::SmoothStep(2.46,2.66,age);
  double pump=FMath::SmoothStep(.31,.47,age)-FMath::SmoothStep(1.35,1.52,age);
  double tone=1330.*pump*(sin(2.*PI*92.*t)+.45*sin(2.*PI*184.*t))+(noise-hissLP)*hiss*1880.;
  double bell=age-3.78;
  if(bell>0&&bell<.94)tone+=2420.*exp(-6.*bell)*(sin(2.*PI*1210*t)+.41*sin(2.*PI*2419*t));
  if(sipAge>=0.&&sipAge<.84)tone+=1500.*hissLP*sin(PI*sipAge/.84);
  dest[i]=int16(FMath::Clamp(dest[i]+tone,-32767.,32767.));
 }
}
