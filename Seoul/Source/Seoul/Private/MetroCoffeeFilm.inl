// Three continuous twelve-second visits. The middle clip is at dusk.
void coffeeRecord(double dt){
 if(stage==9||FScreenshotRequest::IsScreenshotRequested())return;
 auto error=[&](const TCHAR* why){
  UE_LOG(LogTemp,Error,TEXT("BREW_FILM_FAIL %d %s"),shot,why);stage=9;FPlatformMisc::RequestExit(false);
 };
 constexpr int scenes[]={15,7,20};
 if(shot>=3){
  if(frame!=864||ordersDone!=3||!FFileHelper::SaveArrayToFile(pcm,*(review/TEXT("Street.pcm")))){error(TEXT("output"));return;}
  UE_LOG(LogTemp,Display,TEXT("BREW_FILM_OK %d %d %s"),ordersDone,frame,*review);stage=9;FPlatformMisc::RequestExit(false);return;
 }
 int district=scenes[shot];const auto& site=coffeeSites[district];
 if(!stage){
  if(!coffeeStart(district)){error(TEXT("start"));return;}
  illuminate(shot==1?2:shot==2?1:0);hide=true;stage=1;clock=0.;return;
 }
 if(stage==1){
  clock+=FMath::Min(dt,.10);
  if(clock<.61)return;
  stage=2;
 }
 int n=frame%288;const double t=1./24.;
 auto ease=[&](int a,int d){return FMath::SmoothStep(double(a),double(d),double(n));};
 Hongdae::Input keys;
 if(n<83)keys.drive=1.;
 if(n==87||n==195)if(!serveCoffee()){error(TEXT("order"));return;}
 drive(t,keys);bustle(t);footfall(t);
 P inward=site.inward();
 double sway=(shot==1?1.:-1.)*.36*sin(PI*ease(6,71));
 car.heading=atan2(inward.Y,inward.X)+PI*ease(232,286)+sway*(n>=83);
 orbit=n<83?sway:0;
 tilt=-.041-.129*ease(31,90)-.45*ease(151,183)+.50*ease(194,221);
 camera(t);
 auto view=[&](double x,double y,double z,double tx,double ty,double tz,double fov){
  double floorZ=coffeeLevel(site);
  V eye=pos(site.at(x,y),floorZ+z),target=pos(site.at(tx,ty),floorZ+tz);
  owner->Eye->SetWorldLocationAndRotation(eye*100.,(target-eye).Rotation());owner->Eye->SetFieldOfView(fov);
 };
 if(n<53&&shot==1)view(2.81-.6*ease(0,53),.57+1.84*ease(0,53),1.32,-1.6,3.83,1.32,88.);
 if(n<54&&shot==2)view(.08,-6.1+3.98*ease(0,54),1.68,0,.27,1.91,83.);
 if(shot==1&&n>=91&&n<157)view(-1.95+1.84*ease(91,157),3.52,1.39,-1.+1.11*ease(91,157),5.06,1.31,62.);
 if(shot==2&&n>=92&&n<157)view(.39+.31*ease(92,157),3.36,1.43,1.77-.42*ease(92,157),4.71,1.25,48.);
 int16 samples[1000];streetSound(samples,1000,0.,false);pcm.Append(reinterpret_cast<uint8*>(samples),sizeof(samples));
 shutter(review/FString::Printf(TEXT("Street_%04d.png"),++frame));
 if(n==287){
  if(!(tasted&(1u<<district))){error(TEXT("sip"));return;}
  UE_LOG(LogTemp,Display,TEXT("BREW_CLIP %d %.4f"),district,site.local(here()).Y);shot++;stage=0;
 }
}
