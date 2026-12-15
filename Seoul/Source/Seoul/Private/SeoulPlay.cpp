#include "SeoulPlay.h"
#include "Kismet/GameplayStatics.h"
#include "Camera/CameraComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "CollisionShape.h"
#include "Components/DecalComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInterface.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Canvas.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/BufferArchive.h"
#include "Serialization/MemoryReader.h"
#include "UnrealClient.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/Guid.h"
#include "HAL/FileManager.h"
#include "ProceduralMeshComponent.h"
#include "HAL/PlatformMisc.h"
#include "InputCoreTypes.h"

namespace {
const FVector2D Jobs[]={{-152,-5.85},{-14.09,-5.85},{132.37,-5.85},{Hongdae::StationDelivery::dropX,Hongdae::StationDelivery::entryY}};
const FVector2D Views[]={{-5.28,99.44},{62.49,88.45},{-198.82,355.21}};
const FVector2D Subjects[]={{-3.66,79.8},{72.12,88.09},{-208.56,357.08}};
const TCHAR* Captions[]={TEXT("Turn right onto Yanghwa-ro"),TEXT("Pass Hongik University Station Exit 9"),TEXT("Stop near Exit 8"),TEXT("E  /  Walk to Exit 8"),TEXT("Delivery complete  /  Free roam")};
UStaticMesh* FindBody(const FString& Name){
 const FString Part=TEXT("SM_")+Name;
 return LoadObject<UStaticMesh>(nullptr,*(TEXT("/Game/Seoul/Meshes/")+Part+TEXT(".")+Part));
}
}
ASeoulGameMode::ASeoulGameMode(){
 DefaultPawnClass=ASeoulDriver::StaticClass();
 HUDClass=ASeoulHUD::StaticClass();
}
ASeoulDriver::ASeoulDriver(){
 PrimaryActorTick.bCanEverTick=true;
 SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Origin")));
 Lens=CreateDefaultSubobject<UCameraComponent>(TEXT("Camera"));
 Lens->SetupAttachment(RootComponent);
 Sedan=CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Fastback"));
 Sedan->SetupAttachment(RootComponent);
 Sedan->SetAbsolute(true,true,true);
 Sedan->SetCollisionEnabled(ECollisionEnabled::NoCollision);
}
void ASeoulDriver::BeginPlay(){
 Super::BeginPlay();
 Body=FindBody(TEXT("CarPaint"));Sedan->SetStaticMesh(Body);
 FFileHelper::LoadFileToArray(Heights,*(FPaths::ProjectContentDir()/TEXT("StreetData/grade.bin")));
 TArray<FString> Rows;
 FFileHelper::LoadFileToStringArray(Rows,*(FPaths::ProjectContentDir()/TEXT("StreetData/edges.csv")));
 for(const FString& Row:Rows){
  TArray<FString> Fields;Row.ParseIntoArray(Fields,TEXT(","));
  if(Fields.Num()==4)Lines.Emplace(FCString::Atod(*Fields[0]),FCString::Atod(*Fields[1]),FCString::Atod(*Fields[2]),FCString::Atod(*Fields[3]));
 }
 Rows.Reset();
 FFileHelper::LoadFileToStringArray(Rows,*(FPaths::ProjectContentDir()/TEXT("StreetData/network.csv")));
 for(const FString& Row:Rows){
  TArray<FString> T;Row.ParseIntoArray(T,TEXT(","));
  if(T.Num()!=5)continue;
  const Hongdae::Point A{FCString::Atod(*T[0]),FCString::Atod(*T[1])},B{FCString::Atod(*T[2]),FCString::Atod(*T[3])};
  const int32 Mode=FCString::Atoi(*T[4]);
  ++NetworkEdges;WalkNet.Connect(A,B,true);if(Mode)DriveNet.Connect(A,B,Mode==2);
 }
 Rows.Reset();
 FFileHelper::LoadFileToStringArray(Rows,*(FPaths::ProjectContentDir()/TEXT("StreetData/traffic.csv")));
 for(const FString& Row:Rows){
  TArray<FString> T;Row.ParseIntoArray(T,TEXT(","));
  if(T.Num()!=5)continue;
  auto* M=NewObject<UStaticMeshComponent>(this);
  M->SetMobility(EComponentMobility::Movable);M->SetStaticMesh(FindBody(T[0]));
  M->SetCollisionEnabled(ECollisionEnabled::NoCollision);M->RegisterComponent();
  Movers.Add(M);
  double V=FCString::Atod(*T[3]);Fleet.Emplace(FCString::Atod(*T[1]),FCString::Atod(*T[2]),V,FCString::Atod(*T[4]));
  SetPosition(M,FCString::Atod(*T[1]),FCString::Atod(*T[2]),V<0?PI:0.);
 }
 InitBusParts();
 RestartRoute(false);
 InitWalkers();
 InitCourier();
 // A shallow projection preserves contact on uneven paving under diffuse sky.
 // The projected footprint follows the body through turns and changes in grade.
 UMaterialInterface* Shade=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Seoul/Materials/M_ContactShade.M_ContactShade"));
 auto Contact=[Shade](UPrimitiveComponent* Parent,FVector Extents,FVector Offset=FVector::ZeroVector){
  if(!Parent||!Shade)return;
  Parent->SetReceivesDecals(true);
  auto* Patch=UGameplayStatics::SpawnDecalAttached(Shade,Extents,Parent,NAME_None,Offset,FRotator(-90.,0.,0.));
  Parent->SetReceivesDecals(false);
  if(Patch){
   Patch->SetFadeScreenSize(.008f);
   Patch->SetVisibility(Parent->IsVisible());
  }
 };
 for(auto& Person:Pedestrians)Contact(Person.Get(),FVector(12.,54.,70.));
 Contact(GuideReader.Get(),FVector(12.,54.,65.));
 Contact(CourierMesh.Get(),FVector(14.,56.,71.));
 auto VehicleShade=[&Contact](UStaticMeshComponent* Vehicle,bool Coach){
  Contact(Vehicle,Coach?FVector(32.,192.,716.):FVector(21.,148.,320.));
  for(double Side:{-1.,1.})for(double End:{-1.,1.})
   Contact(Vehicle,FVector(16.,30.,48.),FVector((Coach?302.:139.)*End,(Coach?106.:82.)*Side,0.));
 };
 VehicleShade(Sedan.Get(),false);
 for(int32 I=0;I<Movers.Num();++I)VehicleShade(Movers[I].Get(),Fleet[I].bus());
 FindSignals();
 AddCarLamps();
#if !UE_BUILD_SHIPPING
 Recording.route271=IsRunningGame()&&FParse::Param(FCommandLine::Get(),TEXT("HongdaeRoute271"));
 Recording.exit9=!Recording.route271&&IsRunningGame()&&FParse::Param(FCommandLine::Get(),TEXT("HongdaeExit9"));
 Recording.lane=!Recording.route271&&!Recording.exit9&&IsRunningGame()&&FParse::Param(FCommandLine::Get(),TEXT("HongdaeLane"));
 Recording.enabled=Recording.route271||Recording.lane||Recording.exit9||(IsRunningGame()&&FParse::Param(FCommandLine::Get(),TEXT("HongdaeHotels")));
 Inspection.enabled=Recording.enabled||(IsRunningGame()&&FParse::Param(FCommandLine::Get(),TEXT("HongdaeReview")));
 if(Inspection.enabled){
  InitialTraffic=Fleet;
  ShotFolder=FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()/TEXT("SeoulPlayReview")/FGuid::NewGuid().ToString());
  IFileManager::Get().MakeDirectory(*ShotFolder,true);
  if(!Crowd.people.empty())FirstWalkerStart=Crowd.people.front().s;
  if(Recording.enabled){
   if(Recording.exit9||Recording.route271)UpdateCamera(0.f);
   else if(Recording.lane)StartLane();
   else StartHotels();
   AdvanceStreet(0.,false);
  }
 }
#endif
}
void ASeoulDriver::StartLane(){
 RestartRoute(false);
 ParkX=Car.x;ParkY=Car.y;ParkAngle=Car.heading;
 Pitch=float(FMath::RadiansToDegrees(Hongdae::LaneTour::arrive(Car)));
 FirstPerson=true;Stage=4;NoticeTime=NextUpdate=0;
 SetActorLocation(FVector(Car.x*100.,Car.y*100.,Ground(Car.x,Car.y)*100.));
 AtLane=true;Lane.start();
 UpdateCamera(0.f);
}
void ASeoulDriver::StartHotels(){
 RestartRoute(false);
 // The player waits at the final pavement position. The crossing shot only
 // moves the camera, keeping the pawn clear of the active traffic lanes.
 ParkX=Car.x;ParkY=Car.y;ParkAngle=Car.heading;
 Pitch=float(FMath::RadiansToDegrees(Hongdae::HotelTour::arrive(Car)));
 FirstPerson=true;Stage=4;NoticeTime=NextUpdate=0;
 SetActorLocation(FVector(Car.x*100.,Car.y*100.,Ground(Car.x,Car.y)*100.));
 Hotels.start();
 UpdateCamera(0.f);
}
void ASeoulDriver::StartTreeWalk(){
 RestartRoute(false);
 ParkX=Car.x;ParkY=Car.y;ParkAngle=Car.heading;
 Pitch=float(TreeStops.next(Car));
 FirstPerson=true;OnTreeWalk=true;Stage=4;
 NoticeTime=NextUpdate=0;
 SetActorLocation(FVector(Car.x*100.,Car.y*100.,Ground(Car.x,Car.y)*100.));
 UpdateCamera(0);
}
void ASeoulDriver::StartFlagship(){
 RestartRoute(false);
 ParkX=Car.x;ParkY=Car.y;ParkAngle=Car.heading;
 Flagship=Hongdae::FlagshipVisit{};
 Hongdae::FlagshipVisit::start(Car);
 Pitch=static_cast<float>(Flagship.pitch);
 FirstPerson=true;AtFlagship=true;Stage=4;
 NoticeTime=NextUpdate=0;
 SetActorLocation(FVector(Car.x*100.,Car.y*100.,Ground(Car.x,Car.y)*100.));
 if(auto* PC=Cast<APlayerController>(GetController());PC&&PC->PlayerCameraManager)
  PC->PlayerCameraManager->SetGameCameraCutThisFrame();
 UpdateCamera(0.f);
}
void ASeoulDriver::StartMall(){
 RestartRoute(false);
 ParkX=Car.x;ParkY=Car.y;ParkAngle=Car.heading;
 Pitch=static_cast<float>(MallStops.next(Car));
 FirstPerson=true;AtMall=true;Stage=4;
 NoticeTime=NextUpdate=0;
 SetActorLocation(FVector(Car.x*100.,Car.y*100.,Ground(Car.x,Car.y)*100.));
 if(auto* PC=Cast<APlayerController>(GetController());PC&&PC->PlayerCameraManager)
  PC->PlayerCameraManager->SetGameCameraCutThisFrame();
 UpdateCamera(0.f);
}
void ASeoulDriver::StartBoards(int32 ViewIndex){
  RestartRoute(false);
  ParkX=Car.x;ParkY=Car.y;ParkAngle=Car.heading;
  BoardView=FMath::Clamp(ViewIndex,0,Hongdae::StreetMedia::stopCount-1);
  const auto& Stop=Hongdae::StreetMedia::stops[BoardView];
  Car.walking=true;Car.x=Stop.x;Car.y=Stop.y;
  Car.heading=FMath::Atan2(Stop.v-Car.y,Stop.u-Car.x);
  FirstPerson=true;BoardsStart=true;Stage=4;
  Pitch=float(Stop.pitch);NoticeTime=NextUpdate=0;
  if(auto* PC=Cast<APlayerController>(GetController());PC&&PC->PlayerCameraManager)
   PC->PlayerCameraManager->SetGameCameraCutThisFrame();
  SetActorLocation(FVector(Car.x*100.,Car.y*100.,Ground(Car.x,Car.y)*100.));
  UpdateCamera(0);
  Displays=Hongdae::StreetMedia{};UpdateDisplays();
}
void ASeoulDriver::StartPalace(){
 RestartRoute(false);
 ParkX=Car.x;ParkY=Car.y;ParkAngle=Car.heading;
 Hongdae::PalaceVisit::start(Car);
 FirstPerson=true;ShopStart=true;Stage=4;
 Pitch=float(Visit.pitch(Car));Look=0;NoticeTime=NextUpdate=0;
 SetActorLocation(FVector(Car.x*100.,Car.y*100.,Ground(Car.x,Car.y)*100.));
 UpdateCamera(0);
}
void ASeoulDriver::RestartRoute(bool Courier){
 Lane.skip();Hotels.skip();LastHotelView=-1;
 ShopStart=false;AtLane=false;AtMall=false;AtFlagship=false;BoardsStart=false;OnTreeWalk=false;FirstPerson=false;WalkingLens.ready=false;
 Gait=Hongdae::Stride();Shoulder=Hongdae::FollowCamera();
 Car=Hongdae::Motion();Shot=-1;Stage=1;Look=Pitch=0;
 if(Courier){Car.x=-152.05;Car.y=278.85;Car.heading=-PI*.5;Stage=0;}
 HasPin=Frozen=Finder=MapOpen=false;
 SetPosition(Sedan,Car.x,Car.y,Car.heading);SetActorLocation(Sedan->GetComponentLocation());
 UpdateCamera(0);
}
double ASeoulDriver::Grade(double X,double Y)const{
 if(Heights.Num()!=601*501*4)return 0;
 int32 I=FMath::Clamp(FMath::RoundToInt(X*.5)+300,0,600),J=FMath::Clamp(FMath::RoundToInt(Y*.5)+250,0,500);
 float H;FMemory::Memcpy(&H,Heights.GetData()+4*(I+601*J),4);return H;
}
double ASeoulDriver::Ground(double X,double Y,double Z)const{
 FHitResult Hit;
 FCollisionQueryParams Params(SCENE_QUERY_STAT(SeoulGround),true,this);
 Z=Grade(X,Y);
 const FVector P(X*100,Y*100,Z*100);
 if(GetWorld()->LineTraceSingleByChannel(Hit,P+FVector(0,0,150),P-FVector(0,0,2400),ECC_Visibility,Params))return Hit.ImpactPoint.Z*.01;
 return Z;
}
void ASeoulDriver::SetPosition(UStaticMeshComponent* Mesh,double X,double Y,double Angle){
 const double U=FMath::Cos(Angle),V=FMath::Sin(Angle);
 const double Z=Ground(X,Y,Mesh->GetComponentLocation().Z/100.);
 const double Up=Ground(X+U*1.4,Y+V*1.4,Z)-Ground(X-U*1.4,Y-V*1.4,Z);
 const double Side=Ground(X-V,Y+U,Z)-Ground(X+V,Y-U,Z);
 Mesh->SetWorldLocationAndRotation(FVector(X*100,Y*100,Z*100+2),
  FRotator(FMath::RadiansToDegrees(FMath::Atan2(Up,2.8)),FMath::RadiansToDegrees(Angle),-FMath::RadiansToDegrees(FMath::Atan2(Side,2.))));
}
void ASeoulDriver::ToggleWalk(){
 if(Car.walking){
  if(FMath::Sqrt(FMath::Square(Car.x-ParkX)+FMath::Square(Car.y-ParkY))>3.6){Message(TEXT("Move closer to the car"));return;}
  Car.x=ParkX;Car.y=ParkY;Car.heading=ParkAngle;Car.walking=false;Finder=false;
 }else{
  if(FMath::Abs(Car.speed)>1.2){Message(TEXT("Stop to get out"));return;}
  ParkX=Car.x;ParkY=Car.y;ParkAngle=Car.heading;
  Car.x-=1.73*FMath::Sin(Car.heading);Car.y+=1.73*FMath::Cos(Car.heading);Car.walking=true;
 }
 Look=Pitch=0;Car.speed=Car.steer=0;
}
void ASeoulDriver::Message(const FString& S){Notice=S;NoticeTime=2.7f;}
void ASeoulDriver::Save(bool Restore){
 FString File=FPaths::ProjectSavedDir()/TEXT("SeoulCheckpoint.dat");
 auto Transfer=[this](FArchive& A){
  A<<Car.x<<Car.y<<Car.heading<<Car.walking<<ParkX<<ParkY<<ParkAngle<<Stage<<Shot;
 };
 if(Inspection.enabled)return;
 if(Restore){
  TArray<uint8> Bytes;
  if(!FFileHelper::LoadFileToArray(Bytes,*File)){Message(TEXT("No checkpoint yet"));return;}
  FMemoryReader Reader(Bytes);Transfer(Reader);
  Lane.skip();Hotels.skip();WalkingLens.ready=false;ShopStart=false;AtLane=false;AtMall=false;AtFlagship=false;BoardsStart=false;OnTreeWalk=false;
  if(Reader.IsError()||!FMath::IsFinite(Car.x)||!FMath::IsFinite(Car.y)||FMath::Abs(Car.x)>360||FMath::Abs(Car.y)>415||Stage<0||Stage>4||Shot< -1||Shot>2){RestartRoute(false);return;}
  Car.speed=Car.steer=Look=Pitch=0;Finder=HasPin=false;
  SetPosition(Sedan,Car.walking?ParkX:Car.x,Car.walking?ParkY:Car.y,Car.walking?ParkAngle:Car.heading);
  Gait=Hongdae::Stride();Shoulder=Hongdae::FollowCamera();
  Message(TEXT("Checkpoint restored"));
 }else{
  FBufferArchive Bytes;Transfer(Bytes);
  if(!FFileHelper::SaveArrayToFile(Bytes,*File))Message(TEXT("Could not save checkpoint"));
 }
}
FVector ASeoulDriver::Destination()const{
 const FVector2D P=HasPin?Pin:Shot>=0?Views[Shot]:Jobs[FMath::Min(Stage,3)];
 return FVector(P.X*100.,P.Y*100.,0.);
}
FString ASeoulDriver::Objective()const{
 if(NoticeTime>0)return Notice;
 if(Frozen)return TEXT("Paused   /   P");
 if(MapOpen)return TEXT("Click to mark a location     Backspace to clear     Tab to return");
 if(HasPin)return TEXT("Custom waypoint");
 if(Shot>=0){
  const TCHAR* Names[]={TEXT("Red Road cafes"),TEXT("Busking stage"),TEXT("Mural Street")};
  return FString::Printf(TEXT("%d / 3   %s    %s"),Shot+1,Names[Shot],Finder?TEXT("Space to shoot"):TEXT("Walk to marker, press F"));
 }
 if(OnTreeWalk){
  const TCHAR* Places[]={TEXT("Ginkgos at Exit 9"),TEXT("Zelkovas on Fashion Street"),TEXT("LG Palace sidewalk")};
  return FString::Printf(TEXT("%s    /    G   Next stop"),Places[TreeStops.current]);
 }
 if(AtLane){
  if(Car.y< -64.&&Car.y> -84.&&Car.x> -33.&&Car.x<19.)return TEXT("World Cup buk-ro 2-gil    /    Hongdae");
  if(Car.y>= -64.&&Car.y< -31.&&Car.x> -12.&&Car.x<1.5)return TEXT("Yanghwa-ro    /    Behind the cinema");
  return TEXT("Hongdae    /    Free roam");
 }
 if(AtFlagship)return TEXT("151 Yanghwa-ro    /    Stand Oil    /    Free roam");
 if(AtMall)return MallStops.current==0?TEXT("153 Yanghwa-ro    /    K   Mall entrance"):TEXT("Station connection    /    K   Shop window");
 if(BoardsStart){
  if(BoardView==1)return TEXT("NINE   /   152 Yanghwa-ro   /   J   Shopfronts");
  if(BoardView==2)return TEXT("152-6 Yanghwa-ro   /   J   ABC-Mart entrance");
  if(BoardView==3)return TEXT("Grand Stage   /   J   Topline Tower");
  if(BoardView==4)return TEXT("148 Yanghwa-ro   /   J   Sports store");
  if(BoardView==5)return TEXT("Brand Center   /   J   Curved corner");
  if(BoardView==6)return TEXT("Topline Tower   /   J   Across Yanghwa-ro");
  return TEXT("Exit 9   /   Yanghwa-ro   /   J   NINE");
 }
 if(ShopStart)return TEXT("156 Yanghwa-ro   /   Free roam");
 return Captions[Stage];
}
void ASeoulDriver::Repath(){
 NextUpdate=.45f;
 if(Stage>=4&&!HasPin&&Shot<0){Guidance.clear();return;}
 const FVector D=Destination()*.01;
 if(Stage==3&&Car.walking&&Shot<0&&!HasPin&&Car.x>118.&&Car.x<150.&&Car.y<1.45){
  constexpr double Corner=Hongdae::StationDelivery::turnX;
  Guidance={{Corner,Car.y},{Corner,Hongdae::StationDelivery::entryY},{D.X,D.Y}};
  return;
 }
 Guidance=(Car.walking?WalkNet:DriveNet).Route({Car.x,Car.y},{D.X,D.Y});
}
void ASeoulDriver::UpdateCamera(float Dt){
 auto* PC=Cast<APlayerController>(GetController());float X=0,Y=0;
 if(Recording.route271){
  auto View=Hongdae::StreetRecording::platform(Recording.frame);
  auto Surface=[this](double X,double Y){
   const double A=2.*std::floor(.5*X),B=2.*std::floor(.5*Y);
   const double U=.5*(X-A),V=.5*(Y-B);
   return (1.-V)*((1.-U)*Grade(A,B)+U*Grade(A+2.,B))
          +V*((1.-U)*Grade(A,B+2.)+U*Grade(A+2.,B+2.));
  };
  const int32 Index=8+Recording.frame/48;
  if(PC&&PC->PlayerCameraManager&&LastHotelView!=Index)PC->PlayerCameraManager->SetGameCameraCutThisFrame();
  LastHotelView=Index;
  const FVector Eye(View.x*100.,View.y*100.,100.*(View.z+Surface(View.x,View.y)));
  const FVector Target(View.u*100.,View.v*100.,100.*(View.w+Surface(View.u,View.v)));
  Lens->SetWorldLocationAndRotation(Eye,(Target-Eye).Rotation());
  Lens->SetFieldOfView(float(FMath::RadiansToDegrees(View.fov())));
  return;
 }
 if(Hotels.active||Lane.active||Recording.exit9){
  const auto View=Lane.active ? Hongdae::LaneTour::sample(Lane.elapsed) : Recording.exit9 ? Hongdae::StreetRecording::sidewalk(Recording.frame) : Hongdae::HotelTour::sample(Hotels.elapsed);
  const int32 Index=Lane.active ? 4+int32(Lane.elapsed*.5) : Recording.exit9 ? Recording.frame/48 : int32(Hotels.elapsed*.5);
  if(PC&&PC->PlayerCameraManager&&LastHotelView!=Index)PC->PlayerCameraManager->SetGameCameraCutThisFrame();
  LastHotelView=Index;
  if(!Recording.exit9)FollowOnFoot(0.f);
  const FVector Eye(View.x*100.,View.y*100.,View.z*100.);
  const FVector Target(View.u*100.,View.v*100.,View.w*100.);
  Lens->SetWorldLocationAndRotation(Eye,(Target-Eye).Rotation());
  Lens->SetFieldOfView(float(FMath::RadiansToDegrees(View.fov())));
  return;
 }
 if(LastHotelView>=0){
  if(PC&&PC->PlayerCameraManager&&LastHotelView!=3)PC->PlayerCameraManager->SetGameCameraCutThisFrame();
  LastHotelView=-1;
 }else if(PC&&!Inspection.enabled&&Dt>0.f)PC->GetInputMouseDelta(X,Y);
 if(Car.walking||(PC&&PC->IsInputKeyDown(EKeys::LeftMouseButton))){
  if(Car.walking){Car.lookOnFoot(X);Look=0;}
  else Look+=X*.16f;
  Pitch=FMath::Clamp(Pitch+Y*.16f,-62.f,64.f);
 }else{Look=FMath::FInterpTo(Look,0.f,Dt,5.f);Pitch=FMath::FInterpTo(Pitch,0.f,Dt,5.f);}
 if(!FirstPerson||!Car.walking||Finder)WalkingLens.ready=false;
 if(FollowOnFoot(Dt))return;
 const FRotator Aim(Pitch+(Car.walking?0:-9),FMath::RadiansToDegrees(Car.heading)+Look,0);
 FVector Point=GetActorLocation()+FVector(0,0,Car.walking?165:149);
 if(FirstPerson&&Car.walking&&!Finder)Point.Z=100.*WalkingLens.tick(Dt,GetActorLocation().Z*.01);
 FVector Eye=Point;
 if(!Car.walking){
  Eye-=Aim.Vector()*690;FHitResult Hit;
  if(GetWorld()->LineTraceSingleByChannel(Hit,Point,Eye,ECC_Visibility,FCollisionQueryParams(SCENE_QUERY_STAT(CameraBoom),true,this)))Eye=Hit.ImpactPoint+Aim.Vector()*24;
 }
 Lens->SetWorldLocationAndRotation(Eye,Aim);
 Lens->SetFieldOfView(Finder?(Shot==0?71.5f:47.f):Car.walking?78.f:72.f);
}
void ASeoulDriver::AimPhoto(){
 const FVector2D Target=Subjects[Shot]-FVector2D(Car.x,Car.y);
 Car.heading=FMath::Atan2(Target.Y,Target.X);
 Look=0;
 Pitch=FMath::RadiansToDegrees(FMath::Atan2(Shot==0?3.95:.55,Target.Size()));
}
void ASeoulDriver::Tick(float Dt){
 Super::Tick(Dt);
 if(Recording.enabled){RecordStreet(Dt);return;}
 auto* PC=Cast<APlayerController>(GetController());if(!PC)return;
 auto Press=[this,PC](FKey Key){return !Inspection.enabled&&PC->WasInputKeyJustPressed(Key);};
 auto Down=[this,PC](FKey Key){return !Inspection.enabled&&PC->IsInputKeyDown(Key);};
 NoticeTime-=Dt;
 if(Press(EKeys::C)){UGameplayStatics::OpenLevel(this,FName(TEXT("/Game/Seoul/City")));return;}
 // Preserve the exact lens and pose until Unreal has written this frame.
 if(!PhotoFile.IsEmpty()){
  PhotoAge+=Dt;
  const bool Written=!FScreenshotRequest::IsScreenshotRequested()&&IFileManager::Get().FileSize(*PhotoFile)>1024;
  if(!Written&&PhotoAge<8.f)return;
  PhotoFile.Empty();
  if(Written){
   if(++Shot==3){Shot=-1;Message(TEXT("Night frames complete"));}
   else Message(TEXT("Photo saved"));
   Finder=false;NextUpdate=0;Save(false);
  }else Message(TEXT("Photo failed. Try again."));
 }
 if(Press(EKeys::H))ClearView=!ClearView;
 if(Press(EKeys::Tab)){
  MapOpen=!MapOpen;Repath();PC->bShowMouseCursor=MapOpen;
  if(MapOpen)PC->SetInputMode(FInputModeGameAndUI());else PC->SetInputMode(FInputModeGameOnly());
 }
 if(Press(EKeys::BackSpace)){HasPin=false;Repath();}
 if(MapOpen){
  if(Press(EKeys::T))ShowPlanting=!ShowPlanting;
  float X,Y;int32 W,H;PC->GetViewportSize(W,H);
  if(Press(EKeys::LeftMouseButton)&&PC->GetMousePosition(X,Y)){
   const double S=FMath::Min(W,H)*.78/720.;
   const FVector2D Target((X-W*.5)/S,(Y-H*.5)/S+80);
   if(Target.X>-345&&Target.X<330&&Target.Y>-243&&Target.Y<400){Pin=Target;HasPin=true;Repath();if(!Guidance.empty())Pin=FVector2D(Guidance.back().x,Guidance.back().y);}
  }return;
 }
 if(Press(EKeys::P))Frozen=!Frozen;
 if(Frozen)return;
 if(Lane.active){
  if(Press(EKeys::Y)||Press(EKeys::Q)||Down(EKeys::W)||Down(EKeys::S)||Down(EKeys::A)||Down(EKeys::D)||Press(EKeys::E)||Press(EKeys::F)||Press(EKeys::V))Lane.skip();
  else Lane.advance(Dt);
  if(!Lane.active)Hongdae::LaneTour::release(WalkingLens);
 }else if(Press(EKeys::Y))StartLane();
 if(Hotels.active){
  if(Press(EKeys::U)||Press(EKeys::Q)||Down(EKeys::W)||Down(EKeys::S)||Down(EKeys::A)||Down(EKeys::D)||Press(EKeys::E)||Press(EKeys::F)||Press(EKeys::V))Hotels.skip();
  else if(!Inspection.enabled)Hotels.advance(Dt);
 }else if(Press(EKeys::U))StartHotels();
 if(Press(EKeys::R))RestartRoute(false);
 if(Press(EKeys::Q)){Shot=-1;Finder=false;HasPin=false;}
 if(Press(EKeys::M))RestartRoute(true);
 if(Press(EKeys::B))StartPalace();
 if(Press(EKeys::J))StartBoards(BoardsStart?(BoardView+1)%Hongdae::StreetMedia::stopCount:0);
 if(Press(EKeys::K))StartMall();
 if(Press(EKeys::I))StartFlagship();
 if(Press(EKeys::G))StartTreeWalk();
 if(Press(EKeys::N)){
  RestartRoute(false);
  ParkX=Car.x;ParkY=Car.y;ParkAngle=Car.heading;
  Car.walking=true;Car.x=Views[0].X;Car.y=Views[0].Y;
  Shot=0;Finder=true;NoticeTime=NextUpdate=0;
  SetActorLocation(FVector(Car.x*100.,Car.y*100.,Ground(Car.x,Car.y)*100.));
  AimPhoto();
 }
 if(Press(EKeys::L))Save(true);
 if(Press(EKeys::E))ToggleWalk();
 if(Press(EKeys::V)&&Car.walking&&!Finder){
  FirstPerson=!FirstPerson;Pitch=Look=0;
 }
 if(Press(EKeys::F)){
  NextUpdate=0;
  if(Shot<0){Shot=0;HasPin=false;}
  else if(Car.walking&&FVector::Dist2D(GetActorLocation(),Destination())<425&&!HasPin){
   Finder=!Finder;
   if(Finder)AimPhoto();
  }
  else Message(TEXT("Approach on foot to use the camera"));
 }
 if(Finder&&Press(EKeys::SpaceBar)){
  const FVector To=FVector(Subjects[Shot].X*100.,Subjects[Shot].Y*100.,GetActorLocation().Z+(Shot==0?560.:220.))-Lens->GetComponentLocation();
  if(FVector::DotProduct(To.GetSafeNormal(),Lens->GetForwardVector())>.935){
   const FString Folder=FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()/TEXT("HongdaePhotos"));
   IFileManager::Get().MakeDirectory(*Folder,true);
   PhotoFile=Folder/FString::Printf(TEXT("Hongdae_%d_%s.png"),Shot+1,*FGuid::NewGuid().ToString());
   PhotoAge=0;
   FScreenshotRequest::RequestScreenshot(PhotoFile,false,false);
   return;
  }else Message(TEXT("Center the subject"));
 }
 Hongdae::Input Keys;
 Keys.drive=Finder?0.:double(Down(EKeys::W))-double(Down(EKeys::S));
 Keys.turn=double(Down(EKeys::D))-double(Down(EKeys::A));Keys.brake=Down(EKeys::SpaceBar);Keys.run=Down(EKeys::LeftShift);
 if(Hotels.active||Lane.active)Keys=Hongdae::Input{};
 if(Inspection.enabled)InspectPlay(Dt,Keys);
 const double StartX=Car.x,StartY=Car.y;
 const double OldZ=Grade(Car.x,Car.y)*100;
 if(Keys.drive!=0||Keys.turn!=0||Car.speed!=0)Car.Step(Dt,Keys,[&](double X,double Y){
  const FVector Ahead(FMath::Cos(Car.heading),FMath::Sin(Car.heading),0);
  // Resolve every walking substep against the surface underfoot. The grade
  // height alone would put the collision sweep inside raised shop floors.
  const double BaseZ=Car.walking?Ground(Car.x,Car.y)*100.:OldZ;
  const FVector A(Car.x*100,Car.y*100,BaseZ+90);
  const FVector B(X*100,Y*100,BaseZ+90);
  const auto Params=FCollisionQueryParams(SCENE_QUERY_STAT(CarMove),true,this);
  if(Car.walking){
   const Hongdae::VehicleVolume Parked{ParkX,ParkY,0.,ParkAngle,2.32,1.,1.54};
   if(!Parked.outside(X,Y,.26)&&Parked.outside(Car.x,Car.y,.26))return false;
  }
  const float Extent=Car.walking?26.f:82.f;
  const double Long=Car.walking?.25:2.32*FMath::Abs(Ahead.X)+FMath::Abs(Ahead.Y);
  const double Wide=Car.walking?.25:2.32*FMath::Abs(Ahead.Y)+FMath::Abs(Ahead.X);
  for(const auto& Other:Fleet){
   if(FMath::Abs(Other.x-X)<Long+Other.halfLength()&&FMath::Abs(Other.y-Y)<Wide+Other.halfWidth()){
    if(FMath::Square(Other.x-X)+FMath::Square(Other.y-Y)<FMath::Square(Other.x-Car.x)+FMath::Square(Other.y-Car.y))return false;
   }
  }
  if(Hongdae::FlagshipVisit::court(X,Y)||Hongdae::MallWalk::well(X,Y)||(X>-.6&&X<11.96&&Y>-.14&&Y<4.65)||Hongdae::StationDelivery::stairwell(X,Y))return false;
  for(int j=-1;j<=1;j++){
   const FVector Shift=Car.walking?FVector::ZeroVector:Ahead*(j*141.);
   if(GetWorld()->SweepTestByChannel(A+Shift,B+Shift,FQuat::Identity,ECC_Visibility,FCollisionShape::MakeBox(FVector(Extent,Extent,51)),Params))return false;
   if(Car.walking)break;
  }
  return true;
 });
 const double Z=Ground(Car.x,Car.y,OldZ*.01);
 SetActorLocation(FVector(100*Car.x,100*Car.y,Z*100));
 if(!Car.walking)SetPosition(Sedan,Car.x,Car.y,Car.heading);
 AdvanceStreet(Dt,Keys.brake);
 const double Travel=std::hypot(Car.x-StartX,Car.y-StartY)*(Keys.drive<0.?-1.:1.);
 UpdateCourier(Dt,Travel,Keys.run);
 UpdateCamera(Dt);
 if(Inspection.enabled&&Inspection.capture==3&&Car.walking&&CourierMesh&&CourierMesh->IsVisible()&&Gait.running>.95&&Gait.amount>.95)SawCourier=true;
 NextUpdate-=Dt;if(NextUpdate<=0)Repath();
 double D=FVector::Dist2D(GetActorLocation(),Destination())*.01;
 if(HasPin){if(D<4){HasPin=false;Message(TEXT("Waypoint reached"));}return;}
 if(Shot>=0||Stage>=4)return;
 const int32 NextStage=Hongdae::StationDelivery::advanceStage(Stage,Car);
 if(NextStage!=Stage){Stage=NextStage;NextUpdate=0;Save(false);}
}
void ASeoulDriver::InitBusParts(){
 TArray<FString> Rows;
 if(!FFileHelper::LoadFileToStringArray(Rows,*(FPaths::ProjectContentDir()/TEXT("StreetData/bus.csv")))||Rows.Num()!=8){
  UE_LOG(LogTemp,Error,TEXT("Missing or incomplete route 271 configuration"));
  return;
 }
 for(int32 Index=0;Index<Fleet.Num();++Index){
  if(!Fleet[Index].bus())continue;
  for(const FString& Row:Rows){
   TArray<FString> Fields;
   if(Row.ParseIntoArray(Fields,TEXT(","))!=5){
    UE_LOG(LogTemp,Error,TEXT("Malformed bus attachment %s"),*Row);
    continue;
   }
   UStaticMesh* Mesh=FindBody(Fields[0]);
   if(!Mesh){
    UE_LOG(LogTemp,Error,TEXT("Missing vehicle mesh %s"),*Fields[0]);
    continue;
   }
   auto* Part=NewObject<UStaticMeshComponent>(this);
   Part->SetupAttachment(Movers[Index].Get());
   Part->SetMobility(EComponentMobility::Movable);
   Part->SetStaticMesh(Mesh);
   Part->SetRelativeLocation(100.*FVector(FCString::Atod(*Fields[1]),FCString::Atod(*Fields[2]),FCString::Atod(*Fields[3])));
   Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
   Part->RegisterComponent();
   BusParts.Add(Part);BusOwners.Add(Index);BusHinges.Add(FCString::Atoi(*Fields[4]));
  }
 }
}
void ASeoulDriver::MoveBusParts(){
 for(int32 K=0;K<BusParts.Num();++K){
  const Hongdae::Vehicle& V=Fleet[BusOwners[K]];
  const int32 Hinge=BusHinges[K];
  const double WheelPitch=Hinge?0.:-FMath::RadiansToDegrees(V.wheel);
  BusParts[K]->SetRelativeRotation(FRotator(WheelPitch,Hinge*V.doorAngle(),0.));
 }
}
void ASeoulDriver::AdvanceStreet(double Dt,bool Brake){
 const double Angle=Car.walking?ParkAngle:Car.heading;
 const double C=FMath::Abs(FMath::Cos(Angle)),S=FMath::Abs(FMath::Sin(Angle));
 for(int32 i=0;i<Movers.Num();i++){
  auto& V=Fleet[i];
  double Clear=V.gap(Car.walking?ParkX:Car.x,Car.walking?ParkY:Car.y,2.32*C+S,C+2.32*S);
  if(Car.walking)Clear=FMath::Min(Clear,V.gap(Car.x,Car.y,.28,.28));
  for(int32 j=0;j<Fleet.Num();j++)if(i!=j){
   const auto& T=Fleet[j];
   Clear=FMath::Min(Clear,V.gap(T.x,T.y,T.halfLength(),T.halfWidth()));
  }
  V.advance(Dt,FMath::Min(Clear,V.signalGap(Lights)));
  SetBrakes(i,V.braking);
  SetPosition(Movers[i].Get(),V.x,V.y,V.sign()<0?PI:0.);
 }
 MoveBusParts();
 SetBrakes(Movers.Num(),!Car.walking&&Brake);
 Lights.advance(Dt);UpdateSignals();
 Displays.advance(Dt);UpdateDisplays();
 AnimateWalkers(Dt);
}
bool ASeoulDriver::CheckBusFrame() const{
 // Validate the actual registered components before accepting the screenshot.
 if(BusParts.Num()!=16||BusOwners.Num()!=16||BusHinges.Num()!=16)return false;
 int32 Wheels=0,Leaves=0;
 for(int32 K=0;K<BusParts.Num();++K){
  const auto* Part=BusParts[K].Get();
  const int32 Owner=BusOwners[K],Hinge=BusHinges[K];
  if(!Part||!Part->IsRegistered()||!Part->GetStaticMesh()||!Fleet.IsValidIndex(Owner)||
     !Movers.IsValidIndex(Owner)||Part->GetAttachParent()!=Movers[Owner].Get())return false;
  const Hongdae::Vehicle& V=Fleet[Owner];
  if(!V.bus())return false;
  const FRotator Expected(Hinge?0.:-FMath::RadiansToDegrees(V.wheel),Hinge*V.doorAngle(),0.);
  if(!Part->GetRelativeTransform().GetRotation().Equals(Expected.Quaternion(),.0001))return false;
  if(V.sign()>0)continue;
  if(Hinge)++Leaves;else ++Wheels;
  if(Recording.frame==36&&(V.doorAngle()<86.99||V.velocity>.001))return false;
  if(Recording.frame>=84&&V.doorAngle()>.001)return false;
  if(Recording.frame==136&&(V.velocity<1.||V.x>=203.))return false;
 }
 return Wheels==4&&Leaves==4;
}
void ASeoulDriver::RecordStreet(double Dt){
#if !UE_BUILD_SHIPPING
 if(InspectionFinished)return;
 using Event=Hongdae::StreetRecording::Action;
 const bool Written=!PendingCapture.IsEmpty()&&!FScreenshotRequest::IsScreenshotRequested()&&
    IFileManager::Get().FileSize(*PendingCapture)>1024;
 const Event Action=Recording.tick(Dt,Written);
 if(Action==Event::Step){
  PendingCapture.Reset();
  for(int32 I=0;I<Recording.substeps();++I)AdvanceStreet(1./120.,false);
  if(Recording.lane)Lane.elapsed=double(Recording.frame)/24.;
  else if(!Recording.exit9&&!Recording.route271)Hotels.elapsed=double(Recording.frame)/24.;
  // Five steps per simulated frame. Upload only the final pose after a cut.
  for(int32 I=0;I<Pedestrians.Num();++I)PoseWalker(I,false);
  PoseWalker(INDEX_NONE,false);
  UpdateCamera(0.f);
 }else if(Action==Event::Capture){
  if(Recording.route271&&!CheckBusFrame()){
   UE_LOG(LogTemp,Error,TEXT("SEOUL_CAPTURE_FAILED route 271 transforms at frame %d"),Recording.frame);
   InspectionFinished=true;
   FPlatformMisc::RequestExit(false);
   return;
  }
  PendingCapture=ShotFolder/FString::Printf(TEXT("%s_%04d.png"),Recording.route271?TEXT("Route271"):Recording.lane?TEXT("Lane"):(Recording.exit9?TEXT("Exit9"):TEXT("Hotel")),Recording.frame);
  FScreenshotRequest::RequestScreenshot(PendingCapture,false,false);
 }else if(Action==Event::Done||Action==Event::Timeout){
  bool Complete=WardrobeLoaded&&Pedestrians.Num()==80&&GuideReader&&GuideReader->GetNumSections()==2&&
    GuideReader->GetMaterial(0)&&GuideReader->GetMaterial(1);
  for(int32 I=0;I<Pedestrians.Num();++I){
   auto* P=Pedestrians[I].Get();
   if(!P||!P->GetMaterial(0)||(StreetGear.get(I)&&(!P->GetMaterial(1)||P->GetNumSections()!=2)))Complete=false;
  }
  if(Action==Event::Done&&Fleet.Num()==20&&Complete&&SignalReady&&BusParts.Num()==16){
   if(Recording.route271){UE_LOG(LogTemp,Display,TEXT("SEOUL_ROUTE271_OK %s"),*ShotFolder);}
   else if(Recording.lane){UE_LOG(LogTemp,Display,TEXT("SEOUL_LANE_OK %s"),*ShotFolder);}
   else if(Recording.exit9){UE_LOG(LogTemp,Display,TEXT("SEOUL_EXIT9_OK %s"),*ShotFolder);}
   else{UE_LOG(LogTemp,Display,TEXT("SEOUL_HOTELS_OK %s"),*ShotFolder);}
  }else{
   UE_LOG(LogTemp,Error,TEXT("SEOUL_CAPTURE_FAILED at frame %d"),Recording.frame);
  }
  InspectionFinished=true;
  FPlatformMisc::RequestExit(false);
 }
#endif
}
void ASeoulHUD::DrawHUD(){
 Super::DrawHUD();
 const auto* P=Cast<ASeoulDriver>(GetOwningPawn());if(!P||!Canvas||(P->HideOverlay()&&!P->MapOpen&&!P->Frozen))return;
 const float W=Canvas->SizeX,H=Canvas->SizeY;
 const FLinearColor Mint(.12f,1,.78f),Slate(.006f,.013f,.029f,.84f);
 if(P->MapOpen){
  DrawRect(Slate,0,0,W,H);
  float S=FMath::Min(W,H)*.78f/720.f;
  auto X=[&](double x){return float(W*.5+x*S);};
  auto Y=[&](double y){return float(H*.5+(y-80)*S);};
  for(const FVector4& L:P->Lines)DrawLine(X(L.X),Y(L.Y),X(L.Z),Y(L.W),FLinearColor(.28,.37,.48),2);
  if(P->ShowPlanting){
   const FLinearColor Leaf(.21f,.85f,.42f),Ochre(1.f,.54f,.13f);
   for(const auto& T:P->CityTrees)DrawRect(Leaf,X(T.X)-1.7f,Y(T.Y)-1.7f,3.4f,3.4f);
   for(const auto& T:P->EstimatedTrees)DrawRect(Ochre,X(T.X)-2,Y(T.Y)-2,4,4);
   DrawText(FString::Printf(TEXT("Seoul 2026    %d trees"),P->CityTrees.Num()),Leaf,42,H-83,nullptr,1.f);
   DrawText(FString::Printf(TEXT("Estimated     %d trees"),P->EstimatedTrees.Num()),Ochre,42,H-59,nullptr,1.f);
  }
  DrawText(P->ShowPlanting?TEXT("T   Hide trees"):TEXT("T   Show trees"),FColor::White,42,H-32,nullptr,1.f);
  for(size_t J=1;J<P->Guidance.size();++J){
   const auto A=P->Guidance[J-1],B=P->Guidance[J];
   DrawLine(X(A.x),Y(A.y),X(B.x),Y(B.y),Mint,3.f);
  }
  DrawRect(Mint,X(P->Car.x)-5,Y(P->Car.y)-5,10,10);
  DrawText(TEXT("EXIT 9"),FColor::White,X(0),Y(0),nullptr,1.1);
  DrawText(TEXT("EXIT 8"),FColor::White,X(142),Y(4),nullptr,1.1);
  DrawText(TEXT("L7"),FColor::White,X(-118),Y(-59),nullptr,1.f);
  DrawText(TEXT("144"),FColor::White,X(-99),Y(16),nullptr,.94f);
  DrawLine(X(-5.88),Y(-36.91),X(-5.52),Y(-73.78),FLinearColor(1.f,.53f,.235f),3.f);
  DrawRect(FLinearColor(1.f,.53f,.235f),X(-12.1)-3,Y(-79.8)-3,6.f,6.f);
  DrawText(TEXT("Y   LANE"),FColor::White,X(-12.1)+6.f,Y(-79.8)-13.f,nullptr,.91f);
  DrawText(TEXT("156"),FColor::White,X(22),Y(18),nullptr,.94f);
  if(P->Stage<4||P->HasPin||P->Shot>=0){
   auto Goal=P->Destination()*.01;
   DrawRect(FLinearColor(1,.4,.1),X(Goal.X)-5,Y(Goal.Y)-5,10,10);
  }
 }
 DrawRect(Slate,26,25,494,79);
 DrawText(TEXT("SEOUL   /   AFTER DARK      +      HONGDAE"),Mint,44,36,nullptr,1.25f);
 DrawText(P->Objective(),FColor::White,44,67,nullptr,1.08f);
 if(P->MapOpen)return;
 const double D=FVector::Dist2D(P->GetActorLocation(),P->Destination())/100;
 if(P->Stage<4||P->HasPin||P->Shot>=0){
  FVector Delta=P->Destination()-P->GetActorLocation();
  for(const auto& Q:P->Guidance){
   const FVector To=FVector(Q.x*100,Q.y*100,0)-P->GetActorLocation();
   if(To.Size2D()>(P->Car.walking?360.:1250.)&&(D>10.||(P->Stage==3&&P->Car.walking&&!P->HasPin&&P->Shot<0&&P->Car.y<1.45))){Delta=To;break;}
  }
  const auto Rel=Delta.Rotation().Yaw-PlayerOwner->PlayerCameraManager->GetCameraRotation().Yaw;
  DrawText(FString::Printf(TEXT("%.0f m   %s"),D,FMath::Abs(FRotator::NormalizeAxis(Rel))<12?TEXT("Ahead"):FRotator::NormalizeAxis(Rel)<0?TEXT("Left"):TEXT("Right")),Mint,W-176,45,nullptr,1.37f);
 }
 // Measure both rows with the HUD font before setting the strip width.
 const FString Moves=FString::Printf(TEXT("%02d km/h     WASD  Move     E  Car     V  View     F  Photo     Tab  Map     M  Courier     R  Reset     H  HUD"),FMath::RoundToInt(FMath::Abs(P->Car.speed)*3.6));
 const FString Stops=TEXT("Y  Side street     I  Stand Oil     K  Mall     J  Lights     B  LG Palace     N  Red Road     G  Trees     U  Hotels    C  City");
 float MW=0.f,MH=0.f,SW=0.f,SH=0.f;
 GetTextSize(Moves,MW,MH,nullptr,1.f);
 GetTextSize(Stops,SW,SH,nullptr,1.f);
 const float Width=FMath::Max(1.f,FMath::Max(MW,SW));
 const float Scale=FMath::Clamp((W-78.f)/Width,.1f,1.1f);
 const float Row=FMath::Max(14.f,FMath::Max(MH,SH)*Scale+4.f);
 const float Top=H-44.f-Row*2;
 DrawRect(Slate,26.f,Top,Width*Scale+26.f,Row*2+14.f);
 DrawText(Moves,FColor::White,39.f,Top+7.f,nullptr,Scale);
 DrawText(Stops,Mint,39.f,Top+7.f+Row,nullptr,Scale);
 DrawText(TEXT("© OpenStreetMap contributors  /  ODbL     Terrain  NASA SRTM"),FColor::White,W-355,H-24,nullptr,.85f);
 if(P->Finder){DrawRect(Mint,W/2-9,H/2,18,1);DrawRect(Mint,W/2,H/2-9,1,18);}
}

void ASeoulDriver::InspectPlay(double Dt,Hongdae::Input& Keys){
#if !UE_BUILD_SHIPPING
 if(InspectionFinished)return;
 const bool Received=!PendingCapture.IsEmpty() && !FScreenshotRequest::IsScreenshotRequested() &&
                      IFileManager::Get().FileSize(*PendingCapture)>1024;
 if(HotelInspection>=0){
  Keys=Hongdae::Input{};
  ReviewWait+=Dt;
  const bool Finished=HotelInspection==4;
  if(ReviewWait>18.||!FirstPerson||!Car.walking||Hotels.active==Finished||
     FMath::Abs(Car.x+105.8)>.001||FMath::Abs(Car.y-3.75)>.001){
   UE_LOG(LogTemp,Error,TEXT("SEOUL_PLAY_FAILED hotel camera %d"),HotelInspection);
   InspectionFinished=true;FPlatformMisc::RequestExit(false);return;
  }
  if(Received){
   PendingCapture.Reset();ReviewWait=0.;
   if(Finished){
    UE_LOG(LogTemp,Display,TEXT("SEOUL_PLAY_OK %s"),*ShotFolder);
    InspectionFinished=true;FPlatformMisc::RequestExit(false);return;
   }
   ++HotelInspection;
   if(HotelInspection==4)Hotels.skip();
  }else if(PendingCapture.IsEmpty()){
   const double Mark=HotelInspection*2.+.8;
   if(!Finished)Hotels.advance(FMath::Clamp(Mark-Hotels.elapsed,0.,Dt));
   if(ReviewWait>1.55){
    if(!Finished){
     const auto Pose=Hongdae::HotelTour::sample(Mark);
     const FVector Expected(Pose.x*100.,Pose.y*100.,Pose.z*100.);
     const FVector Direction(Pose.u-Pose.x,Pose.v-Pose.y,Pose.w-Pose.z);
     if(!Lens->GetComponentLocation().Equals(Expected,1.)||
        FVector::DotProduct(Direction.GetSafeNormal(),Lens->GetForwardVector())<.99995||
        FMath::Abs(Lens->FieldOfView-FMath::RadiansToDegrees(Pose.fov()))>.05)return;
    }else if(FMath::Abs(Lens->FieldOfView-78.f)>.01f||
             FMath::Abs(Lens->GetComponentLocation().Z-GetActorLocation().Z-165.)>1.)return;
    const TCHAR* Frames[]={TEXT("HongikDrive.png"),TEXT("LotteCorner.png"),TEXT("MercureTower.png"),TEXT("MercureEntry.png"),TEXT("HotelWalk.png")};
    PendingCapture=ShotFolder/Frames[HotelInspection];
    FScreenshotRequest::RequestScreenshot(PendingCapture,false,false);
   }
  }
  return;
 }
 if(CheckingFlagship){
  Flagship.tick(Dt,Car,Keys,Received);
  Pitch=static_cast<float>(Flagship.pitch);
  if(Received)PendingCapture.Reset();
  if(Flagship.capture){
   const double DeckZ=Hongdae::FlagshipVisit::deck*100.;
   const FVector Point=GetActorLocation();
   if(!AtFlagship||!FirstPerson||!Car.walking||FMath::Abs(Point.Z-DeckZ)>2.6||
      FMath::Abs(Lens->GetComponentLocation().Z-DeckZ-165.)>3.||
      FMath::Abs(Lens->FieldOfView-78.f)>.01f||!CourierMesh||CourierMesh->IsVisible()){
    Flagship.failed=true;
   }else{
    PendingCapture=ShotFolder/(Flagship.capture==1?TEXT("FlagshipSalon.png"):TEXT("FlagshipCourt.png"));
    FScreenshotRequest::RequestScreenshot(PendingCapture,false,false);
   }
  }
  if(Flagship.failed||(Flagship.done&&(Flagship.received!=2||GetActorLocation().Z> -185.))){
   UE_LOG(LogTemp,Error,TEXT("SEOUL_PLAY_FAILED 151 visit at %.2f %.2f, part %d"),Car.x,Car.y,Flagship.part);
   InspectionFinished=true;FPlatformMisc::RequestExit(false);return;
  }
  if(Flagship.done){
   CheckingFlagship=false;CheckingMall=true;MallStops.current=-1;
   Keys=Hongdae::Input{};PendingCapture.Reset();ReviewWait=0.;
   StartMall();
  }
  return;
 }
 if(CheckingMall){
  Keys=Hongdae::Input{};
  ReviewWait+=Dt;
  const int32 StopIndex=MallStops.current;
  if(ReviewWait>18.||!AtMall||!FirstPerson||!Car.walking||StopIndex<0||StopIndex>1){
   UE_LOG(LogTemp,Error,TEXT("SEOUL_PLAY_FAILED 153 Yanghwa-ro camera %d"),StopIndex);
   InspectionFinished=true;FPlatformMisc::RequestExit(false);return;
  }
  if(Received){
   PendingCapture.Reset();ReviewWait=0.;
   if(StopIndex==0)StartMall();
   else{
    CheckingMall=false;CheckingTrees=true;TreeStops.current=-1;
    StartTreeWalk();
   }
  }else if(PendingCapture.IsEmpty()&&ReviewWait>1.6){
   const auto& Stop=Hongdae::MallWalk::stops[StopIndex];
   const FVector Point=GetActorLocation();
   const double Heading=FMath::Atan2(Stop.v-Stop.y,Stop.u-Stop.x);
   const FRotator Aim(Stop.pitch,FMath::RadiansToDegrees(Heading),0.);
   if(FMath::Abs(Point.X-Stop.x*100.)>1.||FMath::Abs(Point.Y-Stop.y*100.)>1.||
      !Lens->GetComponentLocation().Equals(Point+FVector(0.,0.,165.),1.)||
      FMath::Abs(Lens->FieldOfView-78.f)>.01f||
      FVector::DotProduct(Aim.Vector(),Lens->GetForwardVector())<.99995)return;
   PendingCapture=ShotFolder/(StopIndex?TEXT("MallLink.png"):TEXT("ShoeWindow.png"));
   FScreenshotRequest::RequestScreenshot(PendingCapture,false,false);
  }
  return;
 }
 if(CheckingTrees){
  Keys=Hongdae::Input{};
  ReviewWait+=Dt;
  if(ReviewWait>15.||!FirstPerson||!Car.walking||!OnTreeWalk||CityTrees.Num()!=417||EstimatedTrees.Num()!=18){
   UE_LOG(LogTemp,Error,TEXT("SEOUL_PLAY_FAILED tree walk %d. City %d estimated %d"),TreeStops.current,CityTrees.Num(),EstimatedTrees.Num());
   InspectionFinished=true;
   FPlatformMisc::RequestExit(false);
   return;
  }
  if(Received){
   if(TreeStops.current==2){
    CheckingTrees=false;PendingCapture.Reset();ReviewWait=0.;
    HotelInspection=0;
    StartHotels();
   }else{
    PendingCapture.Reset();ReviewWait=0.;
    StartTreeWalk();
   }
  }else if(PendingCapture.IsEmpty()&&ReviewWait>1.5){
   const TCHAR* Names[]={TEXT("Ginkgo.png"),TEXT("Zelkova.png"),TEXT("PalaceWalk.png")};
   PendingCapture=ShotFolder/Names[TreeStops.current];
   FScreenshotRequest::RequestScreenshot(PendingCapture,false,false);
  }
  return;
 }
 if(DisplayReview){
  Keys=Hongdae::Input{};
  ReviewWait+=Dt;
  if(ReviewWait>20.||!Car.walking||!FirstPerson||!BoardsStart){
   UE_LOG(LogTemp,Error,TEXT("SEOUL_PLAY_FAILED Yanghwa-ro capture %d"),DisplayReview);
   InspectionFinished=true;
   FPlatformMisc::RequestExit(false);
   return;
  }
  using Media=Hongdae::StreetMedia;
  const int32 Step=DisplayReview-1;
  if(Received){
   PendingCapture.Reset();ReviewWait=0.;
   if(DisplayReview==Media::captureCount){
    DisplayReview=0;CheckingFlagship=true;StartFlagship();
   }else{
    const int32 NextStop=Media::review[DisplayReview].stop;
    ++DisplayReview;
    if(NextStop!=BoardView)StartBoards(NextStop);
   }
  }else if(PendingCapture.IsEmpty()&&Displays.ready(Step,BoardView,CurrentSlide)){
   const auto& Stop=Media::stops[BoardView];
   const FVector Point=GetActorLocation();
   const FRotator Aim(Stop.pitch,FMath::RadiansToDegrees(FMath::Atan2(Stop.v-Stop.y,Stop.u-Stop.x)),0.);
   if(FMath::Abs(Point.X-Stop.x*100.)<1.&&FMath::Abs(Point.Y-Stop.y*100.)<1.&&
      Lens->GetComponentLocation().Equals(Point+FVector(0.,0.,165.),1.)&&
      FMath::Abs(Lens->FieldOfView-78.f)<.01f&&
      FVector::DotProduct(Aim.Vector(),Lens->GetForwardVector())>.99995){
    const FString FileName=UTF8_TO_TCHAR(Media::review[Step].file);
    PendingCapture=ShotFolder/FileName;
    FScreenshotRequest::RequestScreenshot(PendingCapture,false,false);
   }
  }
  return;
 }
 if(CheckingShop){
  Visit.input(Dt,Car,Keys,Received);
  Pitch=float(Visit.pitch(Car));
  if(Visit.capture){
   const double EyeZ=Lens->GetComponentLocation().Z*.01;
   ShopFloorSeen=FirstPerson&&Car.walking&&FMath::Abs(GetActorLocation().Z*.01-Visit.deck)<.028&&
                 FMath::Abs(EyeZ-(Visit.deck+1.65))<.04&&CourierMesh&&!CourierMesh->IsVisible();
   PendingCapture=ShotFolder/TEXT("PalaceShop.png");
   FScreenshotRequest::RequestScreenshot(PendingCapture,false,false);
  }
  if(!Visit.done&&!Visit.failed)return;
  if(Visit.done&&ShopFloorSeen&&Received&&GetActorLocation().Z<125.){
   CheckingShop=false;PendingCapture.Reset();
   Keys=Hongdae::Input{};DisplayReview=1;ReviewWait=0.;
   StartBoards();
   return;
  }else{
   UE_LOG(LogTemp,Error,TEXT("SEOUL_PLAY_FAILED shop visit at %.2f %.2f, part %d, floor %d"),Car.x,Car.y,Visit.part,int32(ShopFloorSeen));
  }
  InspectionFinished=true;
  FPlatformMisc::RequestExit(false);
  return;
 }
 if(CheckingDelivery){
  using End=Hongdae::StationDelivery::Phase;
  Arrival.input(Dt,Car,Keys,Stage,Received,[this](){ToggleWalk();});
  if(Arrival.capture){
   PendingCapture=ShotFolder/TEXT("Exit8.png");
   FScreenshotRequest::RequestScreenshot(PendingCapture,false,false);
  }
  if(Arrival.phase!=End::Done&&Arrival.phase!=End::Failed)return;
  if(Arrival.phase==End::Done&&Stage==4&&Car.walking&&CourierMesh&&CourierMesh->IsVisible()&&
     !Finder&&Shoulder.reveal>.99&&Shoulder.arm>.97&&Hongdae::StationDelivery::atDoor(Car.x,Car.y)&&Received){
   UE_LOG(LogTemp,Display,TEXT("SEOUL_DELIVERY_OK Starting shop walkthrough"));
   CheckingDelivery=false;CheckingShop=true;
   PendingCapture.Reset();
   StartPalace();
   return;
  }else{
   UE_LOG(LogTemp,Error,TEXT("SEOUL_PLAY_FAILED Exit 8 delivery at %.2f %.2f, stage %d"),Car.x,Car.y,Stage);
  }
  InspectionFinished=true;
  FPlatformMisc::RequestExit(false);
  return;
 }
 Inspection.input(Dt,Car,Keys,Received,[this](){ToggleWalk();});
 if(Inspection.phase==Hongdae::StreetInspection::Phase::RedFrame&&!Finder){
  Shot=0;Finder=true;AimPhoto();NextUpdate=0;
 }
 if(Inspection.capture){
  const TCHAR* Files[]={TEXT("Drive.png"),TEXT("Walk.png"),TEXT("Courier.png"),TEXT("RedRoad.png")};
  PendingCapture=ShotFolder/Files[Inspection.capture-1];
  FScreenshotRequest::RequestScreenshot(PendingCapture,false,false);
 }
 using Check=Hongdae::StreetInspection::Phase;
 if(Inspection.phase!=Check::Done&&Inspection.phase!=Check::Failed)return;
 const bool LampsVerified=SignalPhases[0]==7&&SignalPhases[1]==7&&SawDriverBrake&&SawTrafficBrake;
 if(!LampsVerified){
  UE_LOG(LogTemp,Error,TEXT("Hongdae lamp check failed. Phase masks %d and %d, brake lights %d and %d"),
   int32(SignalPhases[0]),int32(SignalPhases[1]),int32(SawDriverBrake),int32(SawTrafficBrake));
 }
 const bool DisplaysVerified=SlidesSeen[0]==7&&SlidesSeen[1]==7&&SlidesSeen[2]==7&&SlidesSeen[3]==7;
 if(!DisplaysVerified){
  UE_LOG(LogTemp,Error,TEXT("Hongdae display check failed. Slide masks %d %d %d %d"),int32(SlidesSeen[0]),int32(SlidesSeen[1]),int32(SlidesSeen[2]),int32(SlidesSeen[3]));
 }
 bool Valid=DisplaysVerified&&LampsVerified&&Inspection.phase==Check::Done&&SawCourier&&CourierMesh&&CourierMesh->GetNumSections()==2&&
    CourierMesh->GetMaterial(0)&&CourierMesh->GetMaterial(1)&&!CourierMesh->IsVisible()&&Car.walking&&Stage==2&&Shot==0&&Finder&&
    FVector::Dist2D(GetActorLocation(),Destination())<24.&&
    WardrobeLoaded&&NetworkEdges==698&&Lines.Num()>300&&Heights.Num()==601*501*4&&
    Body&&Sedan->GetStaticMesh()==Body&&SignalReady&&Fleet.Num()==20&&Pedestrians.Num()==80&&
    !Crowd.people.empty()&&FMath::Abs(Crowd.people.front().s-FirstWalkerStart)>1.;
 Valid=Valid&&BusParts.Num()==16;
 for(const auto& Part:BusParts)Valid=Valid&&Part&&Part->GetStaticMesh()!=nullptr&&Part->GetAttachParent()!=nullptr;
 for(const auto& M:Movers)Valid=Valid&&M&&M->GetStaticMesh()!=nullptr;
 int32 Equipped=0;
 for(int32 I=0;I<Pedestrians.Num();++I){
  auto* P=Pedestrians[I].Get();
  const bool HasGear=StreetGear.get(I)!=nullptr;
  if(HasGear)++Equipped;
  Valid=Valid&&P&&P->GetMaterial(0)&&P->GetNumSections()==(HasGear?2:1)&&(!HasGear||P->GetMaterial(1));
 }
 Valid=Valid&&Equipped==44&&GuideReader&&GuideReader->GetNumSections()==2&&
   GuideReader->GetMaterial(0)&&GuideReader->GetMaterial(1);
 FHitResult Hit;
 const auto Here=GetActorLocation();
 Valid=Valid&&GetWorld()->LineTraceSingleByChannel(Hit,Here+FVector(0,0,50),Here-FVector(0,0,50),
   ECC_Visibility,FCollisionQueryParams(SCENE_QUERY_STAT(ReviewSurface),true,this));
 if(Valid){
  // A second pass begins from the usual road spawn and runs through the
  // actual mission state transitions, including braking and leaving the car.
  Fleet=InitialTraffic;Lights=Hongdae::SignalClock{};
  PendingCapture.Reset();
  CheckingDelivery=true;
  RestartRoute(false);
  NextUpdate=0;
  UE_LOG(LogTemp,Display,TEXT("SEOUL_RED_ROAD_OK Starting station delivery"));
  return;
 }
 else {UE_LOG(LogTemp,Error,TEXT("SEOUL_PLAY_FAILED at %.2f %.2f stage %d, %d pedestrians, %d vehicles"),Car.x,Car.y,Stage,Pedestrians.Num(),Fleet.Num());}
 InspectionFinished=true;
 FPlatformMisc::RequestExit(false);
#endif
}
