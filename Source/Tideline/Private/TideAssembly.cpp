#include "TideAssembly.h"

#if WITH_EDITOR
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/SplineComponent.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"

AActor* UTideAssembly::PlaceIslandActor(UWorld* World,TSubclassOf<AActor> ActorType,FVector Position,FRotator Orientation)
{
    if(!World||World->WorldType!=EWorldType::Editor||!ActorType)return nullptr;
    FActorSpawnParameters Params;
    Params.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    Params.OverrideLevel=World->GetCurrentLevel();
    Params.ObjectFlags=RF_Transactional;
    const FTransform Where(Orientation,Position);
    auto* Actor=World->SpawnActor<AActor>(ActorType,Where,Params);
    if(!Actor)return nullptr;
    if(!Actor->GetRootComponent()){
        auto* Root=NewObject<USceneComponent>(Actor,TEXT("IslandOrigin"),RF_Transactional);
        Root->SetMobility(EComponentMobility::Static);
        Root->SetWorldTransform(Where);
        Actor->SetRootComponent(Root);
        Actor->AddInstanceComponent(Root);
        Root->RegisterComponent();
    }
    Actor->MarkPackageDirty();
    return Actor;
}

USceneComponent* UTideAssembly::AddIslandComponent(AActor* Host,TSubclassOf<USceneComponent> ComponentType)
{
    if(!Host||!Host->GetWorld()||Host->GetWorld()->WorldType!=EWorldType::Editor||!Host->GetRootComponent())return nullptr;
    if(ComponentType!=UInstancedStaticMeshComponent::StaticClass()&&ComponentType!=USplineComponent::StaticClass())return nullptr;
    auto* Part=NewObject<USceneComponent>(Host,ComponentType.Get(),NAME_None,RF_Transactional);
    Host->AddInstanceComponent(Part);
    Part->SetMobility(EComponentMobility::Static);
    Part->SetupAttachment(Host->GetRootComponent());
    Part->RegisterComponent();
    Host->MarkPackageDirty();
    return Part;
}
#endif
