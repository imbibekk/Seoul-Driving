// Westbound on Sajik-ro at Hyoja-ro. Use the ordinary tile loader, vehicle
// simulation, signals and crowd manager for the camera checks as well as play.
bool pavementReview=false,medianReview=false;
int walkCases=0,walkSamples=0,crossSample=0;
double walkDistance=0.;
P walkFocus;
double walkHeading=0.;
bool sajikStart(){
 const P site(-237.29,-197.98);
 if(!jump(site,-1)||!stream(site,true))return false;
 car.x=site.X;car.y=site.Y;car.heading=-2.945;car.speed=0;
 headView=false;first=false;hide=false;showKeys=false;aerial=false;orbit=tilt=0.;
 bool deck=false;lastZ=terrain(site)+.137;lastZ=surface(site,deck);
 if(deck||!free(site,.85))return false;
 locate();readLimit();camera(0);return true;
}
bool previousConflict(int district){
 struct CheckPoint{double x,y,heading;int original;};
 static constexpr CheckPoint sites[25][4]={
 #include "FootwaySites.inl"
 };
 if(district<0||district>=25)return false;
 for(const auto& item:sites[district]){
  if(!item.original)continue;
  walkFocus=P(item.x,item.y);walkHeading=item.heading;
  P u(cos(item.heading),sin(item.heading));
  if(!jump(walkFocus-u*12.,-1)||(here()-walkFocus).Size()>47.)continue;
  UE_LOG(LogTemp,Display,TEXT("MEDIAN_SITE %d %d %.2f %.2f"),district,item.original,walkFocus.X,walkFocus.Y);
  return true;
 }
 return false;
}
void pavementError(const TCHAR* reason){
 UE_LOG(LogTemp,Error,TEXT("PAVEMENT_ERR %s shot %d tick %d"),reason,shot,ticks);
 stage=99;FPlatformMisc::RequestExit(false);
}
void medianCheck(){
 if(stage==99||FScreenshotRequest::IsScreenshotRequested())return;
 if(stage==2){
  if(++shot==25){
   UE_LOG(LogTemp,Display,TEXT("MEDIAN_END %d %d %.2f %s"),walkCases,walkSamples,walkDistance,*review);
   stage=99;FPlatformMisc::RequestExit(false);return;
  }
  stage=0;
 }
 if(!stage){
  if(!previousConflict(shot)){pavementError(TEXT("launch"));return;}
  pulseHour(3056);ticks=0;stage=1;hide=true;headView=false;
  ++walkCases;
 }
 for(int j=0;j<8;j++){
  P old[42];int ids[42];int k=0;
  for(const auto& w:walkers){ids[k]=w.live?w.pathId:-2;old[k++]=w.p;}
  bustle(.05);footfall(.05);++ticks;k=0;
  for(const auto& w:walkers){
   int n=k++;
   if(!w.live)continue;
   if(!clearOfTraffic(w.p)||inReservation(w.p)){pavementError(TEXT("live lane"));return;}
   if(w.pathId>=0){
    double clearance=0.;
    double delta=(w.p-walkAt(w.pathId,w.s,&clearance)).Size();
    if(delta>clearance+.0001){pavementError(TEXT("sidestep"));return;}
    if(ticks%20==0)UE_LOG(LogTemp,Display,TEXT("MEDIAN_AT %d %d %d %.4f %.4f %.4f"),shot,ticks,w.pathId,w.p.X,w.p.Y,w.s);
   }
   if(ids[n]==w.pathId)walkDistance+=FMath::Min(.14,(old[n]-w.p).Size());
   ++walkSamples;
  }
 }
 skyGrade(.04);rainField(.04);leafFall(.04);
 P u(cos(walkHeading),sin(walkHeading));
 V eye=pos(walkFocus-u*29.,terrain(walkFocus)+32.);
 V aim=pos(walkFocus+u*3.,terrain(walkFocus)+.3);
 owner->Eye->SetWorldLocationAndRotation(eye*100.,(aim-eye).Rotation());owner->Eye->SetFieldOfView(66.);
 if(ticks<200)return;
 FScreenshotRequest::RequestScreenshot(review/FString::Printf(TEXT("District_%02d.png"),shot+1),false,false);
 stage=2;
}
void pavementsCheck(){
 if(stage==99||FScreenshotRequest::IsScreenshotRequested())return;
 if(!stage){
  if(!sajikStart()){pavementError(TEXT("start"));return;}
  pulseHour(3056);ticks=0;stage=1;
 }
 if(stage==2){
  if(++shot>=3){
   UE_LOG(LogTemp,Display,TEXT("PAVEMENT_END %s"),*review);stage=99;FPlatformMisc::RequestExit(false);return;
  }
  stage=1;ticks=0;
 }
 bool moving=false;
 for(int j=0;j<(shot==2?8:1);j++){
  bustle(.033);footfall(.033);
  if(shot==2){
   for(int k=0;k<6;k++){
    auto& z=junctions[k];
    if(!z.lane||!z.actors||(z.lane->p-P(-300.55,-200.08)).Size()>.2)continue;
    if(ticks%22==0&&!j)UE_LOG(LogTemp,Display,TEXT("SAJIK_ZEBRA %d %d %.2f %.2f"),ticks,int(z.phase.phase),z.legs[0].y,z.legs[1].y);
    if(z.phase.permit()&&FMath::Abs(z.legs[0].y)<3.&&FMath::Abs(z.legs[1].y)<5.){
     moving=true;crossSample=z.lane->siteIndex;break;
    }
   }
   if(moving)break;
  }
 }
 camera(.033);skyGrade(.033);rainField(.033);leafFall(.033);
 if(shot){
  hide=true;
  V eye=pos(shot==1?P(-209.,-190.):P(-277.,-199.),terrain(here())+(shot==1?55.:15.));
  V aim=pos(shot==1?P(-290.,-201.):P(-301.,-200.),terrain(here())+.8);
  owner->Eye->SetWorldLocationAndRotation(eye*100.,(aim-eye).Rotation());owner->Eye->SetFieldOfView(shot==1?56.:69.);
 }
 ++ticks;
 if(shot==2){
  if(ticks>210){pavementError(TEXT("crossing"));return;}
  if(!moving)return;
  UE_LOG(LogTemp,Display,TEXT("SAJIK_WALK %d after %d"),crossSample,ticks);
  for(const auto& m:traffic)if(m.live&&m.speed<.35&&FMath::Abs(m.heading.X)>.82&&FMath::Abs(m.point.Y-measuredZebra.Y)<15.){
   double bar=(paintLimits[m.heading.X>0.?1:2]-m.point.X)/m.heading.X;
   if(bar> -6.&&bar<13.)UE_LOG(LogTemp,Display,TEXT("SAJIK_STOP %.3f %.3f %.3f"),m.point.X,m.point.Y,bar);
  }
 }else if(ticks<(shot?25:54))return;
 int liveCount=0;
 for(const auto& w:walkers)if(w.live){
  liveCount++;
  UE_LOG(LogTemp,Display,TEXT("PAVEMENT_WALK %d %d %.3f %.3f"),shot,w.pathId,w.p.X,w.p.Y);
 }
 UE_LOG(LogTemp,Display,TEXT("PAVEMENT_VIEW %d %d"),shot,liveCount);
 FScreenshotRequest::RequestScreenshot(review/FString::Printf(TEXT("Footway_%02d.png"),shot),false,false);
 stage=2;
}
