#include "MetroHeightFilm.inl"
void heightTest(double dt){
 if(stage==9||FScreenshotRequest::IsScreenshotRequested())return;
 if(heightFilm){heightMovie();return;}
 auto fail=[&](const TCHAR* why){UE_LOG(LogTemp,Error,TEXT("HEIGHT_FAIL %d %s"),shot,why);stage=9;FPlatformMisc::RequestExit(false);};
 if(shot>=25){
  UE_LOG(LogTemp,Display,TEXT("HEIGHT_OK %d %d %s"),shot,int(earlierRoofs),*review);
  stage=9;FPlatformMisc::RequestExit(false);return;
 }
 if(!stage){
  illuminate(0);if(!goHeight(shot)){fail(TEXT("load"));return;}
  heightMode=2;viewArc=-.89;clock=0.;stage=1;return;
 }
 clock+=dt; heightWorld(FMath::Min(dt,.05));
 if(clock<.32)return;clock=0.;
 auto take=[&](const TCHAR* name){shutter(review/FString::Printf(TEXT("%s_%02d.png"),name,shot));};
 if(stage==1){take(TEXT("Garden"));stage=10;return;}
 if(stage==10){
  auto& g=gardens[shot];P base=g.world(-40.,24.);
  V eye=pos(base,landingZ+46.);
  owner->Eye->SetWorldLocationAndRotation(eye*100.,(pos(g.mid(),landingZ-6.)-eye).Rotation());
  owner->Eye->SetFieldOfView(76.);
  take(TEXT("District"));stage=2;return;
 }
 if(earlierRoofs){groundAgain();shot++;stage=0;return;}
 if(stage==2){
  heightMode=0;tilt=-.124;
  for(int j=0;j<158;j++)stroll(1./24.,1.,0.,false);
  hideHero();heightView(0);stage=3;return;
 }
 if(stage==3){take(TEXT("Walk"));stage=4;return;}
 if(stage==4){
  auto& g=gardens[shot];double start=g.local(here()).X;
  for(int j=0;j<72;j++)stroll(1./24.,1.,0.,true);
  double end=g.local(here()).X;
  if(start<6.7||end<10.||end>10.19||car.speed!=0||!roofFree(here())){fail(TEXT("rail"));return;}
  UE_LOG(LogTemp,Display,TEXT("HEIGHT_WALK %d %.2f %.2f %.2f %.2f"),shot,start,end,landingZ,g.h);
  heightMode=1;tilt=-.19;stage=5;return;
 }
 if(stage==5){take(TEXT("View"));stage=6;return;}
 if(stage==6){illuminate(2);heightMode=2;viewArc=.933;stage=7;return;}
 if(stage==7){take(TEXT("Night"));stage=8;return;}
 groundAgain();
 if((here()-downstairs).Size()>.01||car.walking){fail(TEXT("exit"));return;}
 shot++;stage=0;
}
