bool coffeeReview=false,coffeeFilm=false;
bool coffeeStart(int district){
 if(district<0||district>=25)return false;
 const auto& site=coffeeSites[district];
 P entrance=site.at(0,-2.85),direction=site.inward();
 if(!jump(entrance,district))return false;
 car.walking=true;headView=true;first=false;aerial=false;
 car.speed=0.;car.x=entrance.X;car.y=entrance.Y;car.heading=atan2(direction.Y,direction.X);
 tilt=.075;orbit=0;bool deck=false;lastZ=surface(entrance,deck,true);
 focus=P(1.e7,1.e7);illuminate(0);locate();bustle(0);footfall(0);camera(0);
 return free(entrance,.24)&&!hitsDock(entrance,.24);
}
#include "MetroCoffeeFilm.inl"
void coffeeTest(double dt){
 if(coffeeFilm){coffeeRecord(dt);return;}
 if(stage==9||FScreenshotRequest::IsScreenshotRequested())return;
 auto fail=[&](const TCHAR* reason){
  UE_LOG(LogTemp,Error,TEXT("BREW_FAIL %d %s"),shot,reason);if(FParse::Param(FCommandLine::Get(),TEXT("CoffeeAudit"))){shot++;stage=0;return;}stage=9;FPlatformMisc::RequestExit(false);
 };
 if(shot>=25){
  UE_LOG(LogTemp,Display,TEXT("BREW_OK %d %s"),shot,*review);stage=9;FPlatformMisc::RequestExit(false);return;
 }
 const auto& site=coffeeSites[shot];
 if(!stage){
  if(!coffeeStart(shot)){fail(TEXT("spawn"));return;}
  hide=true;stage=1;clock=0.;return;
 }
 clock+=FMath::Min(dt,.1);
 if(clock<(stage==1?(shot==0?1.45:.46):.20))return;
 auto take=[&](const TCHAR* label){shutter(review/FString::Printf(TEXT("%s_%02d.png"),label,shot));clock=0.;stage++;};
 auto walk=[&](int steps){
  Hongdae::Input keys;keys.drive=1.;for(int j=0;j<steps;j++){drive(1./24.,keys);camera(1./24.);}
 };
 auto view=[&](double x,double y,double z,double tx,double ty,double tz,double fov){
  const double base=coffeeLevel(site);
  V eye=pos(site.at(x,y),base+z),target=pos(site.at(tx,ty),base+tz);
  owner->Eye->SetWorldLocationAndRotation(eye*100.,(target-eye).Rotation());owner->Eye->SetFieldOfView(fov);
 };
 if(stage==1){view(.47,-5.,1.58,0,0,1.87,86);take(TEXT("Front"));return;}
 if(stage==2){walk(49);tilt=-.12;camera(0);take(TEXT("Inside"));return;}
 if(stage==3){walk(34);P q=site.local(here());
  UE_LOG(LogTemp,Display,TEXT("BREW_IN %d %.4f %.4f %.5f"),shot,q.X,q.Y,lastZ-coffeeLevel(site));
  if(!SeoulCoffee::counter(q.X,q.Y)||FMath::Abs(lastZ-coffeeLevel(site))>.02){fail(TEXT("counter"));return;}
  if(free(site.at(2.24,1.43),.24)||free(site.at(1.55,1.43),.24)||free(site.at(1.7,.075),.24)||
     free(site.at(.01,4.41),.24)||free(site.at(0.,.12),.9)||!free(site.at(.0,.21),.24)){fail(TEXT("obstacle"));return;}
  if(!serveCoffee()||brewAge!=0.||!barista.mesh||!barista.mesh->IsVisible()){fail(TEXT("staff"));return;}
  for(int i=0;i<99;i++)coffeeUpdate(1./24.);
  if(!takeaway->IsVisible()||brewAge<4.){fail(TEXT("brew"));return;}
  view(.015,3.07,1.59,1.58,4.82,1.23,57);take(TEXT("Bakes"));return;
 }
 if(stage==4){illuminate(2);view(3.18,.41,1.49,-1.02,3.98,1.21,86);take(TEXT("Evening"));return;}
 if(stage==5){view(-.29,3.57,1.54,.02,5.17,1.28,74);take(TEXT("Serve"));return;}
 if(stage==6){view(.66,.56,1.61,-3.52,2.54,1.56,67);take(TEXT("Art"));return;}
 if(stage==7){
  if(!serveCoffee()||sipAge<0.||!(tasted&(1u<<shot))){fail(TEXT("collect"));return;}
  for(int i=0;i<43;i++)coffeeUpdate(1./24.);
  if(takeaway->IsVisible()||brewAge>=0.){fail(TEXT("drink"));return;}
  UE_LOG(LogTemp,Display,TEXT("BREW_SERVED %d %d"),shot,ordersDone);
  view(.09,3.79,1.45,.14,-1.,1.31,89);take(TEXT("Street"));return;}
 if(stage==8){
  car.heading+=PI;walk(83);
  P q=site.local(here());UE_LOG(LogTemp,Display,TEXT("BREW_OUT %d %.4f %.4f"),shot,q.X,q.Y);
  if(q.Y> -2.74){fail(TEXT("exit"));return;}
  shot++;stage=0;
 }
}
