#include "TideGameMode.h"
#include "TideAnimation.h"
#include "BoulevardScene.h"

#include "Animation/AnimSequence.h"
#include "Camera/CameraTypes.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/AudioComponent.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/SpotLightComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "CanvasItem.h"
#include "TextureResource.h"
#if WITH_EDITOR
#include "AssetCompilingManager.h"
#include "Physics/Experimental/PhysScene_Chaos.h"
#include "StaticMeshCompiler.h"
#endif
#include "Engine/PointLight.h"
#include "Engine/Scene.h"
#include "Engine/SkyLight.h"
#include "HAL/PlatformMisc.h"
#include "Misc/App.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/ScopeExit.h"
#include "Misc/ScopeLock.h"
#include "Engine/Canvas.h"
#include "Engine/DirectionalLight.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "ShaderPipelineCache.h"
#include "EngineUtils.h"
#include "UnrealClient.h"
#include "GameFramework/PlayerController.h"
#include "HAL/FileManager.h"
#include "InputCoreTypes.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetMaterialLibrary.h"
#include "Materials/MaterialParameterCollection.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Sound/SoundWaveProcedural.h"
#include "DriveGame.h"
#include "DriveHUD.h"
#include "Mixer.h"
#include "Presentation.h"
#include "RoadFX.h"
#include "StreetContact.h"
#include "StreetLife.h"
#include "Showcase.h"
#include "Tour.h"
#include "ProceduralMeshComponent.h"
#include "Widgets/SWindow.h"
#include "Framework/Application/SlateApplication.h"
#include <atomic>

DEFINE_LOG_CATEGORY_STATIC(LogTideline, Log, All);

namespace {
FVector Axis(td::V V) { return FVector(V.x,V.y,V.z); }
FVector Location(td::V V) { return Axis(V)*100.0; }
FTransform VehicleTransform(const td::CarPart& Part)
{
    const auto& B=Part.frame;
    FQuat Rotation(FRotationMatrix::MakeFromXY(Axis(B.front),Axis(B.right)));
    return FTransform(Rotation,Location(B.origin),FVector(Part.size));
}
td::Bytes ReadBytes(const FString& Path)
{
    TArray<uint8> Result;
    if(!FFileHelper::LoadFileToArray(Result,*Path)||Result.IsEmpty())return {};
    return td::Bytes(Result.GetData(),Result.GetData()+Result.Num());
}
FString ProfilePath() { return FPaths::ProjectSavedDir()/TEXT("SaveGames/Tideline.tds"); }
td::Bytes ReadProfile(const FString& Path)
{
    const int64 Length=IFileManager::Get().FileSize(*Path);
    return Length>0&&Length<=16384?ReadBytes(Path):td::Bytes{};
}
FLinearColor Tint(unsigned RGB)
{
    return FLinearColor::FromSRGBColor(FColor(uint8(RGB>>16),uint8(RGB>>8),uint8(RGB),uint8(RGB>>24)));
}
struct FFleetBatch {
    UInstancedStaticMeshComponent* Component=nullptr;
    TArray<FTransform> Transforms,Previous;
};

// Keep the oscillator phases and voices alive across slow frames and camera
// cuts. The audio thread owns this buffer. It never reads an actor or world.
struct FTideOutput {
    td::Mixer Mixer;
    FCriticalSection Mutex;
    TArray<int16> Buffer;
    std::atomic<uint32> AudioBlocks{0};
    void Update(td::DriveGame& Game)
    {
        FScopeLock Guard(&Mutex);
        Mixer.update(Game);
    }
    void Fill(USoundWaveProcedural* Stream,int32 Samples)
    {
        const int32 Frames=FMath::Max(1024,(Samples+1)/2);
        Buffer.SetNumUninitialized(Frames*2);
        {
            FScopeLock Guard(&Mutex);
            Mixer.render(Buffer.GetData(),Frames);
        }
        Stream->QueueAudio(reinterpret_cast<const uint8*>(Buffer.GetData()),Frames*4);
        AudioBlocks.fetch_add(1,std::memory_order_relaxed);
    }
};
}

struct FTideSession {
    td::DriveGame Sim;
    FBoulevardScene Boulevard;
    TSharedRef<FTideOutput,ESPMode::ThreadSafe> Output=MakeShared<FTideOutput,ESPMode::ThreadSafe>();
    td::Hud Graphics;
    td::RoadFX Effects;
    td::StreetLife Crowd;
    TArray<FVector> WalkPositions,WalkNormals;
    TArray<FColor> WalkColors;
    TArray<int32> WalkIndices;
    TArray<FVector> FXPositions;
    TArray<FColor> FXColors;
    TArray<int32> FXIndices;
    TArray<UAnimSequence*> Clips,NoraClips;
    TArray<UStaticMesh*> Models;
    TMap<int32,FFleetBatch> Batches;
    TMap<int32,UMaterialInstanceDynamic*> Paint;
    UMaterialParameterCollection* Waterfront=nullptr;
    AActor* EveningLights=nullptr;
    TArray<AActor*> IslandEveningLights;
    UStaticMeshComponent* Panels[td::entranceCount][2]={};
    bool Diagnostic=false;
    bool Capturing=false;
    bool Recording=false;
    bool Benchmark=false;
    bool ReportFrames=false;
    td::Tour Tour;
    td::Showcase Reel;
    TArray<uint8> AudioTrack;
    FString FrameTimes;
    double PreviousTime=0,RetrySaveAt=0;
    int32 FirstFrame=0,LastFrame=0;
    FString CaptureDir;
    int32 CaptureFrame=0,SettleFrames=12;
    UMaterialInterface* Material=nullptr;
    UMaterialInterface* Collection=nullptr;
    UMaterialInterface* Formula=nullptr;
    USoundWaveProcedural* Stream=nullptr;
    UTexture2D* Textures[3]={};
    int32 Lighting=-1,Quality=-1,ShowMouse=-1;
    bool Loaded=false,Pad=false,HadFocus=false;
    bool WarmingUp=true;
    uint32 PeakPipelines=0,LastPipelines=0;
    int32 SettledFrames=0;
    float LoadProgress=.16f;
    double LastPipelineChange=0;
    float LastX=0,LastY=0;
    td::Input Controls(APlayerController* PC,float Dt);
    bool CaptureScene();
    bool RecordFrame();
};

bool FTideSession::RecordFrame()
{
    if(FScreenshotRequest::IsScreenshotRequested())return true;
    // A short pre-roll settles exposure and streaming. Never let a long render
    // frame or a slow disk advance the simulation or the audio clock twice.
    if(CaptureFrame==0){
        for(int32 Frame=0;Frame<FirstFrame;++Frame){
            if(!Reel.advance(Sim,Output->Mixer))break;
        }
    }
    if(++CaptureFrame<=SettleFrames*3)return true;
    if(Benchmark){
        const double Now=FPlatformTime::Seconds();
        if(PreviousTime>0)FrameTimes+=FString::Printf(TEXT("%d,%hs,%.4f\n"),Reel.frames-1,Reel.name,(Now-PreviousTime)*1000.);
        PreviousTime=Now;
    }
    const bool Stop=LastFrame>0&&Reel.frames>=LastFrame;
    if(Stop||!Reel.advance(Sim,Output->Mixer)){
        if(Reel.error){
            UE_LOG(LogTideline,Error,TEXT("Recording stopped in %hs at %hs"),Reel.name,Reel.error);
        }else if(Benchmark){
            FFileHelper::SaveStringToFile(FrameTimes,*(CaptureDir/TEXT("frames.csv")),FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
        }else if(Reel.frames>FirstFrame&&FFileHelper::SaveArrayToFile(AudioTrack,*(CaptureDir/TEXT("sound.pcm")))){
            const FString Report=FString::Printf(TEXT("%d frames at %d fps"),Reel.frames-FirstFrame,td::Showcase::rate);
            FFileHelper::SaveStringToFile(Report,*(CaptureDir/TEXT("film.passed")));
        }
        FPlatformMisc::RequestExit(false);
        return false;
    }
    if(Benchmark)return true;
    AudioTrack.Append(reinterpret_cast<const uint8*>(Reel.samples.data()),int32(sizeof(Reel.samples)));
    const int32 Id=Reel.frames-FirstFrame-1;
    if(Id%td::Showcase::rate==0)UE_LOG(LogTideline,Display,TEXT("Recording %d %hs"),Id,Reel.name);
    const FString Name=FString::Printf(TEXT("f%05d.png"),Id);
    FScreenshotRequest::RequestScreenshot(CaptureDir/Name,false,false);
    return true;
}

bool FTideSession::CaptureScene()
{
    if(FScreenshotRequest::IsScreenshotRequested())return true;
    if(CaptureFrame==0){
        if(!Tour.advance(Sim)){
            if(Tour.error){
                UE_LOG(LogTideline,Error,TEXT("Failed in %hs at %hs"),Tour.name(),Tour.error);
            }else{
                const FString Report=FString::Printf(TEXT("%d camera scenes passed"),Tour.index);
                FFileHelper::SaveStringToFile(Report,*(CaptureDir/TEXT("tour.passed")));
                UE_LOG(LogTideline,Display,TEXT("%s"),*Report);
            }
            FPlatformMisc::RequestExit(false);
            return false;
        }
        UE_LOG(LogTideline,Display,TEXT("Capturing %hs"),Tour.name());
    }
    // Allow textures, auto-exposure and temporal AA to settle after a camera cut.
    if(++CaptureFrame>=(Tour.index==0?SettleFrames*3:SettleFrames)){
        const FString Name=FString::Printf(TEXT("%02d-%hs.png"),Tour.index,Tour.name());
        FScreenshotRequest::RequestScreenshot(CaptureDir/Name,false,false);
        CaptureFrame=0;
    }
    return true;
}

td::Input FTideSession::Controls(APlayerController* PC,float Dt)
{
    td::Input I;
    using A=td::Action;
    const auto Down=[PC](const FKey& Key){return PC->IsInputKeyDown(Key);};
    const auto Press=[PC](const FKey& Key){return PC->WasInputKeyJustPressed(Key);};
    const auto Bind=[&](const FKey& Key,A Which){
        if(Press(Key)){I.press(Which);Pad=Key.IsGamepadKey();}
    };
    const auto Analog=[PC](const FKey& Key){
        float Value=PC->GetInputAnalogKeyState(Key);
        return td::signum(Value)*td::sat((FMath::Abs(Value)-.14f)/.86f);
    };
    float X=Analog(EKeys::Gamepad_LeftX),Y=Analog(EKeys::Gamepad_LeftY);
    const float L=Analog(EKeys::Gamepad_LeftTriggerAxis),R=Analog(EKeys::Gamepad_RightTriggerAxis);
    const float RX=Analog(EKeys::Gamepad_RightX),RY=Analog(EKeys::Gamepad_RightY);
    if(FMath::Abs(X)+FMath::Abs(Y)+L+R+FMath::Abs(RX)+FMath::Abs(RY)>.05f)Pad=true;
    if(Sim.drivingNow()&&Sim.live())Y=R-L;
    int Forward=int(Down(EKeys::W)||Down(EKeys::Up))-int(Down(EKeys::S)||Down(EKeys::Down));
    int Steer=int(Down(EKeys::D)||Down(EKeys::Right))-int(Down(EKeys::A)||Down(EKeys::Left));
    if(Forward||Steer)Pad=false;
    I.forward=Forward?float(Forward):Y;
    I.steer=Steer?float(Steer):X;
    if(Press(EKeys::Six))I.travel=13;
    else if(Press(EKeys::Seven))I.travel=14;
    else if(Press(EKeys::Eight))I.travel=15;
    else if(Press(EKeys::Nine))I.travel=12;
    else if(Press(EKeys::Zero))I.travel=16;
    Bind(EKeys::Escape,A::Back);Bind(EKeys::P,A::Pause);Bind(EKeys::Gamepad_Special_Right,A::Pause);
    Bind(EKeys::M,A::Map);Bind(EKeys::Tab,A::Events);Bind(EKeys::Gamepad_Special_Left,A::Map);
    Bind(EKeys::F,A::Use);Bind(EKeys::E,A::Use);Bind(EKeys::Gamepad_FaceButton_Top,A::Use);
    Bind(EKeys::G,A::Garage);Bind(EKeys::J,A::Jobs);
    // F11 and Alt+Enter are already handled by UGameViewportClient.
    Bind(EKeys::F2,A::Photo);Bind(EKeys::F12,A::Snapshot);
    Bind(EKeys::Gamepad_LeftShoulder,A::Photo);
    if(Sim.live()||Sim.page==td::Page::Photo){
        PC->GetInputMouseDelta(I.dx,I.dy);
        I.dy*=-1.f;
        if(FMath::Abs(I.dx)+FMath::Abs(I.dy)>1)Pad=false;
        I.dx+=RX*Dt*1060;I.dy-=RY*Dt*760;
        I.zoom=float(Press(EKeys::MouseScrollUp))-float(Press(EKeys::MouseScrollDown));
        Bind(EKeys::SpaceBar,A::Jump);Bind(EKeys::Gamepad_FaceButton_Left,Sim.page==td::Page::Photo?A::Snapshot:A::Jump);
        Bind(EKeys::R,A::Recover);Bind(EKeys::Gamepad_DPad_Down,A::Recover);
        Bind(EKeys::H,A::Horn);Bind(EKeys::Gamepad_RightThumbstick,A::Horn);
        Bind(EKeys::V,A::Camera);Bind(EKeys::Gamepad_LeftThumbstick,A::Camera);
        Bind(EKeys::C,A::Recenter);Bind(EKeys::MiddleMouseButton,A::Recenter);
        Bind(EKeys::T,A::Flight);
        Bind(EKeys::Gamepad_RightShoulder,Sim.live()&&Sim.drivingNow()&&Sim.car().spec().canFly()?A::Flight:A::Recenter);
        if(Sim.page==td::Page::Photo){
            I.zoom+=(R-L)*Dt*11.f;
            Bind(EKeys::Gamepad_FaceButton_Right,A::Back);
            Bind(EKeys::Gamepad_FaceButton_Bottom,A::Accept);
        }
        Bind(EKeys::B,A::Wave);Bind(EKeys::L,A::Lights);
        Bind(EKeys::Gamepad_DPad_Left,Sim.drivingNow()?A::Lights:A::Wave);
        Bind(EKeys::N,A::Radio);Bind(EKeys::Gamepad_DPad_Up,A::Radio);
        Bind(EKeys::Gamepad_DPad_Right,Sim.drivingNow()?A::Next:A::Events);
        Bind(EKeys::Y,A::Time);Bind(EKeys::LeftBracket,A::Prev);Bind(EKeys::RightBracket,A::Next);
        if(!Sim.drivingNow()&&Sim.live()){
            Bind(EKeys::LeftMouseButton,A::Strike);Bind(EKeys::K,A::Strike);
            Bind(EKeys::Gamepad_RightTrigger,A::Strike);
            Bind(EKeys::X,A::Kick);Bind(EKeys::Gamepad_FaceButton_Right,A::Kick);
        }
        I.holdJump=Down(EKeys::SpaceBar)||Down(EKeys::Gamepad_FaceButton_Left);
        I.brake=I.holdJump;
        I.focus=Down(EKeys::RightMouseButton)||L>.55f;
        I.lookBack=Down(EKeys::Q)||(Sim.drivingNow()&&!Sim.flying()&&Down(EKeys::Gamepad_FaceButton_Right));
        I.descend=Down(EKeys::LeftControl)||Down(EKeys::RightControl)||(Sim.flying()&&Down(EKeys::Gamepad_FaceButton_Right));
        I.sprint=Down(EKeys::LeftShift)||Down(EKeys::RightShift)||Down(EKeys::Gamepad_FaceButton_Bottom);
    }else{
        Bind(EKeys::W,A::Up);Bind(EKeys::Up,A::Up);Bind(EKeys::Gamepad_DPad_Up,A::Up);
        Bind(EKeys::S,A::Down);Bind(EKeys::Down,A::Down);Bind(EKeys::Gamepad_DPad_Down,A::Down);
        Bind(EKeys::A,A::Left);Bind(EKeys::Left,A::Left);Bind(EKeys::Gamepad_DPad_Left,A::Left);
        Bind(EKeys::D,A::Right);Bind(EKeys::Right,A::Right);Bind(EKeys::Gamepad_DPad_Right,A::Right);
        Bind(EKeys::Enter,A::Accept);Bind(EKeys::SpaceBar,A::Accept);Bind(EKeys::Gamepad_FaceButton_Bottom,A::Accept);
        Bind(EKeys::BackSpace,A::Back);Bind(EKeys::Gamepad_FaceButton_Right,A::Back);
        Bind(EKeys::MouseScrollUp,A::Prev);Bind(EKeys::MouseScrollDown,A::Next);
        if(Sim.page==td::Page::PinPoint){
            if(Press(EKeys::LeftBracket)||Press(EKeys::Gamepad_LeftShoulder))I.zoom=-1;
            if(Press(EKeys::RightBracket)||Press(EKeys::Gamepad_RightShoulder))I.zoom=1;
        }
        Bind(EKeys::LeftMouseButton,A::Click);Bind(EKeys::RightMouseButton,A::Back);
        int32 W=0,H=0;float MX=0,MY=0;
        PC->GetViewportSize(W,H);
        if(W>0&&H>0&&PC->GetMousePosition(MX,MY)){
            I.cursorX=MX/W;I.cursorY=MY/H;
            I.mouseMoved=(LastX!=MX||LastY!=MY);LastX=MX;LastY=MY;
            if(I.mouseMoved)Pad=false;
        }
    }
    I.pad=Pad;
    return I;
}

bool UTideViewportClient::InputKey(const FInputKeyEventArgs& EventArgs)
{
    if(EventArgs.Event==IE_Pressed&&(EventArgs.Key==EKeys::Escape||EventArgs.Key==EKeys::Gamepad_Special_Right)){
        auto* World=GetWorld();
        auto* Mode=World?World->GetAuthGameMode():nullptr;
        if(Mode&&Mode->GetClass()->GetName()==TEXT("BP_IslandGameMode_C")){
            UGameplayStatics::OpenLevel(World,FName(TEXT("/Game/AlMaryah/L_AlMaryah")),true);
            return true;
        }
    }
    return Super::InputKey(EventArgs);
}

void UTideViewportClient::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    // Keep the private input test connected through level changes. The visitor
    // uses a Blueprint controller, so the driving pawn cannot report its view.
    static const bool Report=FParse::Param(FCommandLine::Get(),TEXT("TideTestWindow"));
    if(!Report)return;
    auto* World=GetWorld();
    auto* Mode=World?World->GetAuthGameMode():nullptr;
    if(!Mode||Mode->GetClass()->GetName()!=TEXT("BP_IslandGameMode_C"))return;
    const auto* PC=World->GetFirstPlayerController();
    if(!PC||!PC->PlayerCameraManager)return;
    const auto Eye=PC->PlayerCameraManager->GetCameraLocation();
    if(auto Window=GetWindow()){
        const FString Title=FString::Printf(TEXT("TIDELINE / Waterfront | %u 13 0 0 0 %.2f %.2f %.2f 0 0"),
            uint32(GFrameCounter),Eye.X*.01,Eye.Y*.01,Eye.Z*.01);
        Window->SetTitle(FText::FromString(Title));
    }
}

ATideGameMode::ATideGameMode()
{
    DefaultPawnClass=ATidePawn::StaticClass();
    HUDClass=ATideHUD::StaticClass();
}

ATidePawn::ATidePawn()
{
    PrimaryActorTick.bCanEverTick=true;
    bUseControllerRotationYaw=false;
    SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("DriveRoot")));
    Hero=CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("Abdeljalil"));
    Nora=CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("Nora"));
    for(auto* Model:{Hero.Get(),Nora.Get()}){
        Model->SetupAttachment(RootComponent);
        Model->SetAbsolute(true,true,true);
        Model->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Model->VisibilityBasedAnimTickOption=EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
        Model->SetCastShadow(true);
    }
    Nora->SetVisibility(false);
    Audio=CreateDefaultSubobject<UAudioComponent>(TEXT("Soundtrack"));
    Audio->SetupAttachment(RootComponent);
    Audio->bAutoActivate=false;
    Audio->bAllowSpatialization=false;
    Audio->bIsUISound=true;
    Headlamps=CreateDefaultSubobject<USpotLightComponent>(TEXT("Headlamps"));
    Headlamps->SetupAttachment(RootComponent);
    Headlamps->SetAbsolute(true,true,true);
    Headlamps->SetMobility(EComponentMobility::Movable);
    Headlamps->SetIntensity(54000);
    Headlamps->SetAttenuationRadius(3800);
    Headlamps->SetInnerConeAngle(17);
    Headlamps->SetOuterConeAngle(34);
    Headlamps->SetLightColor(FLinearColor(.87f,.95f,1));
    Headlamps->SetCastShadows(false);
    Headlamps->SetVisibility(false);
    PortraitLight=CreateDefaultSubobject<UPointLightComponent>(TEXT("ShowroomFill"));
    PortraitLight->SetupAttachment(RootComponent);
    PortraitLight->SetAbsolute(true,true,true);
    PortraitLight->SetMobility(EComponentMobility::Movable);
    PortraitLight->SetIntensityUnits(ELightUnits::Candelas);
    PortraitLight->SetAttenuationRadius(820);
    PortraitLight->SetLightColor(FLinearColor(1.f,.88f,.76f));
    PortraitLight->SetCastShadows(false);
    PortraitLight->SetSourceRadius(64);
    PortraitLight->SetVisibility(false);
    RoadFX=CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("TyresAndRoute"));
    RoadFX->SetupAttachment(RootComponent);
    RoadFX->SetAbsolute(true,true,true);
    RoadFX->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    RoadFX->SetCastShadow(false);
    RoadFX->SetCanEverAffectNavigation(false);
    Pedestrians=CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("Pedestrians"));
    Pedestrians->SetupAttachment(RootComponent);
    Pedestrians->SetAbsolute(true,true,true);
    Pedestrians->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Pedestrians->SetCanEverAffectNavigation(false);
    Pedestrians->SetCastShadow(true);
}

#if WITH_EDITOR
bool ATideGameMode::PrepareIslandSurvey(UWorld* World)
{
    if(!World||!World->GetPhysicsScene())return false;
    FStaticMeshCompilingManager::Get().FinishAllCompilation();
    // A Python commandlet never receives a game tick.
    World->GetPhysicsScene()->Flush();
    return true;
}
#endif

void ATidePawn::BeginPlay()
{
    Super::BeginPlay();
    State=MakeShared<FTideSession>();
    FTideSession& S=*State;
    S.Diagnostic=FParse::Param(FCommandLine::Get(),TEXT("TideSmoke"));
    S.Benchmark=FParse::Param(FCommandLine::Get(),TEXT("TideBenchmark"));
    S.Recording=S.Benchmark||FParse::Param(FCommandLine::Get(),TEXT("TideFilm"));
    S.Capturing=S.Recording||FParse::Param(FCommandLine::Get(),TEXT("TideTour"));
    S.ReportFrames=FParse::Param(FCommandLine::Get(),TEXT("TideTestWindow"));
    ON_SCOPE_EXIT
    {
        if(S.Diagnostic||(S.Capturing&&!S.Loaded))FPlatformMisc::RequestExit(false);
    };
    const FString Data=FPaths::ProjectContentDir()/TEXT("DriveData");
    const bool Temporary=S.Diagnostic||S.Capturing;
    if(!S.Sim.load(ReadBytes(Data/TEXT("Islands.td")),Temporary?td::Bytes{}:ReadProfile(ProfilePath()),
                   Temporary?td::Bytes{}:ReadProfile(ProfilePath()+TEXT(".backup")))||
       !S.Output->Mixer.load(td::Reader(ReadBytes(Data/TEXT("Sound.td"))))||
       !S.Crowd.loadFaces(td::Reader(ReadBytes(Data/TEXT("Faces.td"))))||
       !S.Sim.loadWalks(td::Reader(ReadBytes(Data/TEXT("Walks.td"))))||
       !S.Graphics.load(td::Reader(ReadBytes(Data/TEXT("Type.td"))))){
        UE_LOG(LogTideline,Error,TEXT("Invalid or missing DriveData under %s"),*Data);
        return;
    }
    if(!Temporary&&!S.Sim.recovered&&FParse::Param(FCommandLine::Get(),TEXT("TidePerformance"))&&
       !IFileManager::Get().FileExists(*ProfilePath())){
        S.Sim.profile.cfg.quality=0;
    }
    if(S.Capturing){
        S.CaptureDir=FPaths::ProjectSavedDir()/(S.Recording?TEXT("TidelineFilm"):TEXT("TidelineTour"));
        FParse::Value(FCommandLine::Get(),TEXT("TideTourPath="),S.CaptureDir);
        if(S.Recording){
            if(S.Benchmark){
                // The default interval is entirely behind the wheel. An
                // override can cover a running course or the city at night.
                S.FirstFrame=420;S.LastFrame=570;
                S.FrameTimes=TEXT("frame,scene,ms\n");
            }
            FParse::Value(FCommandLine::Get(),TEXT("TideFirst="),S.FirstFrame);
            FParse::Value(FCommandLine::Get(),TEXT("TideLast="),S.LastFrame);
            S.FirstFrame=FMath::Clamp(S.FirstFrame,0,4200);
            FApp::SetFixedDeltaTime(1.0/td::Showcase::rate);
            FApp::SetUseFixedTimeStep(true);
        }
        S.CaptureDir=FPaths::ConvertRelativePathToFull(S.CaptureDir);
        IFileManager::Get().MakeDirectory(*S.CaptureDir,true);
        FParse::Value(FCommandLine::Get(),TEXT("TideFrames="),S.SettleFrames);
        S.SettleFrames=FMath::Clamp(S.SettleFrames,3,300);
        int32 Detail=S.Sim.profile.cfg.quality;
        FParse::Value(FCommandLine::Get(),TEXT("TideQuality="),Detail);
        S.Sim.profile.cfg.quality=FMath::Clamp(Detail,0,2);
    }
    auto Retain=[this](UObject* Obj){if(Obj)Resources.Add(Obj);return Obj!=nullptr;};
    USkeletalMesh* Rig=LoadObject<USkeletalMesh>(nullptr,TEXT("/Game/AbdeljalilRealistic/Mesh/SK_AbdeljalilReal.SK_AbdeljalilReal"));
    USkeletalMesh* NoraRig=LoadObject<USkeletalMesh>(nullptr,TEXT("/Game/Nora/Mesh/SK_Nora.SK_Nora"));
    if(!Retain(Rig)||!Retain(NoraRig))return;
    Hero->SetSkeletalMesh(Rig);
    Nora->SetSkeletalMesh(NoraRig);
    for(auto* Model:{Hero.Get(),Nora.Get()}){
        Model->SetAnimInstanceClass(UTideAnimation::StaticClass());
        Model->AddTickPrerequisiteActor(this);
        if(!Cast<UTideAnimation>(Model->GetAnimInstance())){
            UE_LOG(LogTideline,Error,TEXT("Could not initialize animation for %s."),*Model->GetName());
            return;
        }
    }
    for(const TCHAR* Name:{TEXT("Idle"),TEXT("Walk_F"),TEXT("Run_F"),TEXT("Jump_Start"),TEXT("Jump_Loop"),TEXT("Jump_Land"),TEXT("Wave"),TEXT("Walk_B"),TEXT("Strafe_L"),TEXT("Strafe_R"),TEXT("Cockpit"),TEXT("Guard"),TEXT("Jab"),TEXT("Cross"),TEXT("Kick"),TEXT("Cover"),TEXT("Recoil"),TEXT("Recover")}){
        const FString Path=FString::Printf(TEXT("%s/A_AJR_%s.A_AJR_%s"),S.Clips.Num()<10?TEXT("/Game/AbdeljalilRealistic/Animation"):TEXT("/Game/Sparring"),Name,Name);
        UAnimSequence* Clip=LoadObject<UAnimSequence>(nullptr,*Path);
        if(!Retain(Clip))return;
        S.Clips.Add(Clip);
    }
    S.NoraClips.SetNumZeroed(int32(td::Motion::Count));
    for(size_t I=0;I<td::NoraDraw::clips.size();++I){
        const FString Name=UTF8_TO_TCHAR(td::NoraDraw::names[I]);
        const FString Path=FString::Printf(TEXT("/Game/Nora/Animation/A_NR_%s.A_NR_%s"),*Name,*Name);
        UAnimSequence* Clip=LoadObject<UAnimSequence>(nullptr,*Path);
        if(!Retain(Clip)||Clip->GetSkeleton()!=NoraRig->GetSkeleton())return;
        S.NoraClips[int32(td::NoraDraw::clips[I])]=Clip;
    }
    for(int32 I=0;I<td::totalMeshes;++I){
        const std::string MeshName=td::meshName(I);
        const FString Name=UTF8_TO_TCHAR(MeshName.c_str());
        const FString Root=I>=td::formulaMesh?TEXT("/Game/Formula/"):I==td::seatMesh?TEXT("/Game/Nora/"):I<td::baseMeshes?TEXT("/Game/Fleet/"):TEXT("/Game/Collection/");
        auto* Mesh=LoadObject<UStaticMesh>(nullptr,*(Root+Name+TEXT(".")+Name));
        if(!Retain(Mesh))return;
        S.Models.Add(Mesh);
    }
    S.Material=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Fleet/M_Fleet.M_Fleet"));
    S.Collection=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Collection/M_Collection.M_Collection"));
    S.Formula=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Formula/M_Formula.M_Formula"));
    if(!Retain(S.Collection)||!Retain(S.Formula))return;
    S.Textures[0]=LoadObject<UTexture2D>(nullptr,TEXT("/Game/Interface/T_Dials.T_Dials"));
    S.Textures[1]=LoadObject<UTexture2D>(nullptr,TEXT("/Game/Interface/T_Chart.T_Chart"));
    S.Textures[2]=LoadObject<UTexture2D>(nullptr,TEXT("/Game/Interface/T_Islands.T_Islands"));
    if(!Retain(S.Material))return;
    for(auto* Texture:S.Textures)if(!Retain(Texture))return;
    auto* FX=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Fleet/M_RoadFX.M_RoadFX"));
    if(!Retain(FX))return;
    RoadFX->SetMaterial(0,FX);
    RoadFX->SetWorldTransform(FTransform::Identity);
    auto* Wardrobe=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Fleet/M_Promenade.M_Promenade"));
    if(!Retain(Wardrobe))return;
    Pedestrians->SetMaterial(0,Wardrobe);
    Pedestrians->SetWorldTransform(FTransform::Identity);
    S.Stream=NewObject<USoundWaveProcedural>(this);
    Retain(S.Stream);
    S.Stream->SetSampleRate(td::Mixer::hz);
    S.Stream->NumChannels=2;
    S.Stream->Duration=INDEFINITELY_LOOPING_DURATION;
    S.Stream->bLooping=false;
    S.Stream->OnSoundWaveProceduralUnderflow.BindLambda(
        [Output=S.Output](USoundWaveProcedural* Wave,int32 Samples){Output->Fill(Wave,Samples);});
    Audio->SetSound(S.Stream);
    S.Waterfront=LoadObject<UMaterialParameterCollection>(nullptr,TEXT("/Game/IslandPlay/MPC_Waterfront.MPC_Waterfront"));
    if(!Retain(S.Waterfront))return;
    S.Sim.visitorAvailable=true;
    // Both modes load the expanded Islands level. In driving mode, use
    // our own traffic, entrance sensors and five time-of-day presets.
    int32 ReplacedCars=0,Panels=0,ReplacedShrubs=0,ReplacedPalms=0;
    int32 SceneryCount=0;
    int32 DistrictSurfaces=0;
    TSet<const UStaticMesh*> Scenery;
    for(TActorIterator<AActor> It(GetWorld());It;++It){
        if(It->ActorHasTag(TEXT("IslandEvening")))S.IslandEveningLights.Add(*It);
        if(It->ActorHasTag(TEXT("IslandLightControl"))){
            S.EveningLights=*It;
            It->DisableInput(GetWorld()->GetFirstPlayerController());
            It->SetActorTickEnabled(false);
        }
        if(It->ActorHasTag(TEXT("IslandDoor")))It->SetActorTickEnabled(false);
        TInlineComponentArray<UStaticMeshComponent*> Components;
        It->GetComponents(Components);
        for(UStaticMeshComponent* Component:Components){
            const UStaticMesh* Mesh=Component->GetStaticMesh();
            if(!Mesh)continue;
            const FString Name=Mesh->GetName();
            if(Name==TEXT("SM_AM_Oleander"))ReplacedShrubs+=FBoulevardScene::ReplacePlants(Component,false);
            if(Name==TEXT("SM_AM_DatePalm")||Name==TEXT("SM_AM_FanPalm"))
                ReplacedPalms+=FBoulevardScene::ReplacePlants(Component,true);
            if(Name.StartsWith(TEXT("SM_EI_"))&&!Name.StartsWith(TEXT("SM_EI_Props_")))++DistrictSurfaces;
            if(Name==TEXT("SM_AM_PearlSedan")||Name==TEXT("SM_AM_SlateSedan")||Name==TEXT("SM_AM_Taxi")||
               Name==TEXT("SM_AM_GraphiteSUV")||Name==TEXT("SM_AM_PearlSUV")){
                const auto* Cluster=Cast<UInstancedStaticMeshComponent>(Component);
                ReplacedCars+=Cluster?Cluster->GetInstanceCount():1;
                Component->SetHiddenInGame(true);
                Component->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            }
            if(Name.Contains(TEXT("Slider"))){
                for(size_t Door=0;Door<td::entranceCount;++Door){
                    for(int32 Side=0;Side<2;++Side){
                        const auto& Panel=S.Sim.world.entrances[Door].leaves[Side];
                        if(Name!=UTF8_TO_TCHAR(Panel.mesh.c_str()))continue;
                        Component->SetMobility(EComponentMobility::Movable);
                        S.Panels[Door][Side]=Component;
                        ++Panels;
                    }
                }
            }
            if(S.Diagnostic){
                if(Name.StartsWith(TEXT("SM_AM_"))||Name.StartsWith(TEXT("SM_EI_"))){
                    Scenery.Add(Mesh);
                    const auto* Cluster=Cast<UInstancedStaticMeshComponent>(Component);
                    SceneryCount+=Cluster?Cluster->GetInstanceCount():1;
                }
            }
        }
    }
    UE_LOG(LogTideline,Display,TEXT("Waterfront: %d panels, %d replaced cars, %d GPS stops."),
        Panels,ReplacedCars,int32(S.Sim.world.stops.size()));
    UE_LOG(LogTideline,Display,TEXT("Islands: %d surfaces, %d evening lights, %d more landmarks."),
        DistrictSurfaces,S.IslandEveningLights.Num(),td::districtCount);
    if(Panels!=2*int32(td::entranceCount)||ReplacedCars!=int32(S.Sim.world.lots.size())||!S.EveningLights||
       DistrictSurfaces!=4089||S.IslandEveningLights.Num()!=187){
        UE_LOG(LogTideline,Error,TEXT("The level and Islands gameplay data differ."));
        return;
    }
    if(!S.Boulevard.Load(this,Resources)){
        UE_LOG(LogTideline,Error,TEXT("Incomplete Al Maryah boulevard meshes or materials."));
        return;
    }
    UE_LOG(LogTideline,Display,TEXT("Al Maryah boulevard, %d sections, %d shrubs and %d palms replaced."),
        4*td::boulevard::sections,ReplacedShrubs,ReplacedPalms);
    S.Loaded=true;
    Present();
#if WITH_EDITOR
    // A first launch from source can otherwise render the default material
    // while the editor compiles the island, car paint and character shaders.
    if(!S.Diagnostic&&(S.Capturing||!GIsEditor)){
        UE_LOG(LogTideline,Display,TEXT("Waiting for editor texture and material compilation."));
        FAssetCompilingManager::Get().FinishAllCompilation();
    }
#endif
    if(S.Diagnostic){
        const int32 Bones=Hero->GetNumBones(),Lods=Rig->GetLODNum(),Morphs=Rig->GetMorphTargets().Num();
        int32 Grounded=0,TraceHits=0,ComplexHits=0;
        const int32 Starts=td::landmarkCount;
        for(int32 Place=0;Place<td::placeCount;++Place){
            if(!td::isLandmark(Place))continue;
            const auto Start=S.Sim.world.spawn(Place);
            const FVector Top=Location(Start.p)+FVector(0,0,36),Bottom=Top-FVector(0,0,180);
            FHitResult Result;
            for(int32 Complex=0;Complex<2;++Complex){
                FCollisionQueryParams Options(SCENE_QUERY_STAT(TideGround),Complex!=0,this);
                if(GetWorld()->LineTraceSingleByChannel(Result,Top,Bottom,ECC_Visibility,Options)){
                    if(Complex)++ComplexHits;else ++TraceHits;
                }
            }
            S.Sim.startRoam(Place);
            const td::V Origin=S.Sim.hero.p;
            if(td::distance2(Start.p,Origin)>36.f||S.Sim.profile.lastPlace!=Place){
                UE_LOG(LogTideline,Error,TEXT("Failed to arrive at landmark %d."),Place);
                return;
            }
            td::Input Jump;Jump.press(td::Action::Jump);Jump.holdJump=true;
            float Highest=Origin.z;
            for(int32 Frame=0;Frame<105;++Frame){
                S.Sim.tick(1.f/60.f,Jump);
                Jump.buttons=0;
                Highest=FMath::Max(Highest,S.Sim.hero.p.z);
            }
            if(Origin.z>0&&Highest>Origin.z+.8f&&S.Sim.hero.grounded&&
               FMath::Abs(S.Sim.hero.p.z-Origin.z)<.08f)++Grounded;
            else UE_LOG(LogTideline,Error,TEXT("Jump or landing failed at landmark %d."),Place);
        }
        const FString Ground=FString::Printf(TEXT("Jump and land %d/%d, simple traces %d, complex traces %d."),
            Grounded,Starts,TraceHits,ComplexHits);
        UE_LOG(LogTideline,Display,TEXT("%s"),*Ground);
        if(!Starts||Starts!=Grounded)return;
        const FString LoadedMap=FString::Printf(TEXT("Map %s, %d scenery meshes, %d placements. Hero has %d bones, %d LODs and %d morphs."),
            *GetWorld()->GetMapName(),Scenery.Num(),SceneryCount,Bones,Lods,Morphs);
        UE_LOG(LogTideline,Display,TEXT("%s"),*LoadedMap);
        if(Scenery.IsEmpty()||SceneryCount==0||Bones<=0||Lods<=0||Morphs<=0)return;
        S.Sim.startRoam();
        if(S.Sim.available<0||S.Graphics.draw(S.Sim,1280,720).vertices.empty())return;
        const auto CheckPose=[this](){
            Hero->TickAnimation(1.f/60.f,false);
            Hero->RefreshBoneTransforms();
            return CastChecked<UTideAnimation>(Hero->GetAnimInstance())->Evaluations();
        };
        const uint32 IdlePose=CheckPose();
        td::Input Step;Step.forward=1;
        for(int32 Frame=0;Frame<4;++Frame)S.Sim.tick(1.f/60.f,Step);
        Present();
        const uint32 WalkPose=CheckPose();
        if(!IdlePose||WalkPose<=IdlePose)return;
        // Verify the evaluated skeleton as well as the gameplay state. Both
        // wrists must stay raised through a side-step and its blended stop.
        const auto LowWrist=[this](){
            const FVector Left=Hero->GetBoneLocation(TEXT("hand_l"),EBoneSpaces::ComponentSpace);
            const FVector Right=Hero->GetBoneLocation(TEXT("hand_r"),EBoneSpaces::ComponentSpace);
            return FMath::Min(Left.Z,Right.Z);
        };
        const double Relaxed=LowWrist();
        td::Input Protect;Protect.focus=true;
        double LowestGuard=1000.;
        for(int32 Frame=0;Frame<42;++Frame){
            Protect.steer=Frame>=14&&Frame<28?-1.f:0.f;
            S.Sim.tick(1.f/60.f,Protect);
            if(Frame<11)continue;
            Present();
            if(CheckPose()<=WalkPose)return;
            LowestGuard=FMath::Min(LowestGuard,LowWrist());
        }
        UE_LOG(LogTideline,Display,TEXT("Wrist height %.1f cm relaxed, at least %.1f cm guarding."),Relaxed,LowestGuard);
        if(LowestGuard<Relaxed+32.||S.Sim.hero.motion!=td::Motion::Cover)return;
        if(Nora->GetNumBones()!=56||NoraRig->GetLODNum()!=3||!NoraRig->FindMorphTarget(TEXT("seatedHem")))return;
        S.Sim.setCompanion(true);
        S.Sim.menu(td::Page::PinPoint,5);
        if(S.Graphics.draw(S.Sim,1280,720).vertices.empty())return;
        td::Input Select;Select.press(td::Action::Accept);
        S.Sim.tick(.016f,Select);
        Present();
        if(!S.Sim.live()||!S.Sim.showNora()||!Nora->IsVisible()||S.Sim.available<0)return;
        auto CompanionFeet=[this](){
            Nora->TickAnimation(1.f/60.f,false);
            Nora->RefreshBoneTransforms();
            return Nora->GetBoneLocation(TEXT("foot_l"),EBoneSpaces::ComponentSpace);
        };
        const FVector Standing=CompanionFeet();
        td::Input Use;Use.press(td::Action::Use);
        S.Sim.tick(.016f,Use);
        for(int32 Frame=0;Frame<210&&S.Sim.interaction();++Frame)S.Sim.tick(1.f/60.f,{});
        if(!S.Sim.drivingNow()||!S.Sim.nora.seated)return;
        td::Input Gas;Gas.forward=1;
        for(int32 Frame=0;Frame<180;++Frame)S.Sim.tick(1.f/60.f,Gas);
        Present();
        if(CheckPose()<=WalkPose)return;
        const FVector Seated=CompanionFeet();
        UE_LOG(LogTideline,Display,TEXT("Nora passenger foot travel %.1f cm."),FVector::Dist(Standing,Seated));
        if(FVector::Dist(Standing,Seated)<12.||!Nora->GetComponentLocation().Equals(Location(td::NoraDraw::seat(S.Sim.car())),.1))return;
        S.Output->Update(S.Sim);
        S.Stream->OnSoundWaveProceduralUnderflow.Execute(S.Stream,4096);
        bool Audible=false;
        for(int16 Sample:S.Output->Buffer)Audible|=Sample!=0;
        if(S.Stream->GetAvailableAudioByteCount()<8192)return;
        if(!Audible||S.Sim.car().speed<10.f||!S.Sim.center().finite()||
           S.Models.Num()!=td::totalMeshes||S.Clips.Num()!=int32(td::Motion::Count)||S.Batches.IsEmpty()||!GetWorld()->GetMapName().Contains(TEXT("L_AlMaryah")))return;
        const FString Report=FString::Printf(TEXT("Passed in UE. %s %s Pin Point and Nora passenger passed. %d vehicle slots, %d driver animations and 5 companion animations, %d fleet meshes, active HUD and audio, %.2f m/s."),
            *LoadedMap,*Ground,int32(S.Sim.cars.size()),S.Clips.Num(),S.Models.Num(),S.Sim.car().speed);
        const FString File=FPaths::ProjectSavedDir()/TEXT("TidelineImport/smoke.passed");
        IFileManager::Get().MakeDirectory(*FPaths::GetPath(File),true);
        FFileHelper::SaveStringToFile(Report,*File,FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
        UE_LOG(LogTideline,Display,TEXT("%s"),*Report);
        return;
    }
    UE_LOG(LogTideline,Display,TEXT("Tideline ready with %d vehicle slots"),int32(S.Sim.cars.size()));
}

void ATidePawn::Present()
{
    FTideSession& S=*State;
    auto& G=S.Sim;
    // Keep the possessed pawn and the simulation together for player-location
    // queries, audio listeners and any extra components added in the editor.
    SetActorLocationAndRotation(Location(G.center()),FRotator(0,G.heading()/td::deg,0));
    auto Pose=[](USkeletalMeshComponent* Model,const td::ActorDraw& Figure,const TArray<UAnimSequence*>& Clips){
        const auto& H=Figure.pose;
        const auto& B=Figure.base;
        Model->SetWorldTransform(FTransform(FQuat(FRotationMatrix::MakeFromXY(Axis(B.front),Axis(B.right))),Location(B.origin),FVector(Figure.scale)));
        Model->SetVisibility(H.fade>.35f);
        if(H.fade<=.35f)return;
        auto* Animator=CastChecked<UTideAnimation>(Model->GetAnimInstance());
        Animator->SetSamples(Clips[int32(H.previous)],H.lastClip,
            Clips[int32(H.motion)],H.clip,td::smooth(H.blend),Clips[int32(td::Motion::Cover)],Figure.cover);
        Model->SetMorphTarget(TEXT("eyeBlinkLeft"),H.blink);
        Model->SetMorphTarget(TEXT("eyeBlinkRight"),H.blink);
    };
    const td::HeroDraw Figure(G);
    Pose(Hero,Figure,S.Clips);
    if(Nora->IsComponentTickEnabled()!=G.showNora())Nora->SetComponentTickEnabled(G.showNora());
    if(G.showNora()){
        Pose(Nora,td::NoraDraw(G),S.NoraClips);
        Nora->SetMorphTarget(TEXT("seatedHem"),G.nora.seatBlend);
    }else{
        Nora->SetVisibility(false);
    }
    if(G.profile.cfg.light!=S.Lighting||G.profile.cfg.quality!=S.Quality)
        S.Boulevard.SetLighting(td::suns[G.profile.cfg.light].night,G.profile.cfg.quality);
    if(G.profile.cfg.light!=S.Lighting) {
        S.Lighting=G.profile.cfg.light;
        const auto& Sun=td::suns[S.Lighting];
        UKismetMaterialLibrary::SetScalarParameterValue(this,S.Waterfront,TEXT("Dusk"),Sun.night);
        if(auto* Root=S.EveningLights->GetRootComponent())Root->SetVisibility(Sun.night>.15f,true);
        for(auto* Lamp:S.IslandEveningLights)
            if(auto* Root=Lamp->GetRootComponent())Root->SetVisibility(Sun.night>.15f,true);
        for(TActorIterator<ASkyLight> It(GetWorld());It;++It){
            if(auto* Sky=It->FindComponentByClass<USkyLightComponent>())Sky->SetIntensity(Sun.ambient);
        }
        for(TActorIterator<ADirectionalLight> It(GetWorld());It;++It){
            auto* Light=It->FindComponentByClass<UDirectionalLightComponent>();
            if(Light){
                It->SetActorRotation(FRotator(-Sun.pitch,Sun.yaw+180,0));
                Light->SetLightColor(FLinearColor(Sun.tint.x,Sun.tint.y,Sun.tint.z));
                Light->SetIntensity(Sun.intensity);
            }
        }
    }
    if(G.profile.cfg.quality!=S.Quality) {
        S.Quality=G.profile.cfg.quality;
        const int32 Level=S.Quality==0?0:S.Quality+1;
        for(const TCHAR* Setting:{TEXT("ShadowQuality"),TEXT("PostProcessQuality"),TEXT("ReflectionQuality"),TEXT("EffectsQuality")}){
            UKismetSystemLibrary::ExecuteConsoleCommand(this,FString::Printf(TEXT("sg.%s %d"),Setting,Level));
        }
        UKismetSystemLibrary::ExecuteConsoleCommand(this,FString::Printf(TEXT("sg.ViewDistanceQuality %d"),S.Quality+1));
        UKismetSystemLibrary::ExecuteConsoleCommand(this,FString::Printf(TEXT("sg.AntiAliasingQuality %d"),S.Quality+1));
        UKismetSystemLibrary::ExecuteConsoleCommand(this,FString::Printf(TEXT("r.ScreenPercentage %d"),S.Quality==0?75:S.Quality==1?90:100));
    }
    Headlamps->SetVisibility(G.drivingNow()&&G.car().lamps);
    if(G.drivingNow()){
        const auto& Car=G.car();
        Headlamps->SetWorldLocationAndRotation(Location(Car.local(2.33f,0,.76f)),FRotator(Car.pitch/td::deg-5,Car.yaw/td::deg,0));
    }
    const bool Title=G.page==td::Page::Title;
    const bool Showroom=G.page==td::Page::Garage||G.gridPreview();
    // The island venues use dynamic lighting without baked indirect light.
    // A soft fill keeps the walkers readable when backlit on the bridges
    // and in covered galleries. Keep it well below direct sun intensity.
    const bool Walkers=!G.drivingNow()&&G.currentPlace()>=td::districtStart&&
        td::distance2(G.hero.p,G.camera.eye)<td::sq(16.f);
    const float Street=!G.drivingNow()&&G.page==td::Page::World?td::boulevard::weight(G.hero.p):0.f;
    PortraitLight->SetVisibility(Title||Showroom||Walkers||Street>0);
    if(Title||Showroom){
        const auto ToCamera=-td::dir(G.camera.yaw);
        const td::V Subject=Title?G.hero.p:G.cars[G.available].p;
        const auto LightPos=Subject+ToCamera*(Title?2.34f:3.3f)+ToCamera.right()*(Title?1.28f:-1.52f)+td::up(Title?3.04f:3.92f);
        PortraitLight->SetWorldLocation(Location(LightPos));
        PortraitLight->SetIntensity((Title?27.f:42.f)*(1.f-td::suns[S.Lighting].night*.78f));
    }else if(Street>0){
        PortraitLight->SetWorldLocation(Location(G.hero.p+td::V(-3.65f,-1.22f,4.4f)));
        PortraitLight->SetIntensity(14.f*Street*(1.f-td::suns[S.Lighting].night*.88f));
    }else if(Walkers){
        const td::V LightPos=G.hero.p-td::dir(G.camera.yaw)*2.65f+td::up(3.95f);
        PortraitLight->SetWorldLocation(Location(LightPos));
        PortraitLight->SetIntensity(13.5f*(1.f-td::suns[S.Lighting].night*.91f));
    }
    S.Effects.gather(G);
    td::StreetContact(G,S.Effects).gather(Figure);
    const int32 Points=int32(S.Effects.triangles.size());
    if(Points){
        const bool Resize=S.FXIndices.Num()!=Points||!RoadFX->GetNumSections();
        S.FXPositions.SetNumUninitialized(Points);
        if(Resize)S.FXIndices.SetNumUninitialized(Points);
        S.FXColors.SetNumUninitialized(Points);
        for(int32 K=0;K<Points;++K){
            const auto& FX=S.Effects.triangles[K];
            S.FXPositions[K]=Location(FX.p);
            S.FXColors[K]=FLinearColor(FX.color.x,FX.color.y,FX.color.z,FX.alpha).ToFColor(false);
            if(Resize)S.FXIndices[K]=K;
        }
        if(Resize)RoadFX->CreateMeshSection(0,S.FXPositions,S.FXIndices,{},{},{},{},{},S.FXColors,{},false);
        else RoadFX->UpdateMeshSection(0,S.FXPositions,{},{},S.FXColors,{});
    } else if(RoadFX->GetNumSections())RoadFX->ClearAllMeshSections();
    S.Crowd.gather(G);
    const int32 WalkCount=int32(S.Crowd.triangles.size());
    if(WalkCount){
        const bool Resize=S.WalkIndices.Num()!=WalkCount||!Pedestrians->GetNumSections();
        S.WalkPositions.SetNumUninitialized(WalkCount);
        S.WalkNormals.SetNumUninitialized(WalkCount);
        S.WalkColors.SetNumUninitialized(WalkCount);
        if(Resize)S.WalkIndices.SetNumUninitialized(WalkCount);
        for(int32 K=0;K<WalkCount;++K){
            const auto& P=S.Crowd.triangles[K];
            S.WalkPositions[K]=Location(P.position);
            S.WalkNormals[K]=Axis(P.normal);
            S.WalkColors[K]=FLinearColor(P.color.x,P.color.y,P.color.z).ToFColor(false);
            if(Resize)S.WalkIndices[K]=K-K%3+2-K%3;
        }
        if(Resize){
            Pedestrians->CreateMeshSection(0,S.WalkPositions,S.WalkIndices,S.WalkNormals,{},{},{},{},S.WalkColors,{},false);
        }else{
            Pedestrians->UpdateMeshSection(0,S.WalkPositions,S.WalkNormals,{},S.WalkColors,{});
        }
    }else if(Pedestrians->GetNumSections())Pedestrians->ClearAllMeshSections();
    // Draw all cars from the same simulation. Group visible parts by mesh and paint.
    for(auto& Pair:S.Batches){
        Swap(Pair.Value.Previous,Pair.Value.Transforms);
        Pair.Value.Transforms.Reset();
    }
    auto AddPart=[&](const td::CarPart& Part,int32 Style,bool Local){
        const bool Formula=Part.mesh>=td::formulaMesh;
        const bool Extra=Part.mesh>=td::baseMeshes&&Part.mesh!=td::seatMesh;
        const bool Fixed=Part.mesh==16||(Part.mesh>=td::firstRim&&!Formula)||Part.mesh>=td::frontSlick;
        const int32 MaterialKey=Fixed?0:Style;
        auto& Batch=S.Batches.FindOrAdd(Part.mesh*128+MaterialKey+(Local?65536:0));
        if(!Batch.Component){
            auto& MID=S.Paint.FindOrAdd(MaterialKey+(Formula?256:Extra?128:0)+(Local?512:0));
            if(!MID){
                auto* Material=Local?(Extra?S.Boulevard.Collection:S.Boulevard.Fleet):
                    (Formula?S.Formula:Extra?S.Collection:S.Material);
                MID=UMaterialInstanceDynamic::Create(Material,this);
                Resources.Add(MID);
                MID->SetVectorParameterValue(TEXT("Paint"),Tint(td::vehicleSpec(MaterialKey&31).paint|0xff000000u));
                MID->SetScalarParameterValue(TEXT("Brake"),(MaterialKey&32)?12.f:.43f);
                MID->SetScalarParameterValue(TEXT("Lights"),(MaterialKey&64)?4.f:0.f);
            }
            auto* Mesh=NewObject<UInstancedStaticMeshComponent>(this);
            Resources.Add(Mesh);
            Mesh->SetupAttachment(RootComponent);
            Mesh->SetAbsolute(true,true,true);
            Mesh->SetMobility(EComponentMobility::Movable);
            Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            Mesh->SetCanEverAffectNavigation(false);
            Mesh->SetStaticMesh(S.Models[Part.mesh]);
            Mesh->SetMaterial(0,MID);
            if(Local&&Mesh->GetNumMaterials()>1)Mesh->SetMaterial(1,S.Boulevard.Windows);
            Mesh->SetCastShadow(true);
            Mesh->RegisterComponent();
            Batch.Component=Mesh;
        }
        Batch.Transforms.Add(VehicleTransform(Part));
    };
    for(int32 I=0;I<int32(G.cars.size());++I){
        if(!G.visible(I))continue;
        const auto& C=G.cars[I];
        const float Squared=td::distance2(C.p,G.camera.eye);
        if(Squared>td::sq(245.f+G.profile.cfg.quality*125.f)||C.p.z< -10)continue;
        const td::CarDraw Draw(C,Squared<td::sq(36.f+S.Quality*15.f),G.showNora()&&G.ride()==I);
        int32 Style=C.kind+32*int32(C.stopping)+64*int32(C.lamps);
        const bool Local=Draw.parts[0].mesh<td::formulaMesh&&td::boulevard::weight(C.p)>.04f;
        for(int32 K=0;K<Draw.count;++K)AddPart(Draw.parts[K],Style,Local);
    }
    for(size_t Door=0;Door<td::entranceCount;++Door){
        for(int32 Side=0;Side<2;++Side){
            auto* Component=S.Panels[Door][Side];
            if(!Component)continue;
            const auto& Panel=G.world.entrances[Door].leaves[Side];
            const FVector Target=Location(Panel.position(G.doors[Door].open));
            if(!Component->GetComponentLocation().Equals(Target,.01))Component->SetWorldLocation(Target);
        }
    }
    for(auto& Pair:S.Batches) {
        FFleetBatch& B=Pair.Value;
        auto* ISM=B.Component;
        const int32 N=B.Transforms.Num();
        if(N!=ISM->GetInstanceCount()){
            ISM->ClearInstances();
            if(N)ISM->AddInstances(B.Transforms,false,true,false);
        }else if(N){
            // A row of parked cars can stay on the GPU until a car moves or
            // crosses the detail threshold. Preserve the order for motion vectors.
            int32 First=0,End=N;
            if(B.Previous.Num()==N){
                while(First<End&&B.Transforms[First].Equals(B.Previous[First]))++First;
                while(First<End&&B.Transforms[End-1].Equals(B.Previous[End-1]))--End;
            }
            if(First!=End){
                ISM->BatchUpdateInstancesTransforms(First,MakeArrayView(B.Transforms).Slice(First,End-First),true,true,true);
            }
        }
    }
}

void ATidePawn::SaveProgress()
{
    if(!State||!State->Loaded||State->Diagnostic||State->Capturing)return;
    const auto Bytes=State->Sim.profile.encode();
    const FString Path=ProfilePath();
    IFileManager::Get().MakeDirectory(*FPaths::GetPath(Path),true);
    TArray<uint8> Output;
    Output.Append(Bytes.data(),int32(Bytes.size()));
    const auto Write=[&](const FString& Target){
        const FString Temp=Target+FString::Printf(TEXT(".%u.writing"),FPlatformProcess::GetCurrentProcessId());
        return FFileHelper::SaveArrayToFile(Output,*Temp)&&IFileManager::Get().Move(*Target,*Temp,true);
    };
    const bool Primary=Write(Path);
    if(Primary&&Write(Path+TEXT(".backup"))){
        State->Sim.dirty=false;
        State->RetrySaveAt=0;
    }else{
        if(State->RetrySaveAt==0){
            State->Sim.notify(Primary?"Backup could not be saved":"Progress could not be saved",5);
            UE_LOG(LogTideline,Warning,TEXT("Could not save %s"),*(Primary?Path+TEXT(".backup"):Path));
        }
        State->RetrySaveAt=FPlatformTime::Seconds()+5.;
    }
}
void ATidePawn::EndPlay(const EEndPlayReason::Type Reason)
{
    SaveProgress();
    Audio->Stop();
    State.Reset();
    Super::EndPlay(Reason);
}
void ATidePawn::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    APlayerController* PC=Cast<APlayerController>(GetController());
    if(!PC||!State||!State->Loaded||State->Diagnostic)return;
    FTideSession& S=*State;
    auto& G=S.Sim;
    // Keep drawing behind the island chart while the driver creates the
    // first shaders. Unreal can otherwise hide the road or hero until the
    // corresponding pipeline is ready, even after the map has loaded.
    if(S.WarmingUp){
        const uint32 Pending=FShaderPipelineCache::NumPrecompilesRemaining();
        const double Now=FPlatformTime::Seconds();
        if(S.LastPipelineChange==0||Pending!=S.LastPipelines){
            S.LastPipelineChange=Now;
            S.LastPipelines=Pending;
        }
        S.PeakPipelines=FMath::Max(S.PeakPipelines,Pending);
        S.SettledFrames=Pending?0:S.SettledFrames+1;
        const float Portion=S.PeakPipelines?1.f-float(Pending)/S.PeakPipelines:0.f;
        S.LoadProgress=FMath::Max(S.LoadProgress,.16f+.79f*Portion);
        if(S.SettledFrames<3&&Now-S.LastPipelineChange<180.)return;
        S.WarmingUp=false;
    }
    bool Show=!S.Capturing&&!G.live()&&G.page!=td::Page::Photo;
    if(int(Show)!=S.ShowMouse) {
        PC->SetShowMouseCursor(Show);
        if(Show){
            FInputModeGameAndUI Mode;
            Mode.SetHideCursorDuringCapture(false);
            Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
            PC->SetInputMode(Mode);
        }else{
            FInputModeGameOnly Mode;
            Mode.SetConsumeCaptureMouseDown(false);
            PC->SetInputMode(Mode);
        }
        S.ShowMouse=int(Show);
    }
    td::Input Input;
    const td::V OldEye=G.camera.eye;
    if(S.Capturing){
        if(!(S.Recording?S.RecordFrame():S.CaptureScene()))return;
    }else{
        Input=S.Controls(PC,DeltaSeconds);
        if(FSlateApplication::IsInitialized()){
            const bool Focused=FSlateApplication::Get().IsActive();
            if(S.HadFocus&&!Focused&&G.live())Input.press(td::Action::Pause);
            S.HadFocus=Focused;
        }
        G.tick(DeltaSeconds,Input);
    }
    if(G.requestVisitor){
        G.requestVisitor=false;
        if(G.dirty)SaveProgress();
        PC->SetShowMouseCursor(false);
        PC->SetInputMode(FInputModeGameOnly());
        UGameplayStatics::OpenLevel(this,FName(TEXT("/Game/AlMaryah/L_AlMaryah")),true,
            TEXT("game=/Game/IslandPlay/BP_IslandGameMode.BP_IslandGameMode_C"));
        return;
    }
    if(Input.pressed(td::Action::Snapshot)&&(G.live()||G.page==td::Page::Photo)){
        FScreenshotRequest::RequestScreenshot(false);
        G.photoNotice("Capturing photo");
    }
    if(G.dirty&&!S.Capturing&&FPlatformTime::Seconds()>=S.RetrySaveAt)SaveProgress();
    if(G.quit){UKismetSystemLibrary::QuitGame(this,PC,EQuitPreference::Quit,false);return;}
    if(G.fullscreen){PC->ConsoleCommand(TEXT("fullscreen"));G.fullscreen=false;}
    if(td::distance2(OldEye,G.camera.eye)>td::sq(15.f)&&PC->PlayerCameraManager)
        PC->PlayerCameraManager->SetGameCameraCutThisFrame();
    Present();
    if(!S.Recording)S.Output->Update(G);
    if(!S.Capturing&&!Audio->IsPlaying())Audio->Play();
    // Only the private desktop test requests this state. Input still travels
    // from the window system through Slate, the viewport and the controller.
    if(S.ReportFrames&&GetWorld()->GetGameViewport()){
        if(auto Window=GetWorld()->GetGameViewport()->GetWindow()){
            const FString Title=FString::Printf(TEXT("TIDELINE / Abu Dhabi | %u %d %d %d %.3f %d %d %d %d %u"),
                uint32(GFrameCounter),int32(G.page),int32(G.drivingNow()),int32(G.interaction()),
                G.drivingNow()?G.car().speed:G.hero.velocity.xy().length(),G.selected,G.mapPin,
                int32(G.hero.grounded),int32(G.hero.motion),S.Output->AudioBlocks.load(std::memory_order_relaxed));
            Window->SetTitle(FText::FromString(Title));
        }
    }
}
void ATidePawn::CalcCamera(float DeltaTime,FMinimalViewInfo& OutResult)
{
    if(!State||!State->Loaded) {Super::CalcCamera(DeltaTime,OutResult);return;}
    int32 W=0,H=0;
    if(auto* PC=Cast<APlayerController>(GetController()))PC->GetViewportSize(W,H);
    const float Aspect=H>0?float(W)/H:16.f/9.f;
    const auto Cam=State->Sim.view(Aspect);
    OutResult.Location=Location(Cam.eye);
    OutResult.Rotation=FRotator(Cam.pitch/td::deg,Cam.yaw/td::deg,0);
    OutResult.FOV=2.f*FMath::RadiansToDegrees(FMath::Atan(Aspect*FMath::Tan(.5f*Cam.fov*td::deg)));
    OutResult.AspectRatio=Aspect;
    OutResult.bConstrainAspectRatio=false;
    OutResult.PostProcessBlendWeight=1.f;
    auto& PP=OutResult.PostProcessSettings;
    PP.bOverride_AutoExposureBias=true;PP.AutoExposureBias=-1.45f*td::suns[State->Sim.profile.cfg.light].night;
    PP.bOverride_MotionBlurAmount=true;PP.MotionBlurAmount=0;
    PP.bOverride_BloomIntensity=true;PP.BloomIntensity=.31f;
    PP.bOverride_VignetteIntensity=true;PP.VignetteIntensity=.24f;
    const float Street=td::boulevard::weight(Cam.eye);
    if(Street>0){
        PP.AutoExposureBias-=Street*.68f*(1.f-td::suns[State->Sim.profile.cfg.light].night);
        PP.bOverride_ColorSaturation=true;
        PP.ColorSaturation=FVector4(1,1,1,1.f-.115f*Street);
        PP.bOverride_ColorContrast=true;
        PP.ColorContrast=FVector4(1,1,1,1.f+.041f*Street);
        PP.bOverride_ColorGainHighlights=true;
        PP.ColorGainHighlights=FVector4(1.f+.041f*Street,1.f+.012f*Street,1.f-.032f*Street,1.f);
        PP.BloomIntensity+=.062f*Street;
        PP.VignetteIntensity+=.071f*Street;
        const auto& G=State->Sim;
        if(G.profile.cfg.quality==2&&G.page==td::Page::World&&!G.assignment()&&!G.fight.active()&&
            !G.drivingNow()&&!G.interaction()&&!G.showNora()){
            const float Depth=td::boulevard::focusDepth(Cam,G.hero.p);
            if(Depth>0){
                PP.bOverride_DepthOfFieldFocalDistance=true;
                PP.DepthOfFieldFocalDistance=Depth*100.f;
                PP.bOverride_DepthOfFieldFstop=true;
                PP.DepthOfFieldFstop=2.65f/FMath::Max(.12f,Street);
            }
        }
    }
}

void ATidePawn::DrawInterface(UCanvas* Surface)
{
    if(!State||!State->Loaded){
        if(GEngine)GEngine->AddOnScreenDebugMessage(47391,1.f,FColor::Orange,TEXT("Tideline needs its content. Run Tools/Import.py in the editor. See Saved/Logs."));
        return;
    }
    FTideSession& S=*State;
    if(FScreenshotRequest::IsScreenshotRequested()&&!S.Capturing)return;
    const auto& UI=S.WarmingUp
        ?S.Graphics.loading(Surface->SizeX,Surface->SizeY,S.LoadProgress,"Preparing the islands")
        :S.Graphics.draw(S.Sim,Surface->SizeX,Surface->SizeY);
    for(const auto& Layer:UI.layers){
        // Canvas's blueprint triangle helper defaults to opaque. The type
        // atlas, shadows, glass panels and map edges all use straight alpha.
        const FTextureResource* Texture=S.Textures[Layer.texture]->GetResource();
        if(!Texture||Texture->IsProxy()||!Surface->Canvas)continue;
        FCanvasTriangleItem Item(FVector2D::ZeroVector,FVector2D::ZeroVector,FVector2D::ZeroVector,Texture);
        Item.BlendMode=SE_BLEND_Translucent;
        Item.TriangleList.SetNumUninitialized(Layer.count/3);
        const td::Vertex2* Vert=UI.vertices.data()+Layer.first;
        for(auto& T:Item.TriangleList){
            T.V0_Pos=FVector2D(Vert[0].x,Vert[0].y);T.V0_UV=FVector2D(Vert[0].u,Vert[0].v);T.V0_Color=Tint(Vert[0].color);
            T.V1_Pos=FVector2D(Vert[1].x,Vert[1].y);T.V1_UV=FVector2D(Vert[1].u,Vert[1].v);T.V1_Color=Tint(Vert[1].color);
            T.V2_Pos=FVector2D(Vert[2].x,Vert[2].y);T.V2_UV=FVector2D(Vert[2].u,Vert[2].v);T.V2_Color=Tint(Vert[2].color);
            Vert+=3;
        }
        Surface->DrawItem(Item);
    }
}

void ATideHUD::DrawHUD()
{
    Super::DrawHUD();
    if(Canvas&&PlayerOwner) {
        if(auto* Driver=Cast<ATidePawn>(PlayerOwner->GetPawn()))Driver->DrawInterface(Canvas);
    }
}
