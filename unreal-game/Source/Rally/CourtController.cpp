#include "CourtController.h"
#include "Court.h"
#include "CourtBall.h"
#include "CourtCameraManager.h"
#include "CourtGameMode.h"
#include "Racket.h"
#include "Stroke.h"
#include "Animation/AnimSequence.h"
#include "Animation/AnimSingleNodeInstance.h"
#include "Components/SkeletalMeshComponent.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "Engine/LocalPlayer.h"
#include "GameFramework/Character.h"
#include "GameFramework/Pawn.h"
#include "HAL/FileManager.h"
#include "InputAction.h"
#include "InputKeyEventArgs.h"
#include "InputMappingContext.h"
#include "Misc/App.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/PackageName.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "UnrealClient.h"

ACourtController::ACourtController()
{
    PlayerCameraManagerClass = ACourtCameraManager::StaticClass();
}

void ACourtController::BeginPlay()
{
    Super::BeginPlay();
    SetIgnoreLookInput(true);
    SetInputMode(FInputModeGameOnly());
    if (const auto* Mode = GetWorld()->GetAuthGameMode<ACourtGameMode>(); Mode && Mode->Ball)
    {
        Ball = Mode->Ball;
        AddTickPrerequisiteActor(Ball);
    }

    // Our keys sit above Epic's, so the swing takes the jump button. Epic's sample also switches between facing the net
    // and turning freely on a middle click, which a laptop lacks.
    const TCHAR* Facing = TEXT("/Game/Input/IA_Strafe");
    auto* Input = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(GetLocalPlayer());
    auto* Actions = Cast<UEnhancedInputComponent>(InputComponent);
    if (Input && Actions)
    {
        LaptopKeys = NewObject<UInputMappingContext>(this);
        SwingKey = NewObject<UInputAction>(this);
        LaptopKeys->MapKey(SwingKey, EKeys::SpaceBar);
        LaptopKeys->MapKey(SwingKey, EKeys::Gamepad_FaceButton_Bottom);
        Actions->BindAction(SwingKey, ETriggerEvent::Started, this, &ACourtController::Swing);
        if (FPackageName::DoesPackageExist(Facing)) LaptopKeys->MapKey(LoadObject<UInputAction>(nullptr, Facing), EKeys::F);
        Input->AddMappingContext(LaptopKeys, 1);
    }

    const TCHAR* Flags = FCommandLine::Get();
    bFilm = FParse::Param(Flags, TEXT("Film"));
    bTrace = FParse::Param(Flags, TEXT("Trace"));
    if (auto* Camera = Cast<ACourtCameraManager>(PlayerCameraManager)) Camera->bClose = FParse::Param(Flags, TEXT("Close"));

    // -Stick=seconds:forward:right[:Key+Key],... holds each stick position in turn, with any named keys down.
    FString Script;
    FParse::Value(Flags, TEXT("Stick="), Script, false);
    TArray<FString> Holds;
    Script.ParseIntoArray(Holds, TEXT(","));
    for (const FString& Hold : Holds)
    {
        TArray<FString> Parts, Names;
        if (Hold.ParseIntoArray(Parts, TEXT(":")) < 3) continue;
        Duration += FCString::Atod(*Parts[0]);
        FStickHold& Added = Stick.Add_GetRef({Duration, FCString::Atof(*Parts[1]), FCString::Atof(*Parts[2])});
        if (Parts.IsValidIndex(3)) Parts[3].ParseIntoArray(Names, TEXT("+"));
        for (const FString& Name : Names) Added.Held.Add(FKey(*Name));
    }
    FParse::Value(Flags, TEXT("FilmSeconds="), Duration);

    Folder = FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir() / TEXT("Film"));
    if (!bFilm) return;
    IFileManager::Get().MakeDirectory(*(Folder / TEXT("Frames")), true);
    // One rendered frame is one sixtieth of a second however long it takes to draw.
    FApp::SetUseFixedTimeStep(true);
    FApp::SetFixedDeltaTime(1. / 60);
    Settle = 120;
    FParse::Value(Flags, TEXT("FilmSettle="), Settle);
}

void ACourtController::Swing()
{
    if (Strokes) Strokes->Swing();
}

void ACourtController::Replay()
{
    float Forward = 0, Right = 0;
    TArray<FKey> Wanted;
    for (const FStickHold& Hold : Stick)
    {
        if (Clock >= Hold.Until) continue;
        Forward = Hold.Forward;
        Right = Hold.Right;
        Wanted = Hold.Held;
        break;
    }
    // Axis samples are consumed every frame, like a real pad's.
    InputKey(FInputKeyEventArgs::CreateSimulated(EKeys::Gamepad_LeftX, IE_Axis, Right));
    InputKey(FInputKeyEventArgs::CreateSimulated(EKeys::Gamepad_LeftY, IE_Axis, Forward));
    for (const FKey& Key : Held)
        if (!Wanted.Contains(Key)) InputKey(FInputKeyEventArgs::CreateSimulated(Key, IE_Released, 0));
    for (const FKey& Key : Wanted)
        if (!Held.Contains(Key)) InputKey(FInputKeyEventArgs::CreateSimulated(Key, IE_Pressed, 1));
    Held = MoveTemp(Wanted);
}

void ACourtController::Record()
{
    ++Frame;
    if (bFilm)
        FScreenshotRequest::RequestScreenshot(Folder / FString::Printf(TEXT("Frames/Frame%d.png"), Frame), false, false);
    if (const APawn* Body = GetPawn(); Body && bTrace)
    {
        const FVector At = Body->GetActorLocation(), Speed = Body->GetVelocity();
        const FVector2D Input = Court::Stick(*this);
        // Epic's sample character keeps its walk, run or sprint state in a Blueprint variable.
        const auto* Gait = CastField<FByteProperty>(Body->GetClass()->FindPropertyByName(TEXT("Gait")));
        const FVector Flight = Ball ? Ball->Live().P : FVector::ZeroVector;
        Trace.Add(FString::Printf(TEXT("%.4f,%.2f,%.2f,%.2f,%.2f,%.2f,%.3f,%.3f,%d,%.2f,%.2f,%.2f,%d"), Clock, At.X, At.Y, Speed.X,
            Speed.Y, Body->GetActorRotation().Yaw, Input.X, Input.Y, Gait ? int32(Gait->GetPropertyValue_InContainer(Body)) : -1,
            Flight.X, Flight.Y, Flight.Z, Ball ? Ball->Bounces() : 0));
    }
}

void ACourtController::PlayerTick(float DeltaTime)
{
    SetControlRotation(FRotator::ZeroRotator);
    if (APawn* Body = GetPawn(); Body && Body != Holder)
    {
        Holder = Body;
        Racket::Hold(*Body);
        FString Path;
        if (bFilm && FParse::Value(FCommandLine::Get(), TEXT("StudioPreview="), Path))
        {
            auto* Character = Cast<ACharacter>(Body);
            auto* Clip = LoadObject<UAnimSequence>(nullptr, *Path);
            if (!Character || !Clip || !Character->GetMesh())
            {
                UE_LOG(LogTemp, Error, TEXT("Rally: cannot preview %s on this character"), *Path);
                ConsoleCommand(TEXT("quit"));
                return;
            }
            auto* Mesh = Character->GetMesh();
            // Single-node playback extracts motion from the sequence flag even when the instance disables extraction.
            auto* FullPose = DuplicateObject<UAnimSequence>(Clip, GetTransientPackage());
            FullPose->bEnableRootMotion = false;
            FullPose->bForceRootLock = false;
            Mesh->SetAnimationMode(EAnimationMode::AnimationSingleNode);
            Mesh->SetAnimation(FullPose);
            Preview = Mesh->GetSingleNodeInstance();
            if (!Preview.IsValid())
            {
                ConsoleCommand(TEXT("quit"));
                return;
            }
            Preview->SetPlaying(false);
            Preview->SetRootMotionMode(ERootMotionMode::NoRootMotionExtraction);
            FScreenshotRequest::OnScreenshotRequestProcessed().AddUObject(this, &ACourtController::CheckPreview);
            UE_LOG(LogTemp, Display, TEXT("Rally: isolated %s"), *Clip->GetPathName());
        }
        else
        {
            Strokes = NewObject<UStrokeComponent>(Body);
            Strokes->RegisterComponent();
        }
    }
    const bool bRunning = Settle <= 0;
    if (bRunning && !Stick.IsEmpty()) Replay();
    Super::PlayerTick(DeltaTime);
    if (Preview.IsValid()) Preview->SetPosition(Clock, false);

    if (WasInputKeyJustPressed(EKeys::V) || WasInputKeyJustPressed(EKeys::Gamepad_DPad_Up))
        if (auto* Camera = Cast<ACourtCameraManager>(PlayerCameraManager)) Camera->bClose = !Camera->bClose;

    if (!bRunning) { --Settle; return; }
    if (Duration > 0 && Clock >= Duration)
    {
        ConsoleCommand(TEXT("quit"));
        return;
    }
    if (bFilm || bTrace) Record();
    Clock += DeltaTime;
}

void ACourtController::CheckPreview()
{
    if (!Preview.IsValid() || Frame == 0) return;
    const auto* Clip = CastChecked<UAnimSequence>(Preview->GetCurrentAsset());
    const auto* Mesh = Preview->GetSkelMeshComponent();
    FTransform Expected;
    Clip->GetBoneTransform(Expected, FSkeletonPoseBoneIndex(0), FAnimExtractContext((Frame - 1) / 60.), false);
    const FTransform Shown = Mesh->GetBoneTransform(0, FTransform::Identity);
    UE_LOG(LogTemp, Log, TEXT("PreviewPose: %d,%.4f,%.4f,%s,%s,%s"), Frame - 1,
        FVector::Distance(Expected.GetTranslation(), Shown.GetTranslation()),
        FMath::RadiansToDegrees(Expected.GetRotation().AngularDistance(Shown.GetRotation())),
        *Mesh->GetBoneLocation(TEXT("root")).ToString(), *Mesh->GetBoneLocation(TEXT("ball_l")).ToString(),
        *Mesh->GetBoneLocation(TEXT("ball_r")).ToString());
}

void ACourtController::EndPlay(const EEndPlayReason::Type Reason)
{
    FScreenshotRequest::OnScreenshotRequestProcessed().RemoveAll(this);
    if (!Trace.IsEmpty())
    {
        Trace.Insert(TEXT("seconds,x,y,vx,vy,yaw,forward,right,gait,ballx,bally,ballz,bounces"), 0);
        FFileHelper::SaveStringArrayToFile(Trace, *(Folder / TEXT("trace.csv")));
    }
    Super::EndPlay(Reason);
}
