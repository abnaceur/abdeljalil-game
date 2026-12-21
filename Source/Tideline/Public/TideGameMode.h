#pragma once

#include "CoreMinimal.h"
#include "Engine/GameViewportClient.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/HUD.h"
#include "GameFramework/Pawn.h"
#include "TideGameMode.generated.h"

class UAudioComponent;
class USkeletalMeshComponent;
class USpotLightComponent;
class UPointLightComponent;
class UProceduralMeshComponent;
struct FTideSession;

// Keep the visitor mode's native Blueprint controller and its key bindings.
UCLASS()
class TIDELINE_API UTideViewportClient : public UGameViewportClient
{
    GENERATED_BODY()
public:
    virtual bool InputKey(const FInputKeyEventArgs& EventArgs) override;
    virtual void Tick(float DeltaSeconds) override;
};

UCLASS()
class TIDELINE_API ATideGameMode : public AGameModeBase
{
    GENERATED_BODY()
public:
    ATideGameMode();
#if WITH_EDITOR
    /** Publish loaded collision bodies before the offline district route survey. */
    UFUNCTION(BlueprintCallable, Category="Tideline|Tests")
    static bool PrepareIslandSurvey(UWorld* World);
#endif
};

UCLASS()
class TIDELINE_API ATidePawn : public APawn
{
    GENERATED_BODY()
public:
    ATidePawn();
    virtual void BeginPlay() override;
    virtual void Tick(float DeltaSeconds) override;
    virtual void EndPlay(const EEndPlayReason::Type Reason) override;
    virtual void CalcCamera(float DeltaTime, FMinimalViewInfo& OutResult) override;
    void DrawInterface(UCanvas* Canvas);
private:
    UPROPERTY() TObjectPtr<USkeletalMeshComponent> Hero;
    UPROPERTY() TObjectPtr<USkeletalMeshComponent> Nora;
    UPROPERTY() TObjectPtr<UAudioComponent> Audio;
    UPROPERTY() TObjectPtr<USpotLightComponent> Headlamps;
    UPROPERTY() TObjectPtr<UPointLightComponent> PortraitLight;
    UPROPERTY() TObjectPtr<UProceduralMeshComponent> RoadFX;
    UPROPERTY() TObjectPtr<UProceduralMeshComponent> Pedestrians;
    UPROPERTY() TArray<TObjectPtr<UObject>> Resources;
    TSharedPtr<FTideSession> State;
    void Present();
    void SaveProgress();
};

UCLASS()
class TIDELINE_API ATideHUD : public AHUD
{
    GENERATED_BODY()
public:
    virtual void DrawHUD() override;
};
