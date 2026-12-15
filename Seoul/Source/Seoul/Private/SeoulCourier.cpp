#include "SeoulPlay.h"
#include "ProceduralMeshComponent.h"
#include "Materials/MaterialInterface.h"
#include "Camera/CameraComponent.h"
#include "Engine/World.h"
#include "Components/StaticMeshComponent.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "CollisionShape.h"

void ASeoulDriver::InitCourier(){
 TArray<uint8> Bytes;
 if(!FFileHelper::LoadFileToArray(Bytes,*(FPaths::ProjectContentDir()/TEXT("StreetData/courier.bin")))||
    !CourierData.load(Bytes.GetData(),Bytes.Num())){
  UE_LOG(LogTemp,Error,TEXT("Missing or invalid courier animation data"));
  return;
 }
 auto* Jacket=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Seoul/Materials/M_Local0_1.M_Local0_1"));
 auto* Pack=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Seoul/Materials/M_CourierKit.M_CourierKit"));
 if(!Pack||!Jacket){
  UE_LOG(LogTemp,Error,TEXT("Missing courier materials. Rebuild the Hongdae map in a fresh project folder."));
  return;
 }
 CourierMesh=NewObject<UProceduralMeshComponent>(this);
 CourierMesh->SetMobility(EComponentMobility::Movable);
 CourierMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
 CourierMesh->SetCanEverAffectNavigation(false);
 CourierMesh->SetCastShadow(true);
 CourierMesh->SetVisibility(false,true);
 CourierMesh->RegisterComponent();
 CourierMesh->SetMaterial(0,Jacket);
 CourierMesh->SetMaterial(1,Pack);
 CourierBasis.bind(CourierData.clips[0]);
 PoseCourier(true);
}

void ASeoulDriver::PoseCourier(bool Initial){
 const TArray<FColor> Colors;
 for(int32 Part=0;Part<2;++Part){
  const auto& Clip=CourierData.clips[Part*2];
  CourierPositions.SetNumUninitialized(Clip.count);
  CourierNormals.SetNumUninitialized(Clip.count);
  CourierData.pose(Part,Gait.phase,Gait.amount,Gait.running,
   [this](uint32 V,double X,double Y,double Z,double NX,double NY,double NZ){
    CourierPositions[V]=FVector(X*100.,Y*100.,Z*100.);
    CourierNormals[V]=FVector(NX,NY,NZ).GetSafeNormal(1.e-8,FVector::UpVector);
   });
  if(Part==0)MakeTangents(CourierBasis,CourierPositions,CourierNormals);
  else PoseTangents.Reset();
  TArray<FVector2D> UV;
  if(Initial){
   TArray<int32> Triangles;
   Triangles.Reserve(int32(Clip.triangles.size()));
   for(size_t K=0;K<Clip.triangles.size();K+=3){
    Triangles.Add(Clip.triangles[K]);Triangles.Add(Clip.triangles[K+2]);Triangles.Add(Clip.triangles[K+1]);
   }
   UV.Reserve(Clip.count);
   for(uint32 I=0;I<Clip.count;I++)UV.Emplace(Clip.uv[2*I],Clip.uv[2*I+1]);
   CourierMesh->CreateMeshSection(Part,CourierPositions,Triangles,CourierNormals,UV,Colors,PoseTangents,false);
  }else CourierMesh->UpdateMeshSection(Part,CourierPositions,CourierNormals,UV,Colors,PoseTangents);
 }
}

void ASeoulDriver::UpdateCourier(float Dt,double Distance,bool Sprint){
 if(!CourierMesh)return;
 if(!Car.walking){
  CourierMesh->SetVisibility(false,true);
  Gait=Hongdae::Stride();
  Shoulder=Hongdae::FollowCamera();
  return;
 }
 const double OldAmount=Gait.amount;
 Gait.advance(Dt,Distance,Sprint);
 if(OldAmount>0.||Gait.amount>0.||!CourierMesh->IsVisible())PoseCourier(false);
 CourierMesh->SetWorldLocationAndRotation(GetActorLocation(),FRotator(0.,FMath::RadiansToDegrees(Car.heading),0.));
}

bool ASeoulDriver::FollowOnFoot(float Dt){
 if(!CourierMesh||!Car.walking||FirstPerson||Finder){
  if(CourierMesh)CourierMesh->SetVisibility(false,true);
  Shoulder=Hongdae::FollowCamera();
  return false;
 }
 const FVector Feet=GetActorLocation();
 const bool FacingStation=std::cos(Car.heading)<-.978&&std::abs(Pitch)<3.;
 Shoulder.settle(Dt,Stage==4&&Shot<0&&!HasPin&&FacingStation&&Gait.amount<.01&&
                 Hongdae::StationDelivery::atDoor(Car.x,Car.y));
 auto Free=Hongdae::FollowCamera::desired(Car.x,Car.y,Feet.Z*.01,Car.heading,Pitch,Gait.running,Shoulder.reveal);
 const FVector Focus=Feet+FVector(0.,0.,100.*Shoulder.lift);
 const FVector End(Free.x*100.,Free.y*100.,Free.z*100.);
 FHitResult Hit;
 const FCollisionQueryParams Params(SCENE_QUERY_STAT(HongdaeShoulderCam),true,this);
 double Allowed=1.;
 if(GetWorld()->SweepSingleByChannel(Hit,Focus,End,FQuat::Identity,ECC_Visibility,FCollisionShape::MakeSphere(17.f),Params)){
  Allowed=FMath::Max(0.,double(Hit.Time)-.015);
 }
 auto CheckCar=[&](const Hongdae::VehicleVolume& CarBounds){
  Allowed=FMath::Min(Allowed,CarBounds.clearArm(Car.x,Car.y,Focus.Z*.01,Free));
 };
 CheckCar({ParkX,ParkY,Sedan->GetComponentLocation().Z*.01,ParkAngle,2.32,1.,1.54});
 for(int32 I=0;I<Movers.Num();I++){
  const auto& V=Fleet[I];
  CheckCar({V.x,V.y,Movers[I]->GetComponentLocation().Z*.01,0.,V.halfLength(),V.halfWidth(),V.bus()?3.35:1.57});
 }
 auto Eye=Shoulder.place(Dt,Free,Car.x,Car.y,Feet.Z*.01,Allowed);
 CourierMesh->SetVisibility(Shoulder.visible,true);
 const FRotator Aim(FMath::RadiansToDegrees(Eye.pitch),FMath::RadiansToDegrees(Eye.yaw),0.);
 Lens->SetWorldLocationAndRotation(FVector(Eye.x*100.,Eye.y*100.,Eye.z*100.),Aim);
 Lens->SetFieldOfView(float(Eye.fov));
 return true;
}
