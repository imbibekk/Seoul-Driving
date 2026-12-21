// Procedural electric delivery scooter, local frame in metres. Wheels and fork have separate pivots.
UProceduralMeshComponent *scootBody=nullptr,*scootFork=nullptr,*scootTire[2]{},*scootBrake=nullptr,*cargoBox=nullptr;
USpotLightComponent* scootBeam=nullptr;
double scooterWheel=0.,scooterLean=0.,scooterTurn=0.,scooterPitch=0.;
bool serviceBrake=false;
void makeScooter(){
 if(scootBody)return;
 auto wheelMesh=[&](){
  Builder b(V::ZeroVector);
  auto circlePoint=[](double r,double y,int j){return V(r*cos(PI*j/21.),y,r*sin(PI*j/21.));};
  auto lathe=[&](int mat,int col,double r1,double y1,double r2,double y2){
   b.ink(col);
   for(int j=0;j<42;j++)b.face(mat,circlePoint(r1,y1,j),circlePoint(r1,y1,j+1),circlePoint(r2,y2,j+1),circlePoint(r2,y2,j));
  };
  for(int side:{-1,1}){
   lathe(Rubber,0x242628,.276,0,.271,.048*side);
   lathe(Rubber,0x222323,.271,.048*side,.243,.063*side);
   lathe(Rubber,0x212224,.243,.063*side,.189,.055*side);
   lathe(MetalTint,0xb9bdbe,.195,.058*side,.178,.059*side);
   lathe(MetalTint,0x383c3d,.18,.059*side,.16,.036*side);
   lathe(MetalTint,0x85837e,.106,.042*side,.01,.042*side);
   lathe(MetalTint,0x353837,.061,.047*side,.052,.071*side);
   for(int j=0;j<42;j+=6){
    b.ink(0x474a4b);double h=side*.036;
    b.face(MetalTint,circlePoint(.049,h,j),circlePoint(.169,h,j+1),circlePoint(.169,h,j+2),circlePoint(.049,h,j+2));
   }
  }
  return b.finish(owner);
 };
 for(int i=0;i<2;i++)scootTire[i]=wheelMesh();
 Builder main(V::ZeroVector),fork(V::ZeroVector),brake(V::ZeroVector),boxKit(V::ZeroVector);
 auto trim=[](Builder& b,int m,int c,V q,V size){
  b.ink(c);b.box(m,P(q.X,q.Y),q.Z,size.X,size.Y,size.Z);
 };
 auto rod=[](Builder& b,int m,int c,V a,V d,double r){
  V u,v;(d-a).GetSafeNormal().FindBestAxisVectors(u,v);b.ink(c);
  auto side=[&](int j){return r*(u*cos(PI*j/6.)+v*sin(PI*j/6.));};
  for(int j=0;j<12;j++)b.face(m,a+side(j),a+side(j+1),d+side(j+1),d+side(j));
 };
 auto fairing=[](Builder& b,int m,int c,V a,V d,P sizeA,P sizeB){
  auto at=[](V q,P size,int i){double h=i*PI/12.;return q+V(size.X*cos(h),size.Y*sin(h),0);};
  b.ink(c);
  for(int j=0;j<24;j++){
   b.face(m,at(a,sizeA,j),at(a,sizeA,j+1),at(d,sizeB,j+1),at(d,sizeB,j));
   b.tri(m,d,at(d,sizeB,j),at(d,sizeB,j+1));
  }
 };
 const int enamel=0xe8e6d9,carbon=0x222932;
 fairing(main,Heritage,carbon,V(-.27,0,.351),V(-.315,0,.623),P(.294,.144),P(.448,.192));
 fairing(main,MetalTint,enamel,V(-.337,0,.498),V(-.321,0,.744),P(.35,.193),P(.471,.206));
 fairing(main,Heritage,carbon,V(-.275,0,.744),V(-.258,0,.832),P(.439,.181),P(.425,.169));
 fairing(main,Rubber,carbon,V(-.258,0,.832),V(-.258,0,.869),P(.421,.169),P(.375,.132));
 fairing(main,MetalTint,enamel,V(.324,0,.266),V(.448,0,.745),P(.13,.167),P(.107,.234));
 fairing(main,MetalTint,enamel,V(.448,0,.745),V(.375,0,.988),P(.107,.234),P(.109,.177));
 trim(main,Rubber,carbon,V(.071,0,.231),V(.58,.372,.092));
 trim(main,MetalTint,0x2b3136,V(-.575,0,.682),V(.53,.476,.054));
 trim(main,Heritage,carbon,V(-.802,0,.398),V(.047,.24,.246));
 trim(main,Heritage,0xe8ecdf,V(-.829,0,.416),V(.019,.213,.125));
 for(int j=0;j<5;j++)trim(main,Heritage,0x203753,V(-.84,-.081+j*.041,.452),V(.006,.022,.045));
 trim(main,RedLight,0xed3928,V(-.793,0,.594),V(.038,.273,.054));
 trim(brake,BrakeLamp,0xff3525,V(-.814,0,.634),V(.023,.29,.042));
 for(double s:{-1.,1.}){
  trim(main,AmberLight,0xfbb460,V(-.772,.174*s,.61),V(.058,.064,.038));
  rod(main,MetalTint,carbon,V(-.61,s*.089,.276),V(-.19,s*.101,.31),.041);
  rod(main,MetalTint,0x92918e,V(-.59,s*.095,.29),V(-.466,s*.153,.579),.026);
  rod(fork,MetalTint,0xa2a19c,V(.59,s*.085,.276),V(.397,s*.085,1.058),.024);
  rod(fork,MetalTint,carbon,V(.59,s*.085,.276),V(.523,s*.085,.565),.033);
  rod(fork,Rubber,carbon,V(.302,s*.226,1.061),V(.267,s*.365,1.04),.022);
  rod(fork,MetalTint,carbon,V(.301,s*.212,1.052),V(.349,s*.385,1.31),.009);
  trim(fork,MetalTint,carbon,V(.359,s*.389,1.299),V(.049,.147,.098));
  trim(fork,PanelGlass,0x83a4ad,V(.332,s*.389,1.309),V(.014,.123,.077));
  for(int j=0;j<7;j++)trim(main,MetalTint,0xb8b7ae,V(.024+j*.037,s*.175,.321),V(.017,.057,.007));
 }
 rod(fork,MetalTint,carbon,V(.311,-.313,1.049),V(.311,.313,1.049),.026);
 fairing(fork,MetalTint,carbon,V(.344,0,.975),V(.355,0,1.116),P(.143,.167),P(.103,.132));
 trim(fork,Light,0xfff5ce,V(.49,0,1.008),V(.022,.19,.075));
 trim(fork,ServiceLED,0x669c95,V(.218,0,1.038),V(.025,.14,.058));
 for(int j=0;j<16;j++){
  auto at=[](int k,double y){double a=.24+k*.158;return V(.59+.322*cos(a),y,.276+.322*sin(a));};
  fork.ink(enamel);fork.face(MetalTint,at(j,-.087),at(j,.087),at(j+1,.087),at(j+1,-.087));
 }
 // Insulated rear trunk, twin latches and a reflective band.
 trim(main,Heritage,0x192529,V(-.61,0,.762),V(.526,.524,.396));
 trim(main,Heritage,0xb44824,V(-.61,0,.81),V(.533,.528,.29));
 trim(main,MetalTint,0xf5bf79,V(-.61,0,.855),V(.535,.534,.038));
 trim(main,Heritage,carbon,V(-.61,0,1.147),V(.555,.552,.067));
 for(double y:{-.193,.193})trim(main,MetalTint,0xa3a5a4,V(-.888,y,1.077),V(.022,.053,.087));
 Sign label;label.ids={899,1166,0,735,367};
 words(main,label,P(-.884,0),P(0,-1),.937,.421,.088,0xffefd0);
 trim(boxKit,Heritage,0xb57b46,V(0,0,0),V(.339,.23,.222));
 trim(boxKit,Heritage,0xe4b975,V(0,0,.222),V(.342,.234,.02));
 trim(boxKit,Heritage,0xffecd9,V(0,.056,.243),V(.14,.079,.003));
 trim(boxKit,MetalTint,0x326261,V(0,0,.002),V(.056,.24,.245));
 scootBody=main.finish(owner);scootFork=fork.finish(owner);
 scootBrake=brake.finish(owner);cargoBox=boxKit.finish(owner);
 scootBeam=NewObject<USpotLightComponent>(owner);scootBeam->SetMobility(EComponentMobility::Movable);
 scootBeam->SetCastShadows(false);scootBeam->SetIntensityUnits(ELightUnits::Candelas);
 scootBeam->SetLightColor(FLinearColor(.97,.928,.835));scootBeam->SetAttenuationRadius(2400.);
 scootBeam->SetOuterConeAngle(28.);scootBeam->SetInnerConeAngle(13.);scootBeam->SetIntensity(598.);
 scootBeam->RegisterComponent();
}
void hideScooter(){
 if(!scootBody)return;
 for(auto* m:{scootBody,scootFork,scootTire[0],scootTire[1],scootBrake,cargoBox})m->SetVisibility(false);
 cycleParts[7]->SetVisibility(false);scootBeam->SetVisibility(false);
}
void scootPose(bool ridden,P spot,double z,double yaw){
 V base=pos(spot,z);FQuat body=FRotator(scooterPitch*180./PI,yaw*180./PI,scooterLean*180./PI).Quaternion();
 FQuat fork(V(-.207,0,.978).GetSafeNormal(),scooterTurn);
 V pivot(.59,0,.276);FQuat roll(V(0,1,0),scooterWheel);
 auto set=[&](USceneComponent* m,V q,FQuat rot){m->SetWorldLocationAndRotation((base+body.RotateVector(q))*100.,body*rot);m->SetVisibility(true);};
 set(scootBody,V::ZeroVector,FQuat::Identity);
 set(scootFork,pivot-fork.RotateVector(pivot),fork);
 set(scootTire[0],pivot,fork*roll);set(scootTire[1],V(-.61,0,.276),roll);
 set(scootBrake,V::ZeroVector,FQuat::Identity);scootBrake->SetVisibility(serviceBrake&&ridden);
 set(scootBeam,V(.522,0,1.044),fork*FRotator(-8.,0.,0.).Quaternion());scootBeam->SetVisibility(ridden&&mood!=0);
 if(ridden){
  planted=1.-FMath::SmoothStep(.1,2.,FMath::Abs(car.speed));
  bicycle.steer=scooterTurn;bicycle.crank=0.;
  owner->SetActorLocation(base*100.);owner->CarBody->SetVisibility(false,true);
  hero->SetVisibility(cycleCam!=1);hero->SetMeshSectionVisible(1,false);
  if(cycleCam!=1){
   set(hero,V::ZeroVector,FQuat::Identity);riderPose(true);
   set(cycleParts[7],V(.019+.004*planted,0,1.709-.019*planted),FQuat::Identity);
  }else cycleParts[7]->SetVisibility(false);
 }else cycleParts[7]->SetVisibility(false);
}
