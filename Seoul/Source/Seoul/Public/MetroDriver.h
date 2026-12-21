#pragma once
#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/HUD.h"
#include "MetroDriver.generated.h"
class UTextureRenderTarget2D;
class UCameraComponent;
class USoundWaveProcedural;
class UAudioComponent;
struct FMetroScene;

UCLASS()
class SEOUL_API AMetroGameMode : public AGameModeBase
{
 GENERATED_BODY()
public:
 AMetroGameMode();
};

UCLASS()
class SEOUL_API AMetroDriver : public APawn
{
 GENERATED_BODY()
public:
 AMetroDriver();
 virtual void BeginPlay() override;
 virtual void Tick(float DeltaSeconds) override;
 UPROPERTY() TArray<TObjectPtr<UTextureRenderTarget2D>> SeatScreens;
 UPROPERTY() TObjectPtr<UCameraComponent> Eye;
 UPROPERTY() TObjectPtr<UAudioComponent> StreetMix;
 UPROPERTY() TObjectPtr<USoundWaveProcedural> Sound;
 UPROPERTY() TObjectPtr<UStaticMeshComponent> CarBody;
 UPROPERTY() TObjectPtr<UStaticMesh> ParkBase;
 UPROPERTY() TArray<TObjectPtr<UMaterialInterface>> ParkLenses;
 UPROPERTY() TArray<TObjectPtr<UMaterialInstanceDynamic>> ParkPaint;
 UPROPERTY() TArray<TObjectPtr<UStaticMesh>> FleetAssets;
 UPROPERTY() TArray<TObjectPtr<UStaticMesh>> CycleAssets;
 UPROPERTY() TArray<TObjectPtr<UMaterialInstanceDynamic>> Finishes;
 UPROPERTY() TObjectPtr<UTexture2D> Atlas;
 UPROPERTY() TObjectPtr<UTexture2D> TransportBase;
 UPROPERTY() TObjectPtr<UTexture2D> BusLabels;
 UPROPERTY() TObjectPtr<UTexture2D> LetterSheet;
 UPROPERTY() TArray<TObjectPtr<UStaticMesh>> CrownMeshes;
 UPROPERTY() TObjectPtr<UMaterialInterface> Blinker;
 UPROPERTY() TArray<TObjectPtr<UMaterialInterface>> Palette;
 TSharedPtr<FMetroScene> City;
};

UCLASS()
class SEOUL_API AMetroHUD : public AHUD
{
 GENERATED_BODY()
public:
 virtual void DrawHUD() override;
};
