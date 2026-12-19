#include "CourtController.h"
#include "Court.h"
#include "CourtCameraManager.h"
#include "GameFramework/Pawn.h"
#include "HAL/FileManager.h"
#include "InputKeyEventArgs.h"
#include "Misc/App.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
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

    const TCHAR* Flags = FCommandLine::Get();
    bFilm = FParse::Param(Flags, TEXT("Film"));
    bTrace = FParse::Param(Flags, TEXT("Trace"));
    if (auto* Camera = Cast<ACourtCameraManager>(PlayerCameraManager)) Camera->bClose = FParse::Param(Flags, TEXT("Close"));

    // -Stick=seconds:forward:right,... holds each stick position in turn.
    FString Script;
    FParse::Value(Flags, TEXT("Stick="), Script, false);
    TArray<FString> Holds;
    Script.ParseIntoArray(Holds, TEXT(","));
    for (const FString& Hold : Holds)
    {
        TArray<FString> Parts;
        if (Hold.ParseIntoArray(Parts, TEXT(":")) != 3) continue;
        Duration += FCString::Atod(*Parts[0]);
        Stick.Add({Duration, FCString::Atof(*Parts[1]), FCString::Atof(*Parts[2])});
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

void ACourtController::Replay()
{
    float Forward = 0, Right = 0;
    for (const FStickHold& Hold : Stick)
    {
        if (Clock >= Hold.Until) continue;
        Forward = Hold.Forward;
        Right = Hold.Right;
        break;
    }
    // Axis samples are consumed every frame, like a real pad's.
    InputKey(FInputKeyEventArgs::CreateSimulated(EKeys::Gamepad_LeftX, IE_Axis, Right));
    InputKey(FInputKeyEventArgs::CreateSimulated(EKeys::Gamepad_LeftY, IE_Axis, Forward));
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
        Trace.Add(FString::Printf(TEXT("%.4f,%.2f,%.2f,%.2f,%.2f,%.2f,%.3f,%.3f"), Clock, At.X, At.Y, Speed.X, Speed.Y,
            Body->GetActorRotation().Yaw, Input.X, Input.Y));
    }
}

void ACourtController::PlayerTick(float DeltaTime)
{
    SetControlRotation(FRotator::ZeroRotator);
    const bool bRunning = Settle <= 0;
    if (bRunning && !Stick.IsEmpty()) Replay();
    Super::PlayerTick(DeltaTime);

    if (WasInputKeyJustPressed(EKeys::C))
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

void ACourtController::EndPlay(const EEndPlayReason::Type Reason)
{
    if (!Trace.IsEmpty())
    {
        Trace.Insert(TEXT("seconds,x,y,vx,vy,yaw,forward,right"), 0);
        FFileHelper::SaveStringArrayToFile(Trace, *(Folder / TEXT("trace.csv")));
    }
    Super::EndPlay(Reason);
}
