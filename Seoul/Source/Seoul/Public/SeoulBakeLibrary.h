#pragma once
#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "SeoulBakeLibrary.generated.h"

class UStaticMesh;

UCLASS()
class SEOUL_API USeoulBakeLibrary : public UBlueprintFunctionLibrary
{
 GENERATED_BODY()
public:
 UFUNCTION(BlueprintCallable, Category="Seoul")
 static UStaticMesh* BakeGroup(const FString& Folder, const FString& GroupName);
};
