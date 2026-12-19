#include "BaselineGameMode.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/Font.h"
#include "CanvasItem.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerInput.h"
#include "InputCoreTypes.h"
#include "Modules/ModuleManager.h"
#include "Athlete.h"
#include "Skin.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Components/AudioComponent.h"
#include "EngineUtils.h"
#include "Materials/MaterialInterface.h"
#include "Misc/MessageDialog.h"
#include "ProceduralMeshComponent.h"
#include "Sound/SoundWaveProcedural.h"
#include "UnrealClient.h"

IMPLEMENT_PRIMARY_GAME_MODULE(FDefaultGameModuleImpl, Baseline, "Baseline");

ABaselineGameMode::ABaselineGameMode()
{
    HUDClass = ABaselineHUD::StaticClass();
    DefaultPawnClass = nullptr;
    PrimaryActorTick.bCanEverTick = true;
    PrimaryActorTick.bStartWithTickEnabled = true;
    PrimaryActorTick.TickGroup = TG_PostPhysics;
    RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("CourtOrigin"));
    ImpactSound = CreateDefaultSubobject<UAudioComponent>(TEXT("CourtSound"));
    ImpactSound->bAutoActivate = false;
    for (const TCHAR* Name : {TEXT("PlayerFootwork"),TEXT("OpponentFootwork")})
    {
        auto* Channel=CreateDefaultSubobject<UAudioComponent>(Name);
        Channel->bAutoActivate=false;
        Shoes.Add(Channel);
    }
    static ConstructorHelpers::FObjectFinder<UMaterialInterface> Kit(TEXT("/Game/Player/M_Player"));
    auto CreateMesh=[&](const TCHAR* Name)
    {
        auto* Mesh=CreateDefaultSubobject<UProceduralMeshComponent>(Name);
        Mesh->SetupAttachment(RootComponent);
        Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Mesh->SetCastShadow(true);
        Mesh->SetMaterial(0,Kit.Object);
        return Mesh;
    };
    BallMesh=CreateMesh(TEXT("TennisBall"));
    BallMesh->SetCastShadow(false);
    BallMesh->SetVisibility(false);
    AthleteMesh=CreateMesh(TEXT("Hitter"));
    FarMesh=CreateMesh(TEXT("Opponent"));
}

bool ABaselineGameMode::PreparePlayers()
{
    const TCHAR* Missing=!Tennis::LoadSkin() ? TEXT("Content/Player/Athlete.skin") :
        !Recordings.AthleteGraph && !Recordings.Load() ? TEXT("Content/Player/Rally.opt or Slices.opt") : nullptr;
    if (!Missing) return true;
    const FString Message=FString::Printf(TEXT("Baseline can't start without %s."),Missing);
    UE_LOG(LogTemp,Error,TEXT("%s"),*Message);
    FMessageDialog::Open(EAppMsgType::Ok,FText::FromString(Message));
    return false;
}

void ABaselineGameMode::BeginPlay()
{
    Super::BeginPlay();
    bCourt = GetWorld()->GetMapName().EndsWith(TEXT("California"));
    if (!bCourt) return;
    const TCHAR* Flags=FCommandLine::Get();
    Recordings.AthleteGraph=FParse::Param(Flags,TEXT("AthleteEngine"));
    bLab=Recordings.AthleteGraph || FParse::Param(Flags,TEXT("MovementLab"));
    if (bLab)
    {
        Recordings.NativeGraph=Recordings.AthleteGraph || FParse::Param(Flags,TEXT("TennisGraph"));
        if (Recordings.AthleteGraph)
        {
            if (!Athletes.Load())
            {
                UE_LOG(LogTemp,Error,TEXT("Cannot load Content/Player/Athlete.opt"));
                bCourt=false;
                FPlatformMisc::RequestExit(false);
                return;
            }
            Recordings.ShoePitch=-9.f;
            bHideHUD=FParse::Param(Flags,TEXT("CleanCourt"));
            Lab.Close=FParse::Param(Flags,TEXT("AthleteClose"));
            Game.Settings.Athletes=Match.Opponent.Settings.Athletes=&Athletes;
        }
        Game.Settings.PlantTurns=true;
        StartRally(Flags);
        if (!bCourt) return;
        if (!Lab.Start(*this,AthleteMesh->GetMaterial(0),Recordings) ||
            (Recordings.NativeGraph && !OpponentLab.Start(*this,FarMesh->GetMaterial(0),Recordings,true)))
        {
            UE_LOG(LogTemp,Error,TEXT("Invalid movement library. Run ./launch.command %s bake"),
                Recordings.AthleteGraph ? TEXT("athlete") : Recordings.NativeGraph ? TEXT("match") : TEXT("movement"));
            bCourt=false;
            FPlatformMisc::RequestExit(false);
            return;
        }
    }
    else if (FParse::Param(Flags,TEXT("ContinuousCapture")))
    {
        FString Takes=FPaths::ProjectContentDir()/TEXT("Player/Continuous.opt");
        FParse::Value(Flags,TEXT("CaptureFile="),Takes);
        if (!Capture.Emplace().Load(Takes) || !Tennis::LoadSkin())
        {
            UE_LOG(LogTemp,Error,TEXT("Failed to load %s or Athlete.skin"),*Takes);
            bCourt=false;
            FPlatformMisc::RequestExit(false);
            return;
        }
    }
    else StartRally(Flags);
    if (Capture && FParse::Param(Flags,TEXT("CompareMovement")))
    {
        Capture->Compare=true;
        if (!Study.Emplace().Start(*AthleteMesh,*Capture))
        {
            UE_LOG(LogTemp,Error,TEXT("Invalid movement assets. Run ./launch.command compare bake"));
            bCourt=false;
            FPlatformMisc::RequestExit(false);
            return;
        }
    }
    if (!bCourt) return;
    if (Capture && FParse::Param(Flags,TEXT("Film")))
    {
        int32 Angle=1;
        FParse::Value(Flags,TEXT("CaptureView="),Angle);
        Capture->StartFilm(FPaths::ProjectSavedDir()/TEXT("Capture/Frames"),Angle);
    }
    SetActorHiddenInGame(false);
    for (TActorIterator<ACameraActor> It(GetWorld()); It; ++It)
    {
        if (It->GetAutoActivatePlayerIndex()!=0) continue;
        CourtCamera = *It;
        CourtCamera->GetCameraComponent()->SetFieldOfView(60);
        auto& Settings = CourtCamera->GetCameraComponent()->PostProcessSettings;
        Settings.bOverride_AutoExposureBias = true;
        Settings.AutoExposureBias = -.85f;
        Settings.bOverride_MotionBlurAmount = true;
        Settings.MotionBlurAmount = .12f;
        GetWorld()->GetFirstPlayerController()->SetViewTarget(this);
        break;
    }
    UE_LOG(LogTemp,Display,TEXT("Baseline: court camera %s"),*GetNameSafe(CourtCamera));
}

void ABaselineGameMode::StartRally(const TCHAR* Flags)
{
    if (FParse::Param(Flags,TEXT("BaselineCheck")))
    {
        const struct { const TCHAR* Name; bool Passed; } Suites[]={
            {TEXT("Assists"),Tennis::CheckAssists()},{TEXT("Stroke"),Tennis::CheckStrokes()},{TEXT("Rally"),Tennis::CheckRally()},
            {TEXT("Movement"),Tennis::CheckMovement()},{TEXT("Stress"),Tennis::CheckStress()}
        };
        for (const auto& Suite : Suites)
            UE_LOG(LogTemp,Display,TEXT("%s simulation: %s"),Suite.Name,Suite.Passed ? TEXT("passed") : TEXT("failed"));
        bCourt=false;
        FPlatformMisc::RequestExit(false);
        return;
    }
    bDrills=FParse::Param(Flags,TEXT("Drills"));
    bDemo=bDrills || FParse::Param(Flags,TEXT("RallyCheck"));
    bPracticeCheck=FParse::Param(Flags,TEXT("PracticeCheck"));
    const int Options=Game.Settings.Athletes ? Tennis::AthleteDefaults : 0;
    if (!bDemo && (bPracticeCheck || !Game.Settings.Help.Load(Options))) Game.Settings.Help=Tennis::ShotAssists::Profile(0);
    bContinuous=FParse::Param(Flags,TEXT("Continuous"));
    bFilm=FParse::Param(Flags,TEXT("Film"));
    bCourtLevel=FParse::Param(Flags,TEXT("CourtLevel"));
    bFixedFrames=(bDemo || bPracticeCheck) && !FParse::Param(Flags,TEXT("RealTime"));
    if (!PreparePlayers())
    {
        bCourt=false;
        FPlatformMisc::RequestExit(false);
        return;
    }
    if (FParse::Param(Flags,TEXT("Competitive"))) Match.Level=1;
    if (Game.Settings.Athletes && FParse::Param(Flags,TEXT("SharpMovement"))) Game.Settings.Values[int(Tennis::Setting::Movement)]=0;
    else if (FParse::Param(Flags,TEXT("HumanMovement"))) Game.Settings.Values[int(Tennis::Setting::Movement)]=1;
    else Game.Settings.Values[int(Tennis::Setting::Movement)]=2;
    int32 Seed;
    if (FParse::Value(Flags,TEXT("RallySeed="),Seed)) Match.Random.Initialize(Seed);
    FParse::Value(Flags,TEXT("ReviewSeconds="),ReviewSeconds);
    ReviewSeconds=FMath::Clamp(ReviewSeconds,3.,600.);

    FilmFolder=FPaths::ProjectSavedDir()/(Recordings.AthleteGraph ? TEXT("Athlete/Frames") :
        Recordings.NativeGraph ? TEXT("MotionMatching/Frames") : bLab ? TEXT("Movement/Frames") : TEXT("Recorded/Frames"));
    const FString Logs=FPaths::ProjectSavedDir()/TEXT("Playtests");
    for (const FString& Folder : {FilmFolder,Logs}) IFileManager::Get().MakeDirectory(*Folder,true);
    PlaytestFile=Logs/FString::Printf(TEXT("%s-%s-%s.jsonl"),bDemo || bPracticeCheck ? TEXT("auto") : TEXT("rally"),
        *FDateTime::Now().ToString(TEXT("%Y%m%d-%H%M%S")),*FGuid::NewGuid().ToString().Left(6));
    UE_LOG(LogTemp,Display,TEXT("Playtest: %s"),*PlaytestFile);

    FarMesh->SetRelativeRotation(FRotator(0,180,0));
    if (bDemo && !(bLab && FParse::Param(Flags,TEXT("LabCheck")))) Match.Start(Game);
    AdvanceRecordings();
}

void ABaselineGameMode::PlayImpact(Tennis::Event Event)
{
    const bool Hit=Event==Tennis::Event::Hit || Event==Tennis::Event::Feed;
    const bool Fence=Event==Tennis::Event::Fence, Net=Event==Tennis::Event::Net;
    if (!Hit && !Net && !Fence && Event!=Tennis::Event::Bounce) return;
    const auto& Hitter=Match.FarReceiving ? Game : Match.Opponent;
    const double Weight=Hit ? FMath::Clamp((Hitter.Pace-52.)/78.,0.,1.) :
        FMath::Clamp(Game.B.V.Size()/1200.,0.,1.);
    if (Hit && Match.FarReceiving && !bDemo && !bPracticeCheck && !bWatching)
        GetWorld()->GetFirstPlayerController()->PlayDynamicForceFeedback(.24f+.62f*Weight,.05f+.04f*Weight,true,true,true,true);
    if (Game.Settings.Athletes) return PlayTennisSound(Event,Weight);
    const double PopHz=Fence ? 820. : Net ? 123. : Hit ? 430.+110.*Hitter.Quality : 195.;
    const double BodyHz=Fence ? 81. : Net ? 72. : Hit ? 151.+25.*Weight : 101.;
    const double Gain=Hit ? .61+.35*Weight : Net ? .29 : Fence ? .51 : .18+.34*Weight;
    ImpactSound->Stop();
    auto* Wave = NewObject<USoundWaveProcedural>(this);
    Wave->SetSampleRate(24000);
    Wave->NumChannels = 1;
    TArray<int16> PCM;
    FRandomStream Noise(17);
    for (int i=0;i<6000;++i)
    {
        const double T=i/24000.;
        const double Pop=FMath::Sin(2*PI*T*PopHz)*FMath::Exp(-44*T);
        const double Air=Noise.FRandRange(-1.f,1.f)*FMath::Exp(-(Fence ? 29. : Net ? 48. : 144.)*T);
        const double Body=FMath::Sin(2*PI*T*BodyHz)*FMath::Exp(-27*T);
        PCM.Add(int16(Gain*(Pop*8100+Air*11300+Body*12400)));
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
    if (!bCourt || !PC) return;
    if (Capture)
    {
        if (CourtCamera) Capture->Update(*PC,*CourtCamera,*AthleteMesh,DeltaSeconds);
        if (Study)
        {
            Study->Update(*Capture);
            if (PC->WasInputKeyJustPressed(EKeys::M) || PC->WasInputKeyJustPressed(EKeys::Gamepad_Special_Left))
            {
                Study->Mark=Capture->Seconds();
                UE_LOG(LogTemp,Display,TEXT("Movement mark: %s"),*Capture->Status());
            }
            return;
        }
        FVector Position;
        if (Capture->Ball(Position)) DisplayBall(Position);
        else BallMesh->SetVisibility(false);
        return;
    }
    if (bPracticeCheck && !PracticeCheck()) return;
    auto Pressed = [PC](FKey A,FKey B) {return PC->WasInputKeyJustPressed(A)||PC->WasInputKeyJustPressed(B);};
    if (bLab && PC->WasInputKeyJustPressed(EKeys::C)) Lab.Close=!Lab.Close;
    if (Game.Settings.Athletes && PC->WasInputKeyJustPressed(EKeys::H)) bHideHUD=!bHideHUD;
    if (Pressed(EKeys::Gamepad_Special_Right,EKeys::P))
    {
        if (bFrozen) Resume();
        else bFrozen=true;
        Record(bFrozen ? TEXT("pause") : TEXT("resume"),false,{});
        return;
    }
    if (!bDemo)
    {
        if (Pressed(EKeys::BackSpace,EKeys::Gamepad_Special_Left) && bTrial) { LeaveTrial(); return; }
        if (PC->WasInputKeyJustPressed(EKeys::R) || (!bFrozen && PC->WasInputKeyJustPressed(EKeys::Gamepad_DPad_Left)))
            { Retry(false); return; }
        if (PC->WasInputKeyJustPressed(EKeys::T) || (!bFrozen && PC->WasInputKeyJustPressed(EKeys::Gamepad_DPad_Right)))
            { Retry(true); return; }
        if (Pressed(EKeys::F,EKeys::Gamepad_RightThumbstick)) bSlow=!bSlow;
    }
    if (bFrozen) { MenuInput(*PC); return; }
    if (bReview) return;
    FVector Stick;
    if (Game.Settings.Athletes && PC->PlayerInput)
        Stick=Tennis::ShotInput::ReadStick(PC->PlayerInput->GetRawKeyValue(EKeys::Gamepad_LeftY),
            PC->PlayerInput->GetRawKeyValue(EKeys::Gamepad_LeftX));
    else Stick=FVector(PC->GetInputAnalogKeyState(EKeys::Gamepad_LeftY),
        PC->GetInputAnalogKeyState(EKeys::Gamepad_LeftX),0);
    Stick.X += int(PC->IsInputKeyDown(EKeys::W))-int(PC->IsInputKeyDown(EKeys::S));
    Stick.Y += int(PC->IsInputKeyDown(EKeys::D))-int(PC->IsInputKeyDown(EKeys::A));
    Stick=!Game.Settings.Athletes && Stick.Size()<.14 ? FVector::ZeroVector : Stick.GetClampedToMaxSize(1.);
    if (bLab && bDemo && !Match.Started && !Lab.Warmup(Stick)) Match.Start(Game);
    if (bDrills) Stick=DrillInput();
    else
    {
        const bool Start=!Match.Started && (Pressed(EKeys::Gamepad_Special_Left,EKeys::Enter) ||
            Pressed(EKeys::Gamepad_FaceButton_Bottom,EKeys::SpaceBar));
        if (Start) { Match.Start(Game); BeginTake(); }
        if (Pressed(EKeys::Gamepad_DPad_Up,EKeys::G)) bGuides=!bGuides;
        if (Match.Started && Pressed(EKeys::Gamepad_DPad_Down,EKeys::M))
        {
            Record(TEXT("mark"),Match.FarReceiving,Stick);
            MarkUntil=Game.Time+.9;
        }
        if (!bDemo && !bPracticeCheck && Match.Started && !Start)
        {
            using Tennis::Stroke;
            const struct { FKey Button, Key; Stroke Shot; } Shots[]={
                {EKeys::Gamepad_FaceButton_Bottom,EKeys::SpaceBar,Stroke::Flat},
                {EKeys::Gamepad_FaceButton_Right,EKeys::B,Stroke::Topspin},
                {EKeys::Gamepad_FaceButton_Left,EKeys::X,Stroke::Slice},
                {EKeys::Gamepad_FaceButton_Top,EKeys::Y,Stroke::Lob}
            };
            Input.Held=0;
            for (const auto& Button : Shots)
            {
                if (Pressed(Button.Button,Button.Key)) Input.Pressed=int(Button.Shot);
                if (PC->IsInputKeyDown(Button.Button) || PC->IsInputKeyDown(Button.Key))
                    Input.Held|=1<<int(Button.Shot);
            }
        }
    }
    const double Interval=bFixedFrames ? 1./60 :
        Game.Settings.Athletes ? Clock.Advance(DeltaSeconds) : FMath::Min(DeltaSeconds,.08f);
    const double Elapsed=Interval*(!bFixedFrames && bTrial && bSlow ? .25 : 1.);
    Accumulator += Elapsed;
    int Steps=0;
    for (;Accumulator>=Tennis::Step;++Steps)
    {
        Accumulator -= Tennis::Step;
        PlayerStep(Stick);
    }
    if (SoundUntil>0 && Game.Time>=SoundUntil)
    {
        ImpactSound->Stop();
        SoundUntil=0;
    }
    for (bool Far : {false,true})
    {
        if (bLab && !Far) Lab.Draw(Recorded[0],Game,Elapsed);
        else if (OpponentLab.Native) OpponentLab.Draw(Recorded[1],Match.Opponent,Elapsed);
        else Recorded[int(Far)].Draw(Far ? *FarMesh : *AthleteMesh,Far);
        if (Game.Settings.Athletes) Footstep(Far,Elapsed);
        ++Evaluations[int(Far)];
    }
    if (bDrills) AdvanceDrill();
    else
    {
        if (bDemo && Match.Started) ReviewRally(Steps,DeltaSeconds);
        if (bLab && bDemo && !Match.Started && bFilm)
            FScreenshotRequest::RequestScreenshot(FPaths::ConvertRelativePathToFull(FilmFolder/
                FString::Printf(TEXT("Turn%d.png"),Evaluations[0])),true,false);
        FollowPlayer(Elapsed);
    }
    if (Match.Started) DisplayBall(Game.B.P+Game.B.V*Accumulator);
}

void ABaselineGameMode::PlayerStep(FVector Stick)
{
    if (bLab && !Match.Started)
    {
        Game.RunCap=Game.Settings.Athletes ? Tennis::AthleteLimits::For(Game.Settings.Get(Tennis::Setting::Movement)).Speed :
            Tennis::Athletics::For(Game.Settings).Top;
        Game.PreviousStick=Stick;
        Game.Move(Stick);
        AdvanceRecordings();
        return;
    }
    FVector Direction=Stick;
    if (Game.Settings.Athletes && Match.Started && !bDemo && !bWatching)
        QueuedShot.Advance(Input,Game.State);
    if (!bDemo && Match.Started && Game.State==Tennis::Phase::Incoming)
    {
        Input.Stick=Stick;
        if (bWatching)
        {
            Input=LastTake.Inputs[FMath::Min(PlaybackIndex,LastTake.Inputs.Num()-1)];
            if (PlaybackIndex++>=LastTake.Inputs.Num()) Input.Pressed=-1;
        }
        else (bTrial ? TrialInputs : CurrentTake.Inputs).Add(Input);
        Direction=Input.Stick;
        const bool WasHolding=Game.Holding;
        const bool Accepted=Input.Apply(Game);
        if (Input.Pressed>=0)
            Record(!Accepted ? TEXT("ignoredPress") : Game.Holding ? TEXT("load") : TEXT("tap"),false,Direction);
        if (WasHolding && !Game.Holding) Record(TEXT("release"),false,Direction);
    }
    Input.Pressed=-1;
    AdvanceSimulation(Direction);
    if (!bDemo && !Game.Frame && Game.State==Tennis::Phase::Incoming) BeginTake();
}

void ABaselineGameMode::AdvanceRecordings()
{
    Recorded[0].Advance(Game,Game.FeedNumber,Match.Opponent.ContactIn());
    Recorded[1].Advance(Match.Opponent,Game.FeedNumber,Game.ContactIn());
}

void ABaselineGameMode::AdvanceSimulation(FVector Stick)
{
    const bool Cue=!bDemo && !bPracticeCheck && !bWatching && Game.Holding && Game.ReleaseIn>Game.GreenTime();
    const auto Event = PlayStep(Stick);
    if (Game.Settings.Athletes)
    {
        if (Event!=Tennis::Event::None || Game.State==Tennis::Phase::Feeding) BallTrail.Reset();
        if (BallTrail.Num()==6) BallTrail.Pop(EAllowShrinking::No);
        BallTrail.Insert(Game.B.P,0);
    }
    if (Cue && Game.ReleaseIn<=Game.GreenTime())
        GetWorld()->GetFirstPlayerController()->PlayDynamicForceFeedback(.19f,.035f,false,true,false,true);
    // Slow the visible rotation to keep the seam from aliasing backwards at match speed.
    const double Spin=Game.B.Spin.Size();
    if (Spin>1.)
        BallTurn=(FQuat(Game.B.Spin/Spin,Spin*(18./(Spin+54.))*Tennis::Step)*BallTurn).GetNormalized();
    AdvanceRecordings();
    FinishTake(Event);
    if (Event==Tennis::Event::None) return;
    PlayImpact(Event);
    if (Event!=Tennis::Event::Hit) return;
    const bool Far=!Match.FarReceiving;
    const auto& Hitter=Far ? Match.Opponent : Game;
    const auto& P=Recorded[int(Far)].Grip;
    if (bDemo)
    {
        const auto& Mesh=Far ? *FarMesh : *AthleteMesh;
        const FVector Strings=Mesh.GetRelativeTransform().TransformPosition(P.Racket);
        UE_LOG(LogTemp,Display,TEXT("RecordedGrip %d %d %.4f %.5f %.5f %.5f"),Evaluations[int(Far)]+1,
            int(Far),P.SupportGrip,Strings.X,Strings.Y,Strings.Z);
        UE_LOG(LogTemp,Display,TEXT("Impact %d %d %d %.5f %.5f %.5f %.5f %.5f %.5f %.5f %.5f %.5f"),
            Evaluations[int(Far)]+1,int(Far),Game.FeedNumber,Hitter.Contact.X,Hitter.Contact.Y,Hitter.Contact.Z,
            P.Racket.X,P.Racket.Y,P.Racket.Z,P.Face.X,P.Face.Y,P.Face.Z);
    }
    UE_LOG(LogTemp,Display,TEXT("Baseline: %.0f km/h, strings %.2f cm from centre"),
        Hitter.Pace,FVector::Dist(Hitter.B.P,P.Racket));
}

void ABaselineGameMode::Film(int Frame) const
{
    FScreenshotRequest::RequestScreenshot(FPaths::ConvertRelativePathToFull(FilmFolder/
        FString::Printf(TEXT("Frame%d.png"),Frame)),true,false);
}

void ABaselineGameMode::ReviewRally(int Steps,double DeltaSeconds)
{
    float From=0,To=ReviewSeconds;
    FParse::Value(FCommandLine::Get(),TEXT("FramesFrom="),From);
    FParse::Value(FCommandLine::Get(),TEXT("FramesTo="),To);
    if (bFilm && Game.Time>From && Game.Time<To) Film(FMath::RoundToInt(Game.Time*60));
    // One line a frame for Scripts/stitch.py: the near player, the ball and who hit last.
    const bool InPlay=Game.State==Tennis::Phase::Incoming || Game.State==Tennis::Phase::Outgoing;
    UE_LOG(LogTemp,Log,TEXT("Track %.4f %.2f %.2f %.2f %.2f %.2f %.2f %.2f %d %d %d %d"),Game.Time,Game.Player.X,Game.Player.Y,
        Game.Velocity.X,Game.Velocity.Y,Game.B.P.X,Game.B.P.Y,Game.B.P.Z,Match.Hits,int(Match.FarReceiving),Game.Side,int(InPlay));
    ++StepsPerFrame[FMath::Min(Steps,8)];
    FrameMs.Add(DeltaSeconds*1000);
    if (Game.Time<=ReviewSeconds) return;
    if (Game.Settings.Athletes && bFilm) WriteCourtAudio();
    if (Lab.Native)
    {
        const bool NearValid=Lab.GraphPassed(Recorded[0]);
        const bool FarValid=OpponentLab.GraphPassed(Recorded[1]);
        if (NearValid && FarValid) { UE_LOG(LogTemp,Display,TEXT("Tennis graph passed")); }
        else { UE_LOG(LogTemp,Error,TEXT("Tennis graph failed")); }
    }
    else if (bLab) Lab.Report(Recorded[0]);
    FrameMs.Sort();
    FString Counts;
    for (int i=0;i<=8;++i)
        if (StepsPerFrame[i]) Counts+=FString::Printf(TEXT(" %d:%d"),i,StepsPerFrame[i]);
    UE_LOG(LogTemp,Display,TEXT("Rally pacing: %d frames, interval median %.2f p95 %.2f max %.2f ms, simulation steps per frame%s"),
        FrameMs.Num(),FrameMs[FrameMs.Num()/2],FrameMs[FrameMs.Num()*95/100],FrameMs.Last(),*Counts);
    UE_LOG(LogTemp,Display,TEXT("Rally playback: longest %d, points %d"),Match.Longest,Match.Played);
    FPlatformMisc::RequestExit(false);
}

void ABaselineGameMode::CalcCamera(float DeltaTime,FMinimalViewInfo& OutResult)
{
    if (!CourtCamera) return Super::CalcCamera(DeltaTime,OutResult);
    CourtCamera->CalcCamera(DeltaTime,OutResult);
    if (Capture || OutResult.Location.X>-Tennis::BackFence) return;
    // Clip the near windscreen while looking through it from behind the baseline.
    const FVector FenceBase(-Tennis::BackFence,OutResult.Location.Y,0);
    OutResult.PerspectiveNearClipPlane=((FenceBase-OutResult.Location)|OutResult.Rotation.Vector())+10.;
}

void ABaselineGameMode::FollowPlayer(double Elapsed)
{
    if (!CourtCamera) return;
    if (bLab && Lab.Close)
    {
        const FVector Eye=Game.Player+FVector(-445,135,180);
        CourtCamera->GetCameraComponent()->SetFieldOfView(60);
        CourtCamera->SetActorLocationAndRotation(Eye,(Game.Player+FVector(0,0,85)-Eye).Rotation());
        return;
    }
    // A critically damped follow keeps a hard first step from shaking the whole court.
    const double Target=(Game.Player.Y+Game.Velocity.Y*Accumulator)*.38;
    if (Game.State==Tennis::Phase::Feeding && Match.Opponent.Swing<=Elapsed)
    {
        bCameraSet=false;
        CameraBack=0;
    }
    constexpr double Stiffness=9;
    const double Offset=bCameraSet ? CameraY-Target : 0.;
    const double Carry=(CameraSpeed+Stiffness*Offset)*Elapsed;
    const double Decay=FMath::Exp(-Stiffness*Elapsed);
    CameraSpeed=bCameraSet ? (CameraSpeed-Stiffness*Carry)*Decay : 0.;
    CameraY=Target+(Offset+Carry)*Decay;
    bCameraSet=true;
    const double Height=Game.B.P.Z;
    const double Lift=FMath::SmoothStep(330.,820.,Height);
    CourtCamera->GetCameraComponent()->SetFieldOfView(60+17*Lift);
    const bool Passed=Game.State==Tennis::Phase::Result ||
        (Game.State==Tennis::Phase::Incoming && Game.Frame>Game.HitFrame && Game.B.P.X<Game.Player.X-70);
    if (!Game.Settings.Athletes && FenceViewPoint!=Game.FeedNumber && Passed && Game.B.P.X<-1360)
    {
        FenceViewPoint=Game.FeedNumber;
        FenceViewSide=Game.B.P.Y<0 ? 1. : -1.;
    }
    if (FenceViewPoint && FenceViewPoint==Game.FeedNumber)
    {
        const FVector Eye(-990,FenceViewSide*800,305);
        const FVector Focus(-1650,Game.B.P.Y*.84,96);
        CourtCamera->SetActorLocationAndRotation(Eye,(Focus-Eye).Rotation());
        return;
    }
    const double Retreat=FMath::Clamp(-Game.Player.X-1240.,0.,Tennis::BackLimit-1240.);
    CameraBack+=(Retreat-CameraBack)*(1.-FMath::Exp(-Elapsed*8));
    CourtCamera->SetActorLocationAndRotation(FVector(-2420-CameraBack,CameraY,825),FRotator(-24.2+3.8*Lift,0,0));
}

void ABaselineHUD::DrawHUD()
{
    Super::DrawHUD();
    const auto* Court=GetWorld()->GetAuthGameMode<ABaselineGameMode>();
    if (!Canvas || !PlayerOwner || !Court || !Court->bCourt) return;
    const auto& Mode=*Court;
    const auto& G = Mode.Game;
    const float W=Canvas->ClipX, H=Canvas->ClipY, S=FMath::Min(W/1280,H/720);
    const FLinearColor Ink(.006,.023,.034,.88), Lime(.73,1,.05), Paper(.95,.98,1);
    const bool Incoming=G.State==Tennis::Phase::Incoming;
    if (!Mode.Capture && Mode.Match.Started)
    {
        FVector Shown=G.B.P+G.B.V*Mode.Accumulator;
        Shown.Z=FMath::Max(Shown.Z,Tennis::BallRadius);
        DrawShadow(Shown);
        const double Turn=G.B.Spin|(FVector::UpVector^G.B.V.GetSafeNormal2D());
        if (G.Settings.Athletes) DrawTrail(Mode,Shown,Turn);
        else if (G.B.V.Size2D()>630 && FMath::Abs(Turn)>70 && (!G.HitFrame || !Incoming || G.ContactIn()>.05))
        {
            FLinearColor Tint=Turn<0 ? FLinearColor(.16,.9,1) : FLinearColor(1,.72,.12);
            const float Weight=FMath::Clamp(float(FMath::Abs(Turn)/220.),.36f,1.f);
            const FVector Center=Project(Shown);
            FVector Last=Center;
            for (int i=1;i<=8;++i)
            {
                const FVector P=Project(Shown-G.B.V*(i*.004*Weight));
                Tint.A=.36f*(1-i/9.f);
                if (FVector::Dist2D(Center,Last)>5*S)
                    DrawLine(Last.X,Last.Y,P.X,P.Y,Tint,(2.f-i*.17f)*S);
                Last=P;
            }
        }
    }
    auto Caption=[&](const FString& Text,FLinearColor Color,float Left,float Top,float Size,bool Center=false)
    {
        auto Font=GEngine->GetMediumFont()->GetLegacySlateFontInfo();
        Font.Size=FMath::RoundToInt(Size*S);
        FCanvasTextItem Item(FVector2D(FMath::RoundToInt(Left),FMath::RoundToInt(Top)),FText::FromString(Text),Font,Color);
        Item.bCentreX=Center;
        Canvas->DrawItem(Item);
    };
    if (Mode.Study)
    {
        const auto& Study=*Mode.Study;
        const float Width=FMath::Min(W/3,(H-80*S)*2/3), Height=Width*1.5f;
        const float X=(W-3*Width)/2, Y=(H-Height)/2;
        const FLinearColor Dark(.006,.016,.025,1);
        DrawRect(Dark,0,0,W,H);
        const TCHAR* Titles[]={TEXT("A    Procedural"),TEXT("B    Unreal skeleton"),TEXT("C    Unreal + foot and hip correction")};
        for (int I=0;I<3;++I)
        {
            float Left=X+Width*I;
            DrawTexture(Study.Panel(I),Left,Y,Width,Height,0,0,1,1,FLinearColor::White,BLEND_Opaque);
            if (I) DrawRect(Dark,Left-S,Y,2*S,Height);
            if (Mode.Capture->ShowControls) Caption(Titles[I],Paper,Left+Width*.5,Y-29*S,15,true);
        }
        if (!Mode.Capture->ShowControls) return;
        DrawRect(Lime,X,Y+Height-3*S,Width*3*Study.Progress,3*S);
        Caption(Mode.Capture->Status(),Lime,X+10*S,Y+Height+11*S,12);
        Caption(TEXT("Space  Pause     S  Speed     C  View     ← →  Seek     ↑ ↓  Step     R  Restart     M  Mark     H  Hide"),
            Paper,X+389*S,Y+Height+11*S,12);
        if (Study.Mark>=0) Caption(FString::Printf(TEXT("Marked  %.2f s"),Study.Mark),Lime,W-X-70*S,Y+Height+11*S,12,true);
        return;
    }
    if (Mode.Capture)
    {
        FVector Ball;
        if (Mode.Capture->Ball(Ball)) DrawShadow(Ball);
        if (!Mode.Capture->ShowControls) return;
        DrawRect(Ink,24*S,24*S,488*S,43*S);
        DrawRect(Lime,24*S,24*S,4*S,43*S);
        Caption(Mode.Capture->Status(),Paper,42*S,36*S,14);
        DrawRect(Ink,0,H-48*S,W,48*S);
        Caption(TEXT("Left / Right   Take        Space   Pause        S   Half speed        C   Camera        R   Restart        Up / Down   Step        H   Hide"),
            Paper,W*.5f,H-32*S,13,true);
        return;
    }
    if (G.Settings.Athletes)
    {
        DrawAthlete(Mode);
        return;
    }
    if (Mode.bLab) Caption(Mode.Lab.Native ? TEXT("MOTION MATCHING    /    C   Camera") : TEXT("MOVEMENT LAB    /    C   Camera"),Lime,42*S,8*S,10);
    if (G.Time<Mode.MarkUntil)
        Caption(TEXT("Playtest marked"),Lime,W*.5f,36*S,14,true);
    const FString Title = Mode.bDrills ? FString(Mode.DrillName()) : Mode.bTrial ?
        FString::Printf(TEXT("PRACTICE  /  %s  /  %s"), Mode.bWatching ? TEXT("Replay") : TEXT("Your turn"),
            Mode.bSlow ? TEXT("0.25x") : TEXT("1x")) : Mode.Match.Score();
    DrawRect(Ink,24*S,24*S,(Mode.bTrial ? 302 : 380)*S,43*S);
    DrawRect(Lime,24*S,24*S,4*S,43*S);
    Caption(Title,Paper,42*S,36*S,14);
    using Tennis::Stroke;
    const auto StrokeName=[](Stroke Shot)
    {
        const TCHAR* Names[]={TEXT("Topspin"),TEXT("Flat"),TEXT("Slice"),TEXT("Lob")};
        return Names[int(Shot)];
    };
    const FLinearColor Amber(1,.48,.08), Mint(.18,1,.61), Coral(1,.27,.19);
    DrawRect(Ink,W-408*S,24*S,384*S,43*S);
    const auto Button=[&](Stroke Shot,const TCHAR* Key,FLinearColor Color,float Offset)
    {
        const float Left=W-(394-Offset)*S;
        const bool Selected=(G.Holding || G.Committed) && Shot==G.Return;
        Caption(Key,Color,Left,36*S,14);
        Caption(StrokeName(Shot),Selected ? Lime : Paper,Left+20*S,36*S,14);
        if (Selected) DrawRect(Color,Left,63*S,60*S,3*S);
    };
    Button(Stroke::Flat,TEXT("A"),Mint,0);
    Button(Stroke::Topspin,TEXT("B"),Coral,80);
    Button(Stroke::Slice,TEXT("X"),FLinearColor(.21,.58,1),198);
    Button(Stroke::Lob,TEXT("Y"),FLinearColor(1,.8,.12),292);
    if (!Mode.Match.Started)
    {
        DrawRect(Ink,W-408*S,68*S,384*S,41*S);
        Caption(TEXT("Keyboard     Space          B                X             Y"),Paper,W-394*S,80*S,12);
    }
    else if (!Mode.bFrozen && G.HitFrame && G.ApexFrame && ((Incoming && G.ContactIn()>0) || G.ShowMark()))
    {
        const int Selected=G.FromApex() < -Tennis::ApexBand ? 0 : G.FromApex()>Tennis::ApexBand ? 2 : 1;
        const TCHAR* Stages[]={TEXT("RISE"),TEXT("APEX"),TEXT("DROP")};
        const TCHAR* Cues[]={TEXT("Step in"),TEXT("Settle"),TEXT("Back up")};
        DrawRect(Ink,W-408*S,68*S,384*S,47*S);
        for (int i=0;i<3;++i)
        {
            const float Left=W-(408-128*i)*S;
            const bool Active=Selected==i;
            if (Active) DrawRect(Mint,Left+4*S,68*S,120*S,3*S);
            Caption(Stages[i],Active ? Mint : Paper,Left+64*S,75*S,12,true);
            const FString Detail=Active && (G.Holding || G.ShowMark()) ?
                FString::Printf(TEXT("%.0f cm"),G.Contact.Z) : FString(Cues[i]);
            Caption(Detail,Active ? Mint : FLinearColor(.53,.65,.70),Left+64*S,93*S,11,true);
        }
    }
    if (Incoming && Mode.Match.Hits)
    {
        DrawRect(Ink,24*S,68*S,200*S,32*S);
        Caption(FString::Printf(TEXT("CPU    %s    %.0f km/h"),StrokeName(Mode.Match.Opponent.Return),
            Mode.Match.Opponent.Pace),Paper,42*S,76*S,12);
    }
    if (Mode.bFrozen)
    {
        DrawSettings(Mode);
        return;
    }
    if (Mode.bTrial || (Mode.bGuides && G.State==Tennis::Phase::Outgoing)) DrawReview(Mode);
    if (Mode.bReview) return;
    if (Mode.bGuides)
    {
        const FVector Root=Project(G.Player), Motion=Project(G.Player+G.Velocity*.28);
        DrawLine(Root.X,Root.Y,Motion.X,Motion.Y,Lime,3*S);
        DrawRect(Ink,24*S,104*S,320*S,58*S);
        Caption(FString::Printf(TEXT("%.1f m/s   Balance %.0f%%"),
            G.Velocity.Size2D()*.01,G.Balance*100),Paper,35*S,111*S,13);
        Caption(FString::Printf(TEXT("Contact %.0f cm    Run %.1f m/s"),
            G.ContactHeight,G.SpeedAtHit*.01),Paper,35*S,136*S,13);
        if (G.State==Tennis::Phase::Incoming && G.Path.IsValidIndex(G.HitFrame))
        {
            for (int i=G.Frame;i<G.HitFrame;i+=10)
            {
                const FVector Point=Project(G.Path[i]);
                DrawRect(Paper,Point.X,Point.Y,3*S,3*S);
            }
            for (const FVector& Point : {G.Setup,G.Contact,G.Path[G.FirstBounce]})
            {
                const FVector P=Project(Point);
                DrawLine(P.X-7*S,P.Y,P.X+7*S,P.Y,Lime,2*S);
                DrawLine(P.X,P.Y-7*S,P.X,P.Y+7*S,Lime,2*S);
            }
        }
    }
    const auto Ring=[&](FVector Ground,double Radius,FLinearColor Color,bool Dashed=false)
    {
        for (int i=0;i<40;i+=Dashed ? 2 : 1)
        {
            auto Point=[&](int Index)
            {
                const double A=PI*Index/20;
                return Project(Ground+FVector(FMath::Cos(A),FMath::Sin(A),0)*Radius);
            };
            const FVector A=Point(i), B=Point(i+1);
            DrawLine(A.X,A.Y,B.X,B.Y,Color,1.75*S);
        }
    };
    if (G.Holding) Ring(G.Target(),33,Lime);
    if (Mode.Match.Started && !Mode.bTrial && !Mode.bDrills && Mode.CanRetry())
    {
        DrawRect(Ink,24*S,H-54*S,300*S,32*S);
        Caption(TEXT("R   Retry ball     T   Replay     P   Assists"),Paper,36*S,H-46*S,12);
    }
    if (Incoming && G.FirstBounce && G.Frame<G.FirstBounce)
        Ring(G.Path[G.FirstBounce],18,FLinearColor(1,1,1,.8),true);
    const float X=W*.5f, Y=H-52*S;
    const bool Locked=G.ShowMark();
    const bool BarVisible=G.ShowBar() && (!Incoming || G.ContactIn()>0 || G.Holding);
    const TCHAR* Wing=G.Side>0 ? TEXT("Forehand") : TEXT("Backhand");
    FString Label;
    FLinearColor Accent=Paper;
    if (!Mode.Match.Started)
    {
        Label=TEXT("A / Enter   Start rally      Stick / WASD   Move");
        Caption(TEXT("G   Guides     P   Shot assists     R   Retry"),Paper,X,36*S,12,true);
    }
    else if (Locked)
    {
        const int Ms=FMath::RoundToInt(G.Error*1000);
        const FString Timing=G.Controlled ? FString(TEXT("Held")) : Ms ? FString::Printf(TEXT("%d ms %s"),FMath::Abs(Ms),Ms<0 ? TEXT("early") : TEXT("late")) : TEXT("On time");
        Label=FString::Printf(TEXT("%s  %s   /   %s"),Wing,StrokeName(G.Return),*Timing);
        if (Incoming && !G.MissReason.IsEmpty()) Label+=TEXT("   /   Missed window");
        else if (!Incoming && !G.Feedback.IsEmpty())
        {
            Label+=TEXT("   /   ")+G.Feedback;
            if (G.Pace>0) Label+=FString::Printf(TEXT("   %.0f km/h"),G.Pace);
        }
    }
    else if (Incoming && G.Holding && G.ContactIn()<=0)
    {
        Accent=Amber;
        Label=FString::Printf(TEXT("%s  %s   /   Release now"),Wing,StrokeName(G.Return));
    }
    else if (Incoming && BarVisible)
    {
        Tennis::Practice Preview=G;
        if (!G.Holding && !G.Committed) Preview.Press(G.Return,G.PreviousStick);
        const FVector Reach=Preview.ProjectReach();
        const bool Reachable=!Preview.OutsideStrikeZone(Reach);
        const bool Set=Reachable && FVector::Dist2D(Preview.Contact-Preview.Setup,Reach)<26;
        const FVector Gap=Preview.Setup-G.Player;
        const TCHAR* Move=FMath::Abs(Gap.X)>FMath::Abs(Gap.Y) ?
            (Gap.X>0 ? TEXT("Move forward") : TEXT("Move back")) :
            (Gap.Y>0 ? TEXT("Move right") : TEXT("Move left"));
        Accent=Set ? Mint : Reachable ? Amber : Coral;
        if (Gap.Size2D()>35) Ring(Preview.Setup,28,Accent,true);
        if (G.Holding)
        {
            const TCHAR* Read=Set ? TEXT("Set") : !Reachable ? TEXT("Out of reach") :
                (Reach.Y*G.Side<70 ? TEXT("Jammed") : TEXT("Stretch"));
            Label=FString::Printf(TEXT("%s  %s   /   %s   /   %.0f%%   /   %s"),
                Wing,StrokeName(G.Return),Read,100*G.Charge,
                G.Settings.Help.Automatic ? TEXT("Hold or release in green") : TEXT("Release in green"));
        }
        else Label=FString::Printf(TEXT("%s    /    %s"),Preview.Side>0 ? TEXT("Forehand") : TEXT("Backhand"),
            Set ? TEXT("Hold a shot to aim") : Reachable ? TEXT("In reach   /   Step closer for power") : Move);
    }
    else if (Incoming) Label=TEXT("Ball passing");
    else
    {
        Label=G.Feedback;
        if (G.Pace>0) Label+=FString::Printf(TEXT("      %.0f km/h     /     Recover"),G.Pace);
    }
    DrawRect(Ink,X-260*S,Y-11*S,520*S,52*S);
    Caption(Label,Accent,X,Y+(BarVisible ? -5 : 4)*S,13,true);
    if (BarVisible)
    {
        const float Bar=X-152*S;
        const float Center=Bar+304*S*Tennis::ReleaseCenter;
        Caption(TEXT("EARLY"),Paper,X-199*S,Y+15*S,10,true);
        Caption(TEXT("LATE"),Paper,X+199*S,Y+15*S,10,true);
        DrawRect(Paper,Bar,Y+21*S,304*S,4*S);
        DrawRect(FLinearColor(.07,.88,.27),Center-304*G.GreenTime()*S,Y+18*S,608*G.GreenTime()*S,10*S);
        DrawRect(Ink,Center-S,Y+18*S,2*S,10*S);
        const float Needle=Bar+304*S*FMath::Clamp(Tennis::ReleaseCenter+G.ReleaseMark(),0.,1.);
        DrawRect(Ink,Needle-3.5*S,Y+12*S,7*S,22*S);
        const FLinearColor Mark=Locked && !G.InGreen() ? FLinearColor(1,.39,.06) : Lime;
        DrawRect(Mark,Needle-2*S,Y+13*S,4*S,20*S);
    }
    if (G.Holding) DrawRect(G.Charge>=1 ? Lime : Amber,X-260*S,Y-11*S,520*S*G.Charge,3*S);
}
