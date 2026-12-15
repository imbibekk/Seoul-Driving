// A photograph can start at the current street or at any of the twelve marked views.
// The car stays at the selected stop while the lens moves independently.
struct ViewPoint{ const TCHAR* label;int site;double x,y,turn,pitch,height,fov; };
bool alleyTour=false;
int photoCount()const{return alleyTour?25:viewCount;}
const ViewPoint* views()const{
 static const ViewPoint backstreets[]={
 #include "MetroAlleyViews.inl"
 };
 static_assert(UE_ARRAY_COUNT(backstreets)==25);
 if(alleyTour)return backstreets;
 static const ViewPoint choices[]={
  {TEXT("Hongik University"),29,0,0,15,8,3.55,64},
  {TEXT("Seongsu  /  Yeonmujang-gil"),-1,6645.,3411.6,24,10,2.25,65},
  {TEXT("Teheran-ro"),30,0,0,-26,24,3.6,64},
  {TEXT("Dongjak"),2,0,0,-25,6,2.4,64},
  {TEXT("Sejong-daero"),25,0,0,-41,8,5.4,58},
  {TEXT("Jamsil"),26,0,0,6,14,4.7,62},
  {TEXT("Nowon"),16,0,0,-25,12,3.2,62},
  {TEXT("Guro"),9,0,0,18,10,2.6,64},
  {TEXT("Yeouido"),31,0,0,55,37,13.,72},
  {TEXT("Gangnam"),6,0,0,-18,12,3.,62},
  {TEXT("Yangcheon"),22,0,0,-23,5,2.5,67},
  {TEXT("Seongsu  /  East"),-1,6906.,3513.2,157,8,2.5,61}
 };
 static_assert(UE_ARRAY_COUNT(choices)==viewCount);
 return choices;
}
static constexpr int viewCount=12;
bool photo=false,gridLines=false,seeControls=true,photoReview=false,photoFilm=false;
int postcard=-1,curPhoto=0;
V optic=V::ZeroVector;
double azimuth=0,altitude=0,angleView=65,photoNote=0;
FString photoMessage,photoFile;
void look(){
 owner->Eye->SetWorldLocationAndRotation(optic*100.,FRotator(altitude,azimuth,0));
 owner->Eye->SetFieldOfView(float(angleView));
}
void enterLens(){
 photo=true;postcard=-1;seeControls=true;gridLines=false;photoNote=0;
 if(aerial||cabVisible){aerial=false;orbit=tilt=0;camera(0);}
 optic=owner->Eye->GetComponentLocation()*.01;
 auto angles=owner->Eye->GetComponentRotation();
 azimuth=angles.Yaw;altitude=angles.Pitch;
 angleView=owner->Eye->FieldOfView;
 look();
}
void exitLens(){
 palaceSlot=-1;palaceHigh=false;photo=false;housingTour=false;loft=false;camera(0);
}
bool visit(int n){
 const auto& view=views()[n];
 if(!jump(view.site<0?P(view.x,view.y):stops[view.site].point,view.site))return false;
 photo=true;postcard=n;photoNote=0;
 for(int i=0;i<13;i++)bustle(.045);
 camera(0);
 optic=pos(here(),lastZ+view.height);
 if(alleyTour){
  P mark(view.x,view.y);
  if((mark-here()).SizeSquared()<35.*35.&&free(mark,.28,true))
   optic=pos(mark,terrain(mark)+.137+view.height);
 }
 azimuth=(alleyTour?0.:FMath::RadiansToDegrees(car.heading))+view.turn;
 altitude=view.pitch;angleView=view.fov;
 look();return true;
}
void moveLens(double distance,double side,double up,double rotate,double pitch,double zoom){
 azimuth=FMath::UnwindDegrees(azimuth+rotate);
 altitude=FMath::Clamp(altitude+pitch,-87.,87.);
 angleView=FMath::Clamp(angleView+zoom,19.,99.);
 double a=FMath::DegreesToRadians(azimuth);
 P forward(cos(a),sin(a)),delta=forward*distance+P(-forward.Y,forward.X)*side;
 int steps=FMath::Max(1,FMath::CeilToInt(delta.Size()/.14));
 P p(optic.X,optic.Y);
 for(int i=0;i<steps;i++){
  P q=p+delta/steps;
  if((q-(palaceSlot>=0?palaceOrigin:here())).SizeSquared()>35.*35.||!free(q,.24,true))break;
  p=q;
 }
 optic.X=p.X;optic.Y=p.Y;
 double low=FMath::Max(terrain(p),palaceSlot>=0?palaceGrade-.7:lastZ-.7)+.53;
 optic.Z=FMath::Clamp(optic.Z+up,low,FMath::Max(low,palaceSlot>=0?palaceGrade+100.:housingTour?homeTop+65.:lastZ+42.));
 look();
}
void shutter(const FString& file){
 photoFile=file;
 FScreenshotRequest::RequestScreenshot(file,false,false);
}
void lensInput(APlayerController* pc,double dt){
 auto key=[&](FKey k){return pc->WasInputKeyJustPressed(k);};
 auto held=[&](FKey k){return int(pc->IsInputKeyDown(k));};
 if(key(EKeys::C)||key(EKeys::Enter)||key(EKeys::Escape)){exitLens();return;}
 if(key(EKeys::P)){
  if(palaceSlot>=0){palaceHigh=!palaceHigh;palaceLens(palaceHigh?1.:0.);}
  else if(!goPalace(0)){photoMessage=TEXT("View unavailable");photoNote=2.;}
  return;
 }
 if(key(EKeys::G)&&palaceSlot>=0){if(!palaceWalk()){photoMessage=TEXT("No clear footing");photoNote=2.;}return;}
 if(key(EKeys::R)){
  palaceSlot=-1;palaceHigh=false;
  if(housingTour){loft=!loft;estateLens(loft?1.:0.);}
  else if(!visitEstate(current>=0&&current<25?current:12)){photoMessage=TEXT("View unavailable");photoNote=2.;}
  return;
 }
 if(key(EKeys::U)){
  palaceSlot=-1;palaceHigh=false;housingTour=false;loft=false;
  alleyTour=!alleyTour;
  if(!visit(0)){alleyTour=!alleyTour;photoMessage=TEXT("Street unavailable");photoNote=2.;}
  return;
 }
 if(key(EKeys::Right)||key(EKeys::Left)){
  if(palaceSlot>=0){
   if(!goPalace((palaceSlot+(key(EKeys::Right)?1:palaceCount-1))%palaceCount)){photoMessage=TEXT("View unavailable");photoNote=2.;}
   return;
  }
  if(housingTour){
   if(!visitEstate((homeSlot+(key(EKeys::Right)?1:24))%25)){photoMessage=TEXT("View unavailable");photoNote=2.;}
   return;
  }
  int next=postcard<0?(key(EKeys::Right)?0:photoCount()-1):(postcard+(key(EKeys::Right)?1:-1)+photoCount())%photoCount();
  if(!visit(next)){photoMessage=TEXT("Street unavailable");photoNote=2.;}
  return;
 }
 if(key(EKeys::J)){illuminate((mood+1)%3);lightStreet();}
 if(key(EKeys::B))seeControls=!seeControls;
 if(key(EKeys::T))gridLines=!gridLines;
 photoNote-=dt;
 if(!photoFile.IsEmpty()&&!FScreenshotRequest::IsScreenshotRequested()){
  bool ok=IFileManager::Get().FileSize(*photoFile)>0;
  photoMessage=ok?TEXT("Saved to Screenshots  /  Seoul"):TEXT("Could not save photo");
  photoNote=2.7;photoFile.Reset();
 }
 float dx=0,dy=0;pc->GetInputMouseDelta(dx,dy);
 const double photoDelta=FMath::Min(.1,dt),travel=photoDelta*(held(EKeys::LeftShift)?8.:3.35);
 moveLens((held(EKeys::W)-held(EKeys::S))*travel,(held(EKeys::D)-held(EKeys::A))*travel,(held(EKeys::E)-held(EKeys::Q))*travel,
   dx*.0027*angleView+(held(EKeys::L)-held(EKeys::H))*photoDelta*57.,dy*.0027*angleView+(held(EKeys::Up)-held(EKeys::Down))*photoDelta*37.,
   (held(EKeys::X)-held(EKeys::Z))*photoDelta*30.+(int(key(EKeys::MouseScrollDown))-int(key(EKeys::MouseScrollUp)))*4.);
 if(key(EKeys::SpaceBar)&&photoFile.IsEmpty()&&!FScreenshotRequest::IsScreenshotRequested()){
  FString folder=FPaths::ConvertRelativePathToFull(FPaths::ScreenShotDir()/TEXT("Seoul"));
  IFileManager::Get().MakeDirectory(*folder,true);
  FString name=FString::Printf(TEXT("Seoul-%s-%s.png"),*FDateTime::Now().ToString(TEXT("%Y%m%d-%H%M%S")),*FGuid::NewGuid().ToString().Left(6));
  shutter(folder/name);
 }
}
void photoTest(double dt){
 if(stage==9||FScreenshotRequest::IsScreenshotRequested())return;
 auto fail=[&](const TCHAR* what){UE_LOG(LogTemp,Error,TEXT("PHOTO_BAD %d %s"),curPhoto,what);stage=9;FPlatformMisc::RequestExit(false);};
 if(curPhoto>=photoCount()){
  if(photoFilm&&!FFileHelper::SaveArrayToFile(pcm,*(review/TEXT("Street.pcm")))){fail(TEXT("sound"));return;}
  UE_LOG(LogTemp,Display,TEXT("PHOTO_DONE %d previous %d frames %d %s"),curPhoto,int(previousFront),frame,*review);
  stage=9;FPlatformMisc::RequestExit(false);return;
 }
 if(!stage){
  if(!photoFilm&&curPhoto==0){
   enterLens();V prev=optic;moveLens(.2,0.,1.,10.,-1.,-90.);
   if(!photo||angleView!=19.||optic.Z<prev.Z+.99){fail(TEXT("motion"));return;}
   moveLens(-.2,0.,0.,0.,-97.,150.);
   if(altitude!=-87.||angleView!=99.){fail(TEXT("clamp"));return;}
   exitLens();
  }
  illuminate(photoFilm?(curPhoto+1)%3:1);
  if(!visit(curPhoto)){fail(TEXT("arrival"));return;}
  gridLines=false;seeControls=false;shot=0;stage=1;clock=0;
  if(alleyTour)UE_LOG(LogTemp,Display,TEXT("ALLEY_AT %d poles %d spans %d drops %d lamps %d"),curPhoto,localPoles,localSpans,localDrops,localLamps);
  UE_LOG(LogTemp,Display,TEXT("PHOTO_AT %d x %.3f y %.3f yaw %.2f trim %d panels %d"),curPhoto,optic.X,optic.Y,azimuth,detailsDrawn,newFacades);
  return;
 }
 clock+=dt;
 if(stage==1&&clock<(shot?.63:1.34))return;
 if(photoFilm){
  stage=2;
  const double tick=1./24.;
  double t=shot/95.;
  const auto& view=views()[curPhoto];
  azimuth=(alleyTour?0.:FMath::RadiansToDegrees(car.heading))+view.turn+(t-.5)*(curPhoto%2?-14.:14.);
  angleView=view.fov+4.-9.*t;
  optic.Z=(alleyTour?terrain(P(view.x,view.y))+.137:lastZ)+view.height+2.15*(.5-.5*cos(t*PI));
  altitude=view.pitch-3.*t;
  bustle(tick);footfall(tick);lightStreet();look();
  int16 samples[1000];streetSound(samples,1000,0,false);pcm.Append(reinterpret_cast<uint8*>(samples),sizeof(samples));
  shutter(review/FString::Printf(TEXT("Street_%04d.png"),++frame));
  if(++shot==96){curPhoto++;stage=0;}
  return;
 }
 if(stage==1){
  FString name=shot<3?FString::Printf(TEXT("View_%02d_%d.png"),curPhoto,shot):TEXT("Viewfinder.png");
  shutter(review/name);stage=2;clock=0;return;
 }
 if(IFileManager::Get().FileSize(*photoFile)<16000){if(clock>12)fail(TEXT("file"));return;}
 if(++shot==1){illuminate(0);lightStreet();}
 else if(shot==2){illuminate(2);lightStreet();}
 else if(shot==3&&curPhoto==0&&!previousFront){seeControls=true;gridLines=true;}
 else{
  exitLens();if(photo||FMath::Abs(owner->Eye->FieldOfView-79.)>.01){fail(TEXT("return"));return;}
  curPhoto++;stage=0;return;
 }
 stage=1;clock=0;
}
