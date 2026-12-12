#include "BaselineGameMode.h"
#include "Engine/Canvas.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"
#include "Modules/ModuleManager.h"
#include "Athlete.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Components/AudioComponent.h"
#include "EngineUtils.h"
#include "Materials/MaterialInterface.h"
#include "ProceduralMeshComponent.h"
#include "Sound/SoundWaveProcedural.h"
#include "UnrealClient.h"

IMPLEMENT_PRIMARY_GAME_MODULE(FDefaultGameModuleImpl, Baseline, "Baseline");

ABaselineGameMode::ABaselineGameMode()
{
    HUDClass = AControllerCheckHUD::StaticClass();
    DefaultPawnClass = nullptr;
    PrimaryActorTick.bCanEverTick = true;
    PrimaryActorTick.bStartWithTickEnabled = true;
    PrimaryActorTick.TickGroup = TG_PostPhysics;
    RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("CourtOrigin"));
    AthleteMesh = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("Hitter"));
    BallMesh = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("Ball"));
    ImpactSound = CreateDefaultSubobject<UAudioComponent>(TEXT("CourtSound"));
    ImpactSound->bAutoActivate = false;
    for (auto* Part : {AthleteMesh.Get(),BallMesh.Get()})
    {
        Part->SetupAttachment(RootComponent);
        Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Part->SetCastShadow(true);
    }
    static ConstructorHelpers::FObjectFinder<UMaterialInterface> Kit(TEXT("/Game/Player/M_Player"));
    static ConstructorHelpers::FObjectFinder<UMaterialInterface> Felt(TEXT("/Game/Player/M_Ball"));
    AthleteMesh->SetMaterial(0,Kit.Object);
    BallMesh->SetMaterial(0,Felt.Object);
}

void ABaselineGameMode::BeginPlay()
{
    Super::BeginPlay();
    bDrill = GetWorld()->GetMapName().EndsWith(TEXT("California"));
    if (!bDrill) return;
    SetActorHiddenInGame(false);
    bCheck = FParse::Param(FCommandLine::Get(),TEXT("BaselineCheck"));
    if (bCheck)
    {
        const bool Valid=Tennis::CheckPractice();
        UE_LOG(LogTemp,Display,TEXT("Practice simulation: %s"),Valid ? TEXT("passed") : TEXT("failed"));
    }
    for (TActorIterator<ACameraActor> It(GetWorld()); It; ++It)
    {
        if (It->GetAutoActivatePlayerIndex()!=0) continue;
        CourtCamera = *It;
        CourtCamera->GetCameraComponent()->SetFieldOfView(56);
        auto& Settings = CourtCamera->GetCameraComponent()->PostProcessSettings;
        Settings.bOverride_AutoExposureBias = true;
        Settings.AutoExposureBias = -.85f;
        Settings.bOverride_MotionBlurAmount = true;
        Settings.MotionBlurAmount = .12f;
        GetWorld()->GetFirstPlayerController()->SetViewTarget(CourtCamera);
        break;
    }
    Tennis::MakeBall(*BallMesh);
    BallMesh->SetVisibility(false);
    UE_LOG(LogTemp,Display,TEXT("Baseline: practice camera %s"),*GetNameSafe(CourtCamera));
}

void ABaselineGameMode::PlayImpact(Tennis::Event Event)
{
    const bool Hit = Event==Tennis::Event::Hit;
    if (Hit)
        GetWorld()->GetFirstPlayerController()->PlayDynamicForceFeedback(.6f,.07f,true,true,true,true);
    if (!Hit && Event!=Tennis::Event::Bounce && Event!=Tennis::Event::Net) return;
    ImpactSound->Stop();
    auto* Wave = NewObject<USoundWaveProcedural>(this);
    Wave->SetSampleRate(24000);
    Wave->NumChannels = 1;
    TArray<int16> PCM;
    FRandomStream Noise(17);
    for (int i=0;i<6000;++i)
    {
        const double T=i/24000.;
        const double Pop=FMath::Sin(2*PI*T*(Hit?488:176))*FMath::Exp(-38*T);
        const double Air=Noise.FRandRange(-1.f,1.f)*FMath::Exp(-155*T);
        const double Body=FMath::Sin(2*PI*T*(Hit?185:99))*FMath::Exp(-26*T);
        PCM.Add(int16((Hit?1.:.48)*(Pop*9400+Air*13700+Body*7200)));
    }
    Wave->QueueAudio(reinterpret_cast<const uint8*>(PCM.GetData()),PCM.Num()*sizeof(int16));
    ImpactSound->SetSound(Wave);
    ImpactSound->Play();
    SoundUntil=Game.Time+.26;
}

void ABaselineGameMode::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    auto* PC = GetWorld()->GetFirstPlayerController();
    if (!bDrill || !PC) return;
    auto Pressed = [PC](FKey A,FKey B) {return PC->WasInputKeyJustPressed(A)||PC->WasInputKeyJustPressed(B);};
    if (Pressed(EKeys::Gamepad_Special_Right,EKeys::P)) bFrozen=!bFrozen;
    if (bFrozen) return;
    FVector Stick(PC->GetInputAnalogKeyState(EKeys::Gamepad_LeftY),
                  PC->GetInputAnalogKeyState(EKeys::Gamepad_LeftX),0);
    Stick.X += int(PC->IsInputKeyDown(EKeys::W))-int(PC->IsInputKeyDown(EKeys::S));
    Stick.Y += int(PC->IsInputKeyDown(EKeys::D))-int(PC->IsInputKeyDown(EKeys::A));
    Stick = Stick.Size()<.14 ? FVector::ZeroVector : Stick.GetClampedToMaxSize(1.);
    if (bCheck)
    {
        CheckFrame();
        Stick = Game.Time>4.0 && Game.Time<4.55 ? FVector(0,1,0) : FVector::ZeroVector;
    }
    else
    {
        if (Pressed(EKeys::Gamepad_FaceButton_Left,EKeys::X)) Game.Toggle();
        if (Pressed(EKeys::Gamepad_FaceButton_Bottom,EKeys::SpaceBar)) Game.Press();
        if (!PC->IsInputKeyDown(EKeys::Gamepad_FaceButton_Bottom) && !PC->IsInputKeyDown(EKeys::SpaceBar))
            Game.Release();
    }
    Accumulator += bCheck ? 1./60 : FMath::Min(DeltaSeconds,.08f);
    while (Accumulator>=Tennis::Step)
    {
        Accumulator -= Tennis::Step;
        const auto Event = Game.Tick(Stick);
        if (Event!=Tennis::Event::None)
        {
            PlayImpact(Event);
            if (Event==Tennis::Event::Hit)
            {
                const Tennis::Pose P(Game);
                UE_LOG(LogTemp,Display,TEXT("Baseline: %.0f km/h, strings %.2f cm from centre"),
                    Game.Pace,FVector::Dist(Game.B.P,P.Racket));
            }
        }
    }
    if (SoundUntil>0 && Game.Time>=SoundUntil)
    {
        ImpactSound->Stop();
        SoundUntil=0;
    }
    Tennis::DrawPlayer(*AthleteMesh,Game,Tennis::Pose(Game));
    BallMesh->SetVisibility(Game.State==Tennis::Phase::Incoming || Game.State==Tennis::Phase::Outgoing ||
        (Game.Landed && Game.B.P.X<1820));
    BallMesh->SetWorldLocation(Game.B.P);
    if (CourtCamera)
    {
        CourtCamera->SetActorLocation(FVector(-2380,Game.Player.Y*.38,825));
        CourtCamera->SetActorRotation(FRotator(-24.9,-Game.Player.Y*.005,0));
    }
}

void ABaselineGameMode::CheckFrame()
{
    if (Game.Time>.6 && !Game.Automatic) Game.Toggle();
    if (Game.Time>.95 && Game.Time<1.0 && !Game.Holding) Game.Press();
    if (Game.Holding && Game.ReleaseIn<.008) Game.Release();
    constexpr double Frames[] = {.48,1.75,2.19,2.47,4.48};
    if (CheckStage<5 && Game.Time>=Frames[CheckStage])
    {
        FScreenshotRequest::RequestScreenshot(FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()/
            FString::Printf(TEXT("Practice%d.png"),CheckStage++)),true,false);
    }
    if (Game.Time>5)
    {
        UE_LOG(LogTemp,Display,TEXT("Baseline check: %d/%d in, lateral %.0f cm"),Game.In,Game.Attempts,Game.Player.Y);
        FPlatformMisc::RequestExit(false);
    }
}

void AControllerCheckHUD::DrawHUD()
{
    Super::DrawHUD();
    if (!Canvas || !PlayerOwner) return;
    if (const auto* Mode=Cast<ABaselineGameMode>(GetWorld()->GetAuthGameMode()); Mode && Mode->bDrill)
    {
        DrawPractice(*Mode);
        return;
    }
    if (!GetWorld()->GetMapName().EndsWith(TEXT("Entry"))) return;

    const float X = PlayerOwner->GetInputAnalogKeyState(EKeys::Gamepad_LeftX);
    const float Y = PlayerOwner->GetInputAnalogKeyState(EKeys::Gamepad_LeftY);
    const FKey Button = EKeys::Gamepad_FaceButton_Bottom;
    const bool bHolding = PlayerOwner->IsInputKeyDown(Button);
    if (!bSawStick && X*X + Y*Y > 0.09f)
    {
        bSawStick = true;
        UE_LOG(LogTemp, Display, TEXT("Baseline: left stick detected"));
    }
    if (PlayerOwner->WasInputKeyJustReleased(Button))
    {
        ++Releases;
        UE_LOG(LogTemp, Display, TEXT("Baseline: A released %d"), Releases);
    }

    const float W = Canvas->ClipX, H = Canvas->ClipY;
    const float S = FMath::Min(W / 720.f, H / 540.f);
    const float L = W/2 - 240*S, T = H/2 - 120*S;
    const FLinearColor Lime(0.79f, 1.f, 0.08f);
    DrawRect(FLinearColor(0.006f, 0.035f, 0.045f), 0, 0, W, H);
    DrawText(TEXT("BASELINE   /   CONTROLLER CHECK"), Lime, L, T-80*S, nullptr, 1.8f*S);
    DrawText(TEXT("Move the left stick. Hold A, then release."), FLinearColor::White, L, T-42*S, nullptr, 1.4f*S);
    DrawRect(FLinearColor(0.02f, 0.17f, 0.31f), L, T, 480*S, 240*S);
    for (float Offset : {0.f, 120.f, 240.f})
        DrawLine(L, T+Offset*S, L+480*S, T+Offset*S, FLinearColor::White, 2*S);
    for (float Offset : {0.f, 240.f, 480.f})
        DrawLine(L+Offset*S, T, L+Offset*S, T+240*S, FLinearColor::White, 2*S);
    const float Radius = (bHolding ? 15.f : 9.f)*S;
    DrawRect(bHolding ? Lime : FLinearColor::White, L+(240+220*X)*S-Radius,
        T+(120-100*Y)*S-Radius, 2*Radius, 2*Radius);
    DrawText(FString::Printf(TEXT("Stick: %s     A: %s     Releases: %d"),
        bSawStick ? TEXT("OK") : TEXT("waiting"), bHolding ? TEXT("held") : TEXT("up"), Releases),
        FLinearColor::White, L, T+265*S, nullptr, 1.5f*S);
    if (bSawStick && Releases > 0)
        DrawText(TEXT("Both inputs received"), Lime, L, T+302*S, nullptr, 1.5f*S);
}

void AControllerCheckHUD::DrawPractice(const ABaselineGameMode& Mode)
{
    const auto& G = Mode.Game;
    const float W=Canvas->ClipX, H=Canvas->ClipY, S=FMath::Min(W/1280,H/720);
    const FLinearColor Ink(.006,.023,.034,.88), Lime(.73,1,.05), Paper(.95,.98,1);
    const FString Title = Mode.bFrozen ? TEXT("PAUSED    /    Menu or P to resume") :
        G.Automatic ? FString::Printf(TEXT("FOREHAND     %d / %d in     |     X   Stop feeds"),G.In,G.Attempts) :
        TEXT("FREE PRACTICE     |     X   Start feeds");
    DrawRect(Ink,24*S,24*S,380*S,43*S);
    DrawRect(Lime,24*S,24*S,4*S,43*S);
    DrawText(Title,Paper,42*S,36*S,nullptr,1.42*S);
    if (Mode.bFrozen) return;
    if (G.Holding || G.Landed)
    {
        const FVector P=Project(G.Landed ? G.Landing : G.Target());
        const FLinearColor Marker=G.Landed && G.Feedback==TEXT("Out") ? FLinearColor(1,.24,.08) : Lime;
        for (int i=0;i<32;++i)
        {
            const double T=PI*i/16, U=PI*(i+1)/16;
            DrawLine(P.X+17*S*FMath::Cos(T),P.Y+6*S*FMath::Sin(T),
                P.X+17*S*FMath::Cos(U),P.Y+6*S*FMath::Sin(U),Marker,2*S);
        }
    }
    const bool Incoming=G.State==Tennis::Phase::Incoming;
    if (Incoming || G.State==Tennis::Phase::Outgoing)
    {
        const FVector P=Project(G.B.P);
        const float Radius=FMath::Clamp(4200./(G.B.P.X+2380),3.,6.)*S;
        for (int i=0;i<12;++i)
            DrawLine(P.X,P.Y,P.X+Radius*FMath::Cos(i*PI/6),P.Y+Radius*FMath::Sin(i*PI/6),Lime,1.8*S);
    }
    const float X=W*.5f, Y=H-46*S;
    FString Label = TEXT("Left stick   Move     /     Hold A   Aim     /     Release   Swing");
    if (Incoming)
    {
        Label = G.Holding ? TEXT("Aim with left stick    /    Release A in green") : TEXT("Hold A to prepare");
        if (!G.Feedback.IsEmpty()) Label=G.Feedback;
    }
    else if (!G.Feedback.IsEmpty())
    {
        Label=G.Feedback;
        if (G.Pace>0) Label+=FString::Printf(TEXT("      %.0f km/h"),G.Pace);
    }
    float TW,TH;
    GetTextSize(Label,TW,TH,nullptr,1.45*S);
    DrawRect(Ink,X-260*S,Y-11*S,520*S,46*S);
    DrawText(Label,Paper,X-TW*.5,Y-4*S,nullptr,1.45*S);
    if (Incoming)
    {
        const float Bar=X-152*S;
        DrawRect(Paper,Bar,Y+21*S,304*S,4*S);
        DrawRect(FLinearColor(.07,.88,.27),Bar+(228-304*Tennis::Green)*S,Y+18*S,608*Tennis::Green*S,10*S);
        const float Needle=FMath::Clamp(.75-G.ReleaseIn,0.,1.);
        DrawRect(Lime,Bar+304*S*Needle-2*S,Y+13*S,4*S,20*S);
    }
    if (G.Holding) DrawRect(FLinearColor(1,.42,.06),X-260*S,Y-11*S,520*S*G.Charge,3*S);
}
