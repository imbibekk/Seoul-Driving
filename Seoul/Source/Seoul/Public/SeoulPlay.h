#pragma once
#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/HUD.h"
#include "StreetMotion.h"
#include "SeoulRoute.h"
#include "StreetTraffic.h"
#include "StreetMedia.h"
#include "TreeWalk.h"
#include "MallWalk.h"
#include "LaneTour.h"
#include "FlagshipVisit.h"
#include "HotelTour.h"
#include "StreetRecording.h"
#include "FootTraffic.h"
#include "StreetWear.h"
#include "StreetInspection.h"
#include "Courier.h"
#include "StationDelivery.h"
#include "PalaceVisit.h"
#include "StreetTangents.h"
#include "ProceduralMeshComponent.h"
#include "SeoulPlay.generated.h"

class UCameraComponent;
class UPointLightComponent;
class UMaterialInterface;
class UStaticMeshComponent;
class UProceduralMeshComponent;

UCLASS()
class SEOUL_API ASeoulGameMode : public AGameModeBase
{
 GENERATED_BODY()
public:
 ASeoulGameMode();
};

UCLASS()
class SEOUL_API ASeoulDriver : public APawn
{
 GENERATED_BODY()
public:
 ASeoulDriver();
 virtual void BeginPlay() override;
 virtual void Tick(float DeltaSeconds) override;
 FString Objective() const;
 FVector Destination() const;
 Hongdae::Motion Car;
 int32 Stage=0,Shot=-1;
 bool MapOpen=false;
 bool Finder=false;
 bool FirstPerson=false;
 bool Frozen=false;
 bool ClearView=false;
 bool HideOverlay() const {return Hotels.active||Lane.active||ClearView||Inspection.enabled||!PhotoFile.IsEmpty();}
 float NoticeTime=0;
 FString Notice;
 TArray<FVector4> Lines;
 TArray<FVector2D> CityTrees,EstimatedTrees;
 bool ShowPlanting=false;
 FVector2D Pin=FVector2D::ZeroVector;
 bool HasPin=false;
 std::vector<Hongdae::Point> Guidance;
 void Repath();
private:
 UPROPERTY() TObjectPtr<UCameraComponent> Lens;
 UPROPERTY() TObjectPtr<UStaticMeshComponent> Sedan;
 UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Movers;
 UPROPERTY() TObjectPtr<UStaticMesh> Body;
 UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> BusParts;
 TArray<int32> BusOwners,BusHinges;
 void InitBusParts();
 void MoveBusParts();
 bool CheckBusFrame() const;
 TArray<Hongdae::Vehicle> Fleet;
 Hongdae::SignalClock Lights;
 Hongdae::StreetMedia Displays;
 UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Screens;
 UPROPERTY() TArray<TObjectPtr<UMaterialInterface>> Posters;
 UPROPERTY() TArray<TObjectPtr<UPointLightComponent>> DisplayLights;
 int32 PosterSlots[4]={-1,-1,-1,-1};
 int32 CurrentSlide[4]={-1,-1,-1,-1};
 uint8 SlidesSeen[4]={0,0,0,0};
 Hongdae::MallWalk MallStops;
 bool AtLane=false,AtMall=false,AtFlagship=false,CheckingFlagship=false;
 Hongdae::FlagshipVisit Flagship;
 void StartFlagship();
 bool BoardsStart=false;
 void UpdateDisplays();
 UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> SignalMeshes;
 UPROPERTY() TArray<TObjectPtr<UMaterialInterface>> Bulbs;
 int32 LightSlots[2][3]={{-1,-1,-1},{-1,-1,-1}};
 int32 LastColours[2]={-1,-1};
 void FindSignals();
 void UpdateSignals();
 bool SignalReady=false;
 uint8 SignalPhases[2]={0,0};
 bool SawDriverBrake=false,SawTrafficBrake=false;
 UPROPERTY() TArray<TObjectPtr<UPointLightComponent>> BrakeLights;
 TArray<int32> BrakeIndices;
 TArray<bool> Braking;
 UPROPERTY() TArray<TObjectPtr<UMaterialInterface>> TailMaterials;
 void SetBrakes(int32 Index,bool On);
 void AddCarLamps();
 UPROPERTY() TArray<TObjectPtr<UProceduralMeshComponent>> Pedestrians;
 UPROPERTY() TObjectPtr<UProceduralMeshComponent> GuideReader;
 double NextReadingPose=0.;
 Hongdae::FootTraffic Crowd;
 std::vector<Hongdae::StreetTangents> CrowdBasis;
 Hongdae::StreetTangents CourierBasis;
 std::vector<Hongdae::StreetTangents::Vec> TangentScratch;
 TArray<FProcMeshTangent> PoseTangents;
 void MakeTangents(const Hongdae::StreetTangents& Basis,const TArray<FVector>& Positions,const TArray<FVector>& Normals);
 Hongdae::StreetWear StreetGear;
 Hongdae::StreetInspection Inspection;
 Hongdae::StationDelivery Arrival;
 Hongdae::WalkingEye WalkingLens;
 Hongdae::PalaceVisit Visit;
 bool CheckingShop=false,ShopStart=false,ShopFloorSeen=false;
 void StartPalace();
 void StartMall();
 int32 BoardView=0;
 void StartBoards(int32 ViewIndex=0);
 Hongdae::TreeWalk TreeStops;
 bool OnTreeWalk=false;
 void StartTreeWalk();
 bool CheckingTrees=false,CheckingMall=false;
 Hongdae::HotelTour Hotels;
 int32 LastHotelView=-1,HotelInspection=-1;
 void StartHotels();
 Hongdae::LaneTour Lane;
 void StartLane();
 Hongdae::StreetRecording Recording;
 void RecordStreet(double Dt);
 void AdvanceStreet(double Dt,bool Brake);
 int32 DisplayReview=0;
 double ReviewWait=0.;
 TArray<Hongdae::Vehicle> InitialTraffic;
 bool CheckingDelivery=false;
 FString ShotFolder,PendingCapture,PhotoFile;
 float PhotoAge=0;
 bool WardrobeLoaded=false;
 int32 NetworkEdges=0;
 void InspectPlay(double Dt,Hongdae::Input& Keys);
 double FirstWalkerStart=0.;
 bool InspectionFinished=false;
 UPROPERTY() TObjectPtr<UProceduralMeshComponent> CourierMesh;
 Hongdae::CourierSet CourierData;
 Hongdae::Stride Gait;
 Hongdae::FollowCamera Shoulder;
 TArray<FVector> CourierPositions,CourierNormals;
 void InitCourier();
 void PoseCourier(bool Initial);
 void UpdateCourier(float Dt,double Distance,bool Sprint);
 bool FollowOnFoot(float Dt);
 bool SawCourier=false;
 void InitWalkers();
 void AnimateWalkers(double Dt);
 void PoseWalker(int32 Index,bool Initial);
 TArray<FVector> WalkPositions,WalkNormals;
 TArray<uint8> Heights;
 double Grade(double X,double Y) const;
 Hongdae::Roads WalkNet,DriveNet;
 float NextUpdate=0;
 double ParkX=0,ParkY=0,ParkAngle=0;
 double Ground(double X,double Y,double Z=1.) const;
 void SetPosition(UStaticMeshComponent* Mesh,double X,double Y,double Angle);
 void RestartRoute(bool Courier);
 void Save(bool Restore);
 void ToggleWalk();
 void AimPhoto();
 void UpdateCamera(float Dt);
 void Message(const FString& S);
 float Look=0,Pitch=0;
};

UCLASS()
class SEOUL_API ASeoulHUD : public AHUD
{
 GENERATED_BODY()
public:
 virtual void DrawHUD() override;
};
