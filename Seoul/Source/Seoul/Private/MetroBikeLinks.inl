// Straight practice lines between pairs of actual station records. The bearing is for the game world only.
struct RideLink{int a,b;P end;};
TArray<RideLink> rideOptions[25];
int cycleCourse=-1;
bool linkReview=false;
bool readLinks(){
 Bytes src;if(!src.load(TEXT("bikelinks.bin"))||src.i()!=0x424c4e31||src.i()!=25)return false;
 for(int i=0;i<25;i++){
  int n=src.i();if(n<1||n>10)return false;
  for(int k=0;k<n;k++){
   int a=dockNumber(src.i());int b=dockNumber(src.i());P end=src.point();
   if(a<0||b<0||docks[a].district!=i||(docks[b].centre-end).Size()>7.)return false;
   rideOptions[i].Add(RideLink{a,b,end});
  }
 }
 return src.n==src.b.Num();
}
bool beginLink(int district,int optionIdx=0){
 if(district<0||district>=25||!rideOptions[district].IsValidIndex(optionIdx))return false;
 const auto& r=rideOptions[district][optionIdx];if(!startBike(r.a))return false;
 cycleTarget=r.b;cycleCourse=district;
 P delta=r.end-here();car.heading=atan2(delta.Y,delta.X);
 if(linkReview){
  for(auto& m:traffic)m.retire();
  resetPeople();resetZebras();
 }
 cycleCamera();return true;
}
void trialLinks(){
 if(stage==9||FScreenshotRequest::IsScreenshotRequested())return;
 if(shot==25){UE_LOG(LogTemp,Display,TEXT("BIKE_LINKS_OK 25 %s"),*review);stage=9;FPlatformMisc::RequestExit(false);return;}
 if(stage==2){
  clock+=FMath::Min(.05,double(owner->GetWorld()->GetDeltaSeconds()));
  if(clock<.30)return;
  shutter(review/FString::Printf(TEXT("Finish_%02d.png"),shot));stage=1;return;
 }
 if(stage==1){
  if(!leaveBike(true)){UE_LOG(LogTemp,Error,TEXT("BIKE_FAIL dock %d"),shot);stage=9;FPlatformMisc::RequestExit(false);return;}
  UE_LOG(LogTemp,Display,TEXT("BIKE_DOCKED %d"),shot);stage=0;shot++;return;
 }
 illuminate(0);
 for(int optionIdx=0;optionIdx<rideOptions[shot].Num();optionIdx++){
  if(!beginLink(shot,optionIdx))continue;
  auto r=rideOptions[shot][optionIdx];double length=(here()-r.end).Size(),distance=0.;
  int count=0;
  while(count++<3850){
   double gap=(here()-r.end).Size();
   bool stop=gap<.77+bicycle.speed*bicycle.speed/(mood==1?7.25:10.3);
   bool deck=false;
   auto u=P(cos(car.heading),sin(car.heading));
   double fore=surface(here()+u*.535,deck),rear=surface(here()-u*.535,deck);
   cyclePitch=atan2(FMath::Clamp(fore-rear,-.27,.27),1.07);
   pedal(.1,!stop,stop,0.);
   if(bicycle.metres-distance>15.){stream(here());cycleStands(here());distance=bicycle.metres;}
   if(bicycle.speed<.001||bicycle.metres>length+7.)break;
  }
  nearestDock=closestDock(here());
  double error=(docks[r.b].centre-here()).Size();
  if(error<=9.&&nearestDock==r.b&&bicycle.speed<=.31&&bicycle.metres>50.){
   UE_LOG(LogTemp,Display,TEXT("BIKE_LINK %d %d %d %.3f %.3f %d"),shot,docks[r.a].id,docks[r.b].id,bicycle.metres,error,optionIdx);
   stream(here());cycleStands(here(),true);cycleCamera();stage=1;
   P toward=(docks[r.b].centre-here()).GetSafeNormal();
   V eye=pos(here()-toward*4.+P(-toward.Y,toward.X)*1.45,lastZ+1.72);
   owner->Eye->SetWorldLocationAndRotation(eye*100.,(pos(here()+toward*1.7,lastZ+.89)-eye).Rotation());
   clock=0;stage=2;return;
  }
  UE_LOG(LogTemp,Display,TEXT("BIKE_RETRY %d %d %.2f of %.2f"),shot,optionIdx,bicycle.metres,length);
 }
 UE_LOG(LogTemp,Error,TEXT("BIKE_FAIL ride %d"),shot);stage=9;FPlatformMisc::RequestExit(false);
}
