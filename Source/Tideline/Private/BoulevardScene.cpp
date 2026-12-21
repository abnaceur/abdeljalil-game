#include "BoulevardScene.h"

#include "Boulevard.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/Pawn.h"
#include "Materials/MaterialInterface.h"

int32 FBoulevardScene::ReplacePlants(UStaticMeshComponent* Component,bool Palm)
{
    const auto Replaced=[Palm](const FVector& P){
        const td::V Point={float(P.X*.01),float(P.Y*.01),float(P.Z*.01)};
        return Palm?td::boulevard::replacedPalm(Point):td::boulevard::replacedShrub(Point);
    };
    if(auto* Cluster=Cast<UInstancedStaticMeshComponent>(Component)){
        TArray<int32> Indices;
        for(int32 I=Cluster->GetInstanceCount()-1;I>=0;--I){
            FTransform T;
            if(Cluster->GetInstanceTransform(I,T,true)&&Replaced(T.GetLocation()))Indices.Add(I);
        }
        if(!Indices.IsEmpty()&&Cluster->RemoveInstances(Indices,true))return Indices.Num();
    }else if(Replaced(Component->GetComponentLocation())){
        Component->SetHiddenInGame(true);
        return 1;
    }
    return 0;
}

bool FBoulevardScene::Load(APawn* Owner,TArray<TObjectPtr<UObject>>& Resources)
{
    auto Material=[&](const TCHAR* Name){
        const FString Path=FString::Printf(TEXT("/Game/Boulevard/M_MB_%s.M_MB_%s"),Name,Name);
        auto* Asset=LoadObject<UMaterialInterface>(nullptr,*Path);
        if(Asset)Resources.Add(Asset);
        return Asset;
    };
    Fleet=Material(TEXT("Fleet"));
    Collection=Material(TEXT("Collection"));
    Windows=Material(TEXT("Windows"));
    if(!Fleet||!Collection||!Windows)return false;

    struct FSection { const TCHAR* Name; float Range; bool Shadow; };
    constexpr FSection Layers[]={
        {TEXT("Deck"),490.f,false},{TEXT("Arcade"),390.f,true},
        {TEXT("Garden"),240.f,true},{TEXT("Detail"),146.f,true}
    };
    auto Attach=[&](USceneComponent* Component,FVector Metres){
        Resources.Add(Component);
        Component->SetupAttachment(Owner->GetRootComponent());
        Component->SetAbsolute(true,true,true);
        Component->SetMobility(EComponentMobility::Movable);
        Component->SetCanEverAffectNavigation(false);
        Component->SetWorldLocation(Metres*100.);
    };
    for(int32 I=0;I<td::boulevard::sections;++I){
        for(const FSection& Layer:Layers){
            const FString Name=FString::Printf(TEXT("SM_MB_%s_%d"),Layer.Name,I);
            const FString Path=TEXT("/Game/Boulevard/")+Name+TEXT(".")+Name;
            auto* Mesh=LoadObject<UStaticMesh>(nullptr,*Path);
            if(!Mesh)return false;
            auto* Component=NewObject<UStaticMeshComponent>(Owner);
            Attach(Component,FVector(136.,td::boulevard::start+20.+40.*I,10.));
            Component->SetStaticMesh(Mesh);
            Component->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            Component->SetCastShadow(Layer.Shadow);
            Component->SetCullDistance(Layer.Range*100.f);
            Component->RegisterComponent();
        }
    }
    // The paving already contains soft light pools. Short range fills give
    // passing people and cars the same warm light on their vertical faces.
    auto Lamp=[&](FVector Position,float Radius){
        auto* Light=NewObject<UPointLightComponent>(Owner);
        Attach(Light,Position);
        Light->SetIntensityUnits(ELightUnits::Candelas);
        Light->SetAttenuationRadius(Radius);
        Light->SetSourceRadius(52);
        Light->SetLightColor(FLinearColor(1.f,.64f,.36f));
        Light->SetCastShadows(false);
        Light->SetVisibility(false);
        Light->RegisterComponent();
        Lamps.Add(Light);
    };
    for(float X:{129.8f,141.9f})Lamp(FVector(X,148.,16.72),755.f);
    Lamp(FVector(120.,197.,14.7),437.f);
    for(int32 I=0;I<6;++I){
        const double Y=49.38+I*32.132;
        if(I!=3){
            Lamp(FVector(142.2,Y,17.01),872.f);
            Lamp(FVector(129.8,Y,17.01),872.f);
        }
        Lamp(FVector(159.8,Y+3.,14.42),524.f);
    }
    return true;
}

void FBoulevardScene::SetLighting(float Night,int32 Quality)
{
    for(int32 I=0;I<Lamps.Num();++I){
        auto* Light=Lamps[I];
        const float Power=Light->AttenuationRadius>800?88.f:I<2?64.f:29.f;
        Light->SetIntensity(Power*Night);
        Light->SetVisibility(Night>.08f&&(I<3||Quality>0));
    }
}
