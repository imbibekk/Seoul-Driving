// Palace stops stay in the continuous City world. Coordinate frame is metres east and south.
struct PalaceView{const TCHAR* title;int tx,ty,slot;double ex,ey,ez,x,y,z,fov;};
static constexpr int palaceCount=12;
const PalaceView palaceSpots[palaceCount]={
#include "MetroPalaceViews.inl"
};
int palaceSlot=-1;
bool palaceHike=false,palaceHigh=false,palaceReview=false,palaceFilm=false,earlierPalace=false;
double palaceGrade=0.;
P palaceOrigin;
void palaceLens(double t){
 const auto& v=palaceSpots[palaceSlot];
 P hallFocus(v.x,v.y),axis=P(v.ex,v.ey)-hallFocus;
 P hereEye=hallFocus+axis*(1.+.27*t)+P(-axis.Y,axis.X)*(.62*t);
 optic=pos(hereEye,palaceGrade+v.ez+(axis.Size()*.72+9.)*t);
 auto aim=(pos(hallFocus,palaceGrade+v.z*.85+v.z*(.15+.38*t))-optic).Rotation();
 azimuth=aim.Yaw;altitude=aim.Pitch;angleView=v.fov+t*(57.-v.fov);
 palaceOrigin=hereEye;look();
}
bool goPalace(int i){
 if(i<0||i>=palaceCount)return false;
 const auto& v=palaceSpots[i];P target(v.ex,v.ey);
 if(!jump(target,-1))return false;
 // The nearest road may be outside the palace walls.
 if(!stream(target,true))return false;
 auto* tile=tiles.Find(FIntPoint(v.tx,v.ty));
 if(!tile||!tile->blocks.IsValidIndex(v.slot))return false;
 auto& hall=tile->blocks[v.slot];
 if(!earlierPalace&&!hall.palace)return false;
 palaceGrade=hall.datum;palaceSlot=i;housingTour=alleyTour=loft=false;
 photo=true;postcard=-1;photoNote=0;camera(0);palaceLens(palaceHigh?1.:0.);
 if(checking)UE_LOG(LogTemp,Display,TEXT("PALACE_STOP %d %d %d %d %.2f %.2f %.2f"),i,v.tx,v.ty,v.slot,hall.top-palaceGrade,(target-here()).Size(),palaceGrade);
 return true;
}
bool palaceWalk(){
 if(palaceSlot<0)return false;
 const auto& v=palaceSpots[palaceSlot];P target(v.ex,v.ey),place=target;
 // Prefer the photographer's position on the ground. For a view over a pond or
 // a covered walk, move back to a nearby patch with room for the character.
 bool found=false;
 for(int r=0;r<=25&&!found;r++){
  for(int i=0;i<(r?32:1);i++){
   double a=i*PI/16.;P q=target+P(cos(a),sin(a))*r;
   if(!within(q)||!free(q,.43)||!free(q+(P(v.x,v.y)-q).GetSafeNormal()*1.5,.32))continue;
   place=q;found=true;break;
  }
 }
 if(!found)return false;
 car.x=place.X;car.y=place.Y;car.heading=atan2(v.y-place.Y,v.x-place.X);car.walking=true;
 car.speed=0;headView=false;tilt=.04;orbit=0;first=false;
 bool deck=false;lastZ=terrain(place);lastZ=surface(place,deck);
 locate();exitLens();return true;
}
void palaceTest(double dt){
 if(stage==9||FScreenshotRequest::IsScreenshotRequested())return;
 auto fail=[&](const TCHAR* why){UE_LOG(LogTemp,Error,TEXT("PALACE_FAIL %d %s"),shot,why);stage=9;FPlatformMisc::RequestExit(false);};
 if(palaceHike){
  constexpr double tickSeconds=1./24.;
  const int gates[]={2,3,0};
  if(shot==3){
   if(frame!=576||!FFileHelper::SaveArrayToFile(pcm,*(review/TEXT("Street.pcm")))){fail(TEXT("sound"));return;}
   UE_LOG(LogTemp,Display,TEXT("PALACE_HIKE_OK %d %s"),frame,*review);
   stage=9;FPlatformMisc::RequestExit(false);return;
  }
  Hongdae::Input keys;keys.drive=1.;keys.run=true;
  if(!stage){
   illuminate(0);palaceHigh=false;hide=true;
   if(!goPalace(gates[shot])||!palaceWalk()){fail(TEXT("start on foot"));return;}
   int lead=shot==2?300:201;
   for(int j=0;j<lead;j++)drive(1./60.,keys);
   palaceOrigin=here();clock=0;stage=1;
  }
  if(stage==1){
   clock+=dt;
   camera(.042);footfall(.042);bustle(.042);
   if(clock<1.22)return;
   stage=2;
  }
  int f=frame%192;
  if(f<23||f>=162)keys.run=false;
  if(f>=177)keys.drive=0.;
  drive(tickSeconds,keys);
  tilt=shot==2?.072+.32*FMath::SmoothStep(119.,188.,double(f)):.09;
  if(shot==2)orbit=-.22*FMath::SmoothStep(104.,168.,double(f));
  footfall(tickSeconds);bustle(tickSeconds);camera(tickSeconds);
  int16 samples[1000];streetSound(samples,1000,0,false);pcm.Append(reinterpret_cast<uint8*>(samples),sizeof(samples));
  shutter(review/FString::Printf(TEXT("Street_%04d.png"),++frame));
  if(frame%192==0){
   double travel=(here()-palaceOrigin).Size();
   UE_LOG(LogTemp,Display,TEXT("PALACE_HIKE %d %.3f %.3f"),shot,travel,lastZ-palaceGrade);
   if(!car.walking||travel<31.||(shot==2&&lastZ-palaceGrade<3.05)){fail(TEXT("route"));return;}
   stage=0;shot++;
  }return;
 }
 if(shot>=(palaceFilm?4:palaceCount)){
  if(palaceFilm&&(frame!=576||!FFileHelper::SaveArrayToFile(pcm,*(review/TEXT("Street.pcm"))))){fail(TEXT("audio"));return;}
  if(!earlierPalace){
   if(!stream(P(6394.,7441.),true)){fail(TEXT("south tile"));return;}
   auto* southTile=tiles.Find(FIntPoint(6,7));
   if(!southTile||!southTile->blocks.IsValidIndex(10)||!southTile->blocks[10].palace){fail(TEXT("south model"));return;}
  }
  UE_LOG(LogTemp,Display,TEXT("PALACE_OK %d %d %s"),int(earlierPalace),frame,*review);
  stage=9;FPlatformMisc::RequestExit(false);return;
 }
 const int chapters[]={0,1,6,9};
 int index=palaceFilm?chapters[shot]:shot;
 if(!stage){
  palaceHigh=false;illuminate(0);
  if(!goPalace(index)){fail(TEXT("arrival"));return;}
  hide=true;gridLines=seeControls=false;stage=1;clock=0;
 }
 clock+=dt;
 if((stage<=2&&clock<1.15)||stage==1){bustle(.04);footfall(.04);stage=2;return;}
 if(palaceFilm){
  palaceLens(.5-.5*cos((frame%144)*PI/143.));
  bustle(1./24.);footfall(1./24.);
  int16 samples[1000];streetSound(samples,1000,0,false);pcm.Append(reinterpret_cast<uint8*>(samples),sizeof(samples));
  shutter(review/FString::Printf(TEXT("Street_%04d.png"),++frame));
  if(frame%144==0){exitLens();stage=0;shot++;}
 }else if(stage==2){
  if(!earlierPalace&&index==0){
   int guests=0;for(auto& person:walkers)if(person.live&&(person.p-P(0,-465)).GetAbsMax()<47)guests++;
   UE_LOG(LogTemp,Display,TEXT("PALACE_VISITORS %d"),guests);
   if(guests<4){fail(TEXT("visitors"));return;}
  }
  shutter(review/FString::Printf(TEXT("Hall_%02d.png"),index));stage=3;clock=0;
 }else if(stage==3){
  palaceLens(1.);stage=4;clock=0;
 }else if(stage==4){
  if(clock<.42)return;
  shutter(review/FString::Printf(TEXT("Sky_%02d.png"),index));stage=5;
 }else if(stage==5){
  if(earlierPalace){exitLens();stage=0;shot++;return;}
  illuminate(2);lightStreet();palaceLens(0);stage=6;clock=0;
 }else if(stage==6){
  if(clock<.68)return;
  shutter(review/FString::Printf(TEXT("Night_%02d.png"),index));stage=7;
 }else if(stage==7){
  illuminate(0);lightStreet();if(!palaceWalk()||!car.walking||photo||!free(here(),.235)){fail(TEXT("walk"));return;}
  palaceOrigin=here();stage=8;clock=0;
 }else{
  if(clock<.47){camera(.04);return;}
  Hongdae::Input keys;keys.drive=1.;
  for(int stepNum=0;stepNum<18;stepNum++)drive(1./60.,keys);
  camera(.05);
  double moved=(here()-palaceOrigin).Size();
  if(!car.walking||moved<.07||!free(here(),.23)){fail(TEXT("move"));return;}
  UE_LOG(LogTemp,Display,TEXT("PALACE_WALK %d %.2f %.3f %.3f"),index,moved,here().X,here().Y);
  shutter(review/FString::Printf(TEXT("Walk_%02d.png"),index));
  if(index==0||index==2||index==3){
   // Exercise both open portals and the complete approach, using normal movement.
   double distance=(P(palaceSpots[index].x,palaceSpots[index].y)-here()).Size();
   double targetDistance=index==0?distance-15.18:distance+10.;
   keys.run=true;
   for(int stepNum=0;stepNum<FMath::RoundToInt(targetDistance*60./5.2);stepNum++)drive(1./60.,keys);
   double travel=(here()-palaceOrigin).Size();
   UE_LOG(LogTemp,Display,TEXT("PALACE_PATH %d %.2f %.2f %.2f"),index,travel,targetDistance,lastZ-palaceGrade);
   if(travel<targetDistance-.25||(index==0&&lastZ-palaceGrade<3.05)){fail(TEXT("approach"));return;}
  }
  stage=0;shot++;
 }
}
