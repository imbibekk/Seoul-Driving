bool heightReview=false,heightFilm=false,earlierRoofs=false;
struct GardenSite{
 int x,y,id;
 double east,south,ux,uy,h;
 P u()const{return P(ux,uy);}
 P v()const{return P(-uy,ux);}
 P mid()const{return P(east,south);}
 P local(P p)const{p-=mid();return P(p|u(),p|v());}
 P world(double a,double d)const{return mid()+u()*a+v()*d;}
};
inline static constexpr GardenSite gardens[]={
 #include "MetroRoofList.inl"
};
static_assert(UE_ARRAY_COUNT(gardens)==25);
int heightSlot=-1,heightMode=0;
double landingZ=0,streetZ=0,viewArc=0,heightNote=0;
P downstairs;
FString heightShot;
bool roofFree(P p,double r=.29)const{
 auto a=gardens[heightSlot].local(p);double x=a.X,y=a.Y;
 if(FMath::Abs(x)>10.47-r||FMath::Abs(y)>6.77-r)return false;
 auto hit=[&](double cx,double cy,double hx,double hy){
  return FMath::Abs(x-cx)<hx+r&&FMath::Abs(y-cy)<hy+r;
 };
 if(hit(-8.44,-3.49,2.04,2.035))return false;
 for(int s:{-1,1}){
  if(hit(.3,6.19*s,3.36,.61)||hit(.3,5.16*s,2.84,.378)||hit(s*4.71,-3.97,.61,1.18))return false;
  if(hit(.3+3.22*s,3.05,.118,.118)||hit(.3+3.22*s,5.58,.118,.118))return false;
  for(int t:{-1,1})if(hit(7.85*t,6.19*s,2.12,.6)||hit(10.2*t,6.19*s,.135,.135))return false;
 }
 return true;
}
void groundAgain(){
 if(heightSlot<0)return;
 heightSlot=-1;hide=false;hideHero();headView=false;
 car.walking=false;car.x=downstairs.X;car.y=downstairs.Y;car.heading=parkYaw;car.speed=0;
 orbit=tilt=0;lastZ=streetZ;first=cabRequested=false;
 stream(here(),true);locate();camera(0);
}
void heightView(double dt){
 auto& g=gardens[heightSlot];
 owner->SetActorLocation(pos(here(),lastZ)*100.);
 lightStreet();
 headView=heightMode==1;
 bool third=streetEye(dt);
 if(heightMode==2){
  P centre=g.mid(),axis=g.u()*cos(viewArc)+g.v()*sin(viewArc);
  V eye=pos(centre-axis*21.,landingZ+12.2);
  owner->Eye->SetWorldLocationAndRotation(eye*100.,(pos(centre,landingZ+1.01)-eye).Rotation());
  owner->Eye->SetFieldOfView(72.);
 }else if(!third){
  owner->Eye->SetWorldLocationAndRotation(pos(here(),lastZ+1.65)*100.,FRotator(FMath::RadiansToDegrees(atan(tilt)),FMath::RadiansToDegrees(car.heading),0));
  owner->Eye->SetFieldOfView(78.);
 }
}
bool goHeight(int slot){
 if(slot<0||slot>=25)return false;
 auto& g=gardens[slot];
 if(heightSlot>=0)groundAgain();
 aerial=false;first=cabRequested=false;hideCab();
 if(!jump(g.mid(),-1))return false;
 downstairs=here();streetZ=lastZ;camera(0);
 if(!stream(g.mid(),true))return false;
 auto* tile=tiles.Find(FIntPoint(g.x,g.y));
 if(!tile||!tile->blocks.IsValidIndex(g.id))return false;
 auto& site=tile->blocks[g.id];
 if(!site.hit(g.mid(),0.)||(!earlierRoofs&&!site.skyPad)||FMath::Abs(site.top-site.datum-g.h)>.05)return false;
 heightSlot=slot;heightMode=0;viewArc=-.45;notice=0;hide=heightReview;
 landingZ=site.top+.385;
 P at=g.world(-5.4,.35);
 car.walking=true;car.speed=0;car.x=at.X;car.y=at.Y;car.heading=atan2(g.uy,g.ux);
 headView=false;tilt=-.058;lastZ=landingZ;zoomed=false;
 locate();heightView(0.);
 return true;
}
void stroll(double dt,double forward,double turn,bool fast){
 dt=FMath::Clamp(dt,0.,.13);
 car.heading+=turn*dt*1.86;
 double speed=forward*(fast?4.2:1.86);
 P delta=P(cos(car.heading),sin(car.heading))*speed*dt;
 int n=FMath::Max(1,FMath::CeilToInt(delta.Size()/.114));
 car.speed=0;
 for(int i=0;i<n;i++){
  P candidate=here()+delta/n;
  if(!roofFree(candidate))break;
  car.x=candidate.X;car.y=candidate.Y;car.speed=speed;
 }
}
void heightWorld(double dt){
 bustle(dt);footfall(dt);heightView(dt);
}
void heightKeys(APlayerController* pc,double dt){
 auto key=[pc](FKey k){return pc->WasInputKeyJustPressed(k);};
 auto held=[pc](FKey k){return int(pc->IsInputKeyDown(k));};
 if(key(EKeys::Escape)||key(EKeys::E)){groundAgain();return;}
 if(key(EKeys::Left)||key(EKeys::Right)){if(!goHeight((heightSlot+(key(EKeys::Right)?1:24))%25))flash(TEXT("No rooftop at this point"));return;}
 if(key(EKeys::V))heightMode=heightMode==1?0:1;
 if(key(EKeys::C))heightMode=heightMode==2?0:2;
 if(key(EKeys::J))illuminate((mood+1)%3);
 if(key(EKeys::N)){muted=!muted;owner->StreetMix->SetVolumeMultiplier(muted?0.f:.8f);}
 if(key(EKeys::B))hide=!hide;
 float dx=0,dy=0;pc->GetInputMouseDelta(dx,dy);
 int turn=held(EKeys::D)-held(EKeys::A);
 if(heightMode==2){viewArc+=turn*dt*.71+dx*.003;car.speed=0;}
 else {
  car.lookOnFoot(dx);tilt=FMath::Clamp(tilt+.003*dy+.74*dt*(held(EKeys::Up)-held(EKeys::Down)),-1.55,1.3);
  stroll(dt,held(EKeys::W)-held(EKeys::S),turn,held(EKeys::LeftShift)>0);
 }
 heightNote-=dt;
 if(key(EKeys::SpaceBar)&&!FScreenshotRequest::IsScreenshotRequested()){
  FString folder=FPaths::ConvertRelativePathToFull(FPaths::ScreenShotDir()/TEXT("Seoul"));
  IFileManager::Get().MakeDirectory(*folder,true);
  heightShot=folder/FString::Printf(TEXT("Rooftop-%02d-%s.png"),heightSlot+1,*FGuid::NewGuid().ToString().Left(10));
  FScreenshotRequest::RequestScreenshot(heightShot,false,false);heightNote=2.8;
 }
 audio(0,false);heightWorld(dt);
}
#include "MetroHeightReview.inl"
