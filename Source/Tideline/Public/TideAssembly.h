#pragma once
#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "TideAssembly.generated.h"

class USceneComponent;

// The default actor placement path probes the mouse and hit buffer, which do
// not exist during a NullRHI import. New actors still belong to the open level.
UCLASS()
class TIDELINE_API UTideAssembly : public UBlueprintFunctionLibrary
{
    GENERATED_BODY()
public:
#if WITH_EDITOR
    UFUNCTION(BlueprintCallable, Category="Tideline|Import")
    static AActor* PlaceIslandActor(UWorld* World,TSubclassOf<AActor> ActorType,FVector Position,FRotator Orientation);

    UFUNCTION(BlueprintCallable, Category="Tideline|Import")
    static USceneComponent* AddIslandComponent(AActor* Host,TSubclassOf<USceneComponent> ComponentType);
#endif
};
