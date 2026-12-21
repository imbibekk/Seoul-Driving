#include "MetroLaunch.inl"
Han::Helm helm;
bool onBoat=false,riverBoard=false,cruise=false,hanReview=false,hanFilm=false;
int reachIndex=5,courseWay=1,boatView=0,activeReach=5,activeWay=1;
double riverStart=-1.,riverKm=0.,motorTone=0.,wash=0.,crank=0.;
TArray<P> trail;
double courseYaw(double d,int way,double span=11.)const{
 P forward=(atHan(d+span)-atHan(d-span))*way;
 return atan2(forward.Y,forward.X);
}
void drawTrail(){
 if(helm.v<.32||trail.Num()<2){if(foamTrail)foamTrail->SetVisibility(false);return;}
 Builder b(pos(here(),lastZ));
 for(int side:{0,1,-1}){
  V low,high;
  int n=FMath::Min(trail.Num(),64);
  double len=0;
  for(int i=0;i<=n;i++){
   P centre=i?trail[i-1]:here();
   P f=i?((i>1?trail[i-2]:here())-centre).GetSafeNormal():P(cos(helm.yaw),sin(helm.yaw));
   if(i)len+=((i>1?trail[i-2]:here())-centre).Size();
   if(f.IsNearlyZero())f=P(cos(helm.yaw),sin(helm.yaw));
   P u(-f.Y,f.X);
   double t=double(i)/n;
   double width=side?(.14+1.63*sqrt(t)):(.46+2.2*sqrt(t));
   P mid=centre-f*(side?.24:3.44)+u*(side*(.972+len*.24));
   double z=Han::surface(mid.X)+.047+(side?.036+.071*(1.-t):0.);
   V a=pos(mid-u*width,z),d=pos(mid+u*width,z);
   if(i)b.face(Wake,low,high,d,a,P(0,double(i-1)/n),P(1,t));
   low=a;high=d;
  }
 }
 if(!foamTrail)foamTrail=b.finish(owner,false);
 else{foamTrail->SetWorldLocation(b.base*100.);foamTrail->SetProcMeshSection(0,b.parts[Wake]);foamTrail->SetVisibility(true);}
}
void boatTick(double dt,double throttle,double steer){
 for(double rest=dt;rest>.000001;rest-=.025){
  double h=FMath::Min(rest,.025);
  double left=activeWay==1?chain.Last()-riverKm:riverKm;
  double limit=FMath::Min(sqrt(4.*FMath::Max(0.,left)),FMath::Clamp(channelGap(here())*.14,5.,13.));
  helm.step(h,throttle,steer,cruise?limit:-1.);
  double next=FMath::Clamp(riverKm+activeWay*h*helm.v,0.,chain.Last());
  P delta=P(cos(helm.yaw),sin(helm.yaw))*h*helm.v;
  if(cruise){
   double a=courseYaw(next,activeWay);
   helm.yaw+=Han::turn(helm.yaw,a)*(1.-exp(-h*5.2));
   delta=atHan(next)-here();
  }
  if(!helm.move(car.x,car.y,delta.X,delta.Y,[this](double x,double y){return channelGap(P(x,y))>0&&!railwayHit(P(x,y),3.83,Han::surface(x),true);})){cruise=false;break;}
  if(cruise){
   riverKm=next;
   if(left<.02){cruise=false;helm.v=0.;}
  }
  if(!trail.Num()||(here()-trail[0]).SizeSquared()>.245){
   trail.Insert(here(),0);if(trail.Num()>64)trail.Pop(EAllowShrinking::No);
  }
 }
 if(!cruise)riverKm=nearestHan(here());
 car.heading=helm.yaw;lastZ=Han::surface(car.x);
}
void boatCamera(double dt){
 stream(here());bustle(dt);updateIn-=dt;if(updateIn<=0)locate();
 owner->CarBody->SetVisibility(false,true);owner->SetActorLocation(pos(here(),lastZ)*100.);lightStreet();
 FRotator facing(helm.pitch,FMath::RadiansToDegrees(helm.yaw),helm.heel);
 V centre=pos(here(),lastZ+helm.bob);
 launchBody->SetWorldLocationAndRotation(centre*100.,facing);
 auto local=[&](V p){return centre+facing.RotateVector(p);};
 skipper.mesh->SetWorldLocationAndRotation(local(V(.101,.39,.248))*100.,facing);
 skipper.mesh->SetVisibility(boatView!=1);
 drawTrail();
 P f(cos(helm.yaw),sin(helm.yaw)),u(-f.Y,f.X);
 V eye,look;
 double fov=70;
 if(boatView==1){
  eye=local(V(.26,.39,1.875));look=eye+pos(f*14.,-1.62+helm.pitch*.078);fov=83;
 }else if(boatView==2){
  eye=centre+pos(f*5.9+u*8.3,1.92);look=centre+pos(f*.07,.56);fov=49;
 }else if(boatView==3){
  eye=centre+pos(u*23.-f*32.,19.);look=centre+pos(f*14.,1.);fov=65;
 }else if(boatView==4){
  eye=centre+pos(f*9.6,2.72);look=centre+V(0.,0.,.76);fov=61;
 }else{
  eye=centre+pos(f*(-9.3-helm.v*.096)+u*1.28,3.57);look=centre+pos(f*4.7,1.05);
 }
 owner->Eye->SetWorldLocationAndRotation(eye*100.,(look-eye).Rotation());owner->Eye->SetFieldOfView(fov);
}
bool castOff(double startAt=-1.){
 if(startAt<0.){
  if(reachIndex==0)courseWay=1;if(reachIndex==14)courseWay=-1;
 }
 double along=startAt>=0.?startAt:marks[reachIndex];
 P p=atHan(along);if(!channelGap(p)||!available.Contains(cell(p)))return false;
 aerial=false;
 if(!jump(p,-1)&&!jump(stops[12].point,12))return false;
 activeReach=reachIndex;activeWay=courseWay;riverStart=startAt;riverKm=along;helm={};helm.yaw=courseYaw(riverKm,activeWay);
 modelLaunch();launchBody->SetVisibility(true);trail.Reset();cruise=false;boatView=0;
 car.x=p.X;car.y=p.Y;onBoat=true;riverBoard=false;hide=false;stream(p,true);boatTick(0.,0.,0.);boatCamera(0.);return true;
}
void dock(){
 onBoat=false;cruise=false;riverBoard=false;hide=false;
 launchBody->SetVisibility(false);skipper.mesh->SetVisibility(false);if(foamTrail)foamTrail->SetVisibility(false);
 if(!jump(here(),-1))jump(stops[27].point,27);
 flash(TEXT("O   Han River     /     I   Trains"),3.);bustle(0);camera(0);
}
void riverInput(APlayerController* pc,double dt){
 auto hit=[pc](FKey k){return pc->WasInputKeyJustPressed(k);};
 auto held=[pc](FKey k){return pc->IsInputKeyDown(k);};
 if(riverBoard){
  if(hit(EKeys::O)||hit(EKeys::Escape)){riverBoard=false;return;}
  reachIndex=(15+reachIndex+int(hit(EKeys::Down))-int(hit(EKeys::Up)))%15;
  if(hit(EKeys::Left)||hit(EKeys::Right))courseWay*=-1;
  if(reachIndex==0)courseWay=1;if(reachIndex==14)courseWay=-1;
  if(hit(EKeys::Enter))castOff();
  return;
 }
 if(hit(EKeys::Escape)||hit(EKeys::E)){dock();return;}
 if(hit(EKeys::O)){riverBoard=true;return;}
 if(hit(EKeys::R)){reachIndex=activeReach;courseWay=activeWay;castOff(riverStart);return;}
 if(hit(EKeys::V))boatView=(boatView+1)%5;
 if(hit(EKeys::B))hide=!hide;
 if(hit(EKeys::J))illuminate((mood+1)%3);
 if(hit(EKeys::N)){muted=!muted;owner->StreetMix->SetVolumeMultiplier(muted?0.f:.8f);}
 if(hit(EKeys::SpaceBar)){
  cruise=!cruise;
  if(cruise){
   if(riverKm<.04)activeWay=1;else if(riverKm>chain.Last()-.04)activeWay=-1;
   P p=atHan(riverKm);car.x=p.X;car.y=p.Y;helm.yaw=courseYaw(riverKm,activeWay);helm.v=FMath::Max(0.,helm.v);trail.Reset();
  }
 }
 double throttle=int(held(EKeys::W))-int(held(EKeys::S)),wheel=int(held(EKeys::D))-int(held(EKeys::A));
 if(throttle||wheel)cruise=false;
 dt=FMath::Min(dt,.15);boatTick(dt,throttle,wheel);boatCamera(dt);audio(0,false);
}
void riverAudio(int16* dest,int count){
 for(int i=0;i<count;i++){
  constexpr double sample=1./SeoulAudio::Interior::Rate;
  double amount=FMath::Min(1.,FMath::Abs(helm.v)/13.);
  crank+=sample*2.*PI*(29.+amount*53.4+1.1*sin(helm.t*3.));
  double spray=cabin.random();wash+=.172*(spray-wash);
  double motor=.54*sin(crank)+.28*sin(crank*2.+.2*sin(crank))+.14*sin(4.*crank)+.071*sin(7.*crank);
  motorTone+=.043*(wash-motorTone);
  double mix=motor*(.045+.095*amount)+wash*(.03+.175*amount)+motorTone*.23+spray*(.009+amount*.028);
  dest[i]=int16(FMath::Clamp(29000.*mix,-31000.,31000.));
 }
 trackAudio(dest,count);
}
