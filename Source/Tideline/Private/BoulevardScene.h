#pragma once

#include "CoreMinimal.h"

class UPointLightComponent;
class UStaticMeshComponent;
class UMaterialInterface;
class APawn;

// Transient dressing owned by the driving pawn, scoped to a single upper block.
// The shared visitor level and all of its authored placements are left on disk.
struct FBoulevardScene {
    TArray<UPointLightComponent*> Lamps;
    UMaterialInterface* Fleet=nullptr;
    UMaterialInterface* Collection=nullptr;
    UMaterialInterface* Windows=nullptr;

    static int32 ReplacePlants(UStaticMeshComponent* Component,bool Palm);
    bool Load(APawn* Owner,TArray<TObjectPtr<UObject>>& Resources);
    void SetLighting(float Night,int32 Quality);
};
