#include "BaselineGameMode.h"
#include "ArmControl.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/Font.h"
#include "CanvasItem.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"
#include "Modules/ModuleManager.h"
#include "Athlete.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Components/AudioComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "EngineUtils.h"
#include "Materials/MaterialInterface.h"
#include "ProceduralMeshComponent.h"
#include "Sound/SoundWaveProcedural.h"
#include "UnrealClient.h"
#include "Misc/FileHelper.h"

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
    ImpactSound = CreateDefaultSubobject<UAudioComponent>(TEXT("CourtSound"));
    ImpactSound->bAutoActivate = false;
    AthleteMesh->SetupAttachment(RootComponent);
    AthleteMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    AthleteMesh->SetCastShadow(true);
    static ConstructorHelpers::FObjectFinder<UMaterialInterface> Kit(TEXT("/Game/Player/M_Player"));
    AthleteMesh->SetMaterial(0,Kit.Object);
}

void ABaselineGameMode::BeginPlay()
{
    Super::BeginPlay();
    bDrill = GetWorld()->GetMapName().EndsWith(TEXT("California"));
    if (!bDrill) return;
    SetActorHiddenInGame(false);
    bCheck = FParse::Param(FCommandLine::Get(),TEXT("BaselineCheck"));
    if (FParse::Param(FCommandLine::Get(),TEXT("Technique"))) ReviewFrame=0;
    bRally=FParse::Param(FCommandLine::Get(),TEXT("Rally"));
    bDemo=FParse::Param(FCommandLine::Get(),TEXT("RallyCheck"));
    bContinuous=bDemo && FParse::Param(FCommandLine::Get(),TEXT("Continuous"));
    bPreviousMotion=FParse::Param(FCommandLine::Get(),TEXT("PreviousMotion"));
    bAllowStep=!FParse::Param(FCommandLine::Get(),TEXT("OpenStance"));
    FString Take;
    if (bRally && bDemo && FParse::Value(FCommandLine::Get(),TEXT("FootworkStudy="),Take))
    {
        bGripCamera=FParse::Param(FCommandLine::Get(),TEXT("GripCamera"));
        bCourtLevel=FParse::Param(FCommandLine::Get(),TEXT("CourtLevel"));
        const FString Root=FPaths::ProjectSavedDir()/TEXT("Footwork");
        StudyFolder=Root/(Take+(bGripCamera ? TEXT("-grip") : bCourtLevel ? TEXT("-court") : TEXT("-rally")));
        if (Take!=TEXT("A") && (!FFileHelper::LoadFileToStringArray(StudyTrack,*(Root/(Take+TEXT(".csv")))) || StudyTrack.Num()!=180))
        {
            UE_LOG(LogTemp,Error,TEXT("Missing or incomplete footwork track %s"),*Take);
            FPlatformMisc::RequestExit(false);
            return;
        }
    }
    FString AuditFolder;
    FParse::Value(FCommandLine::Get(),TEXT("AuditFolder="),AuditFolder);
    bool ValidFolder=!AuditFolder.IsEmpty();
    for (TCHAR Ch:AuditFolder) ValidFolder &= FChar::IsAlnum(Ch) || Ch=='-' || Ch=='_';
    if (!ValidFolder) AuditFolder=TEXT("Library");
    int32 Seed;
    Match.Mixed=FParse::Param(FCommandLine::Get(),TEXT("MixFeeds"));
    Match.CourtPace=FParse::Param(FCommandLine::Get(),TEXT("CourtPace"));
    if (FParse::Param(FCommandLine::Get(),TEXT("Competitive"))) Match.Level=1;
    if (FParse::Value(FCommandLine::Get(),TEXT("RallySeed="),Seed)) Match.Random.Initialize(Seed);
    if (bDemo)
    {
        FParse::Value(FCommandLine::Get(),TEXT("ReviewSeconds="),ReviewSeconds);
        ReviewSeconds=FMath::Clamp(ReviewSeconds,3.,600.);
        FilmFolder=FPaths::ProjectSavedDir()/TEXT("Frames");
        if (FParse::Param(FCommandLine::Get(),TEXT("StudyFrames")))
            FilmFolder=FPaths::ProjectSavedDir()/AuditFolder/TEXT("Frames");
        if (!FParse::Param(FCommandLine::Get(),TEXT("nullrhi"))) IFileManager::Get().MakeDirectory(*FilmFolder,true);
    }
    if (bRally && bDemo && FParse::Param(FCommandLine::Get(),TEXT("DriveReview")))
    {
        bLibrary=FParse::Param(FCommandLine::Get(),TEXT("Library"));
        bCourtLevel=FParse::Param(FCommandLine::Get(),TEXT("CourtLevel"));
        DriveFolder=bLibrary ? FPaths::ProjectSavedDir()/AuditFolder :
            FPaths::ProjectSavedDir()/TEXT("Drives")/(bCourtLevel ? TEXT("court") : TEXT("rear"));
        IFileManager::Get().MakeDirectory(*DriveFolder,true);
    }
    if (ReviewFrame<0 || FParse::Param(FCommandLine::Get(),TEXT("Rig"))) InitRig();
    bFixedFrames=(bCheck || bDemo) && !FParse::Param(FCommandLine::Get(),TEXT("RealTime"));
    if (ReviewFrame<0)
    {
        const FString Folder=FPaths::ProjectSavedDir()/TEXT("Playtests");
        IFileManager::Get().MakeDirectory(*Folder,true);
        PlaytestFile=Folder/FString::Printf(TEXT("%s-%s-%s.jsonl"),
            bDemo || bCheck ? TEXT("auto") : bRally ? TEXT("rally") : TEXT("drill"),
            *FDateTime::Now().ToString(TEXT("%Y%m%d-%H%M%S")),*FGuid::NewGuid().ToString().Left(6));
        UE_LOG(LogTemp,Display,TEXT("Playtest: %s"),*PlaytestFile);
    }
    if (bRally)
    {
        bHybrid=true;
        FarMesh=NewObject<UProceduralMeshComponent>(this);
        FarMesh->SetupAttachment(RootComponent);
        FarMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        FarMesh->SetMaterial(0,AthleteMesh->GetMaterial(0));
        FarMesh->SetRelativeRotation(FRotator(0,180,0));
        FarMesh->RegisterComponent();
        if (Rig)
        {
            FarRig=CreateAthlete(Rig->GetSkeletalMeshAsset(),true);
        }
        bLiveMotion=Rig && StudyFolder.IsEmpty() && !FParse::Param(FCommandLine::Get(),TEXT("LegacyPose"));
        if (bLiveMotion)
        {
            const bool Baseline=bPreviousMotion || FParse::Param(FCommandLine::Get(),TEXT("BaselineMotion"));
            const bool Raw=FParse::Param(FCommandLine::Get(),TEXT("RawCapture"));
            if (!Baseline)
            {
                Performance[0].Raw=Performance[1].Raw=Raw;
                if (!Strokes.Load()) UE_LOG(LogTemp,Error,TEXT("Invalid or missing groundstroke pack"));
                Motion[0].Adaptive=Motion[1].Adaptive=Strokes.Clips.Num()>0 && !Raw;
                Motion[0].Athletic=Motion[1].Athletic=Motion[0].Adaptive && !FParse::Param(FCommandLine::Get(),TEXT("ClassicSteps"));
                if (Motion[0].Athletic && !FParse::Param(FCommandLine::Get(),TEXT("CodeSteps")))
                {
                    if (Footage.Load()) Motion[0].Footage=Motion[1].Footage=&Footage;
                    else UE_LOG(LogTemp,Error,TEXT("Missing or invalid court step pack"));
                }
            }
            SetHuman(!FParse::Param(FCommandLine::Get(),TEXT("Mannequin")));
            if (bHuman && bDemo && (bLibrary || FParse::Param(FCommandLine::Get(),TEXT("ExportMotion"))))
            {
                const FString Folder=FPaths::ProjectSavedDir()/AuditFolder;
                IFileManager::Get().MakeDirectory(*Folder,true);
                const FString Name=!bLibrary ? TEXT("rally") : FParse::Param(FCommandLine::Get(),TEXT("TimingReview")) ?
                    TEXT("timing") : FParse::Param(FCommandLine::Get(),TEXT("Challenge")) ? TEXT("challenge") : TEXT("catalog");
                const FString Path=Folder/(Name+(bPreviousMotion ? TEXT("-previous.bin") : bAllowStep ? TEXT(".bin") : TEXT("-open.bin")));
                PoseStream.Reset(IFileManager::Get().CreateFileWriter(*Path));
                if (!PoseStream) UE_LOG(LogTemp,Error,TEXT("Cannot create %s"),*Path);
            }
        }
        if (!bLiveMotion) for (int i=0;i<4;++i) LoadTrack(i,Tracks[i]);
        if (bDemo) Match.Start(Game);
    }
    if (bCheck)
    {
        const bool Valid=Tennis::CheckPractice();
        UE_LOG(LogTemp,Display,TEXT("Rally simulation: %s"),Tennis::CheckRally() ? TEXT("passed") : TEXT("failed"));
        UE_LOG(LogTemp,Display,TEXT("Practice simulation: %s"),Valid ? TEXT("passed") : TEXT("failed"));
        UE_LOG(LogTemp,Display,TEXT("Movement simulation: %s"),Tennis::CheckMovement() ? TEXT("passed") : TEXT("failed"));
        UE_LOG(LogTemp,Display,TEXT("Stress simulation: %s"),Tennis::CheckStress() ? TEXT("passed") : TEXT("failed"));
    }
    for (TActorIterator<ACameraActor> It(GetWorld()); It; ++It)
    {
        if (It->GetAutoActivatePlayerIndex()!=0) continue;
        CourtCamera = *It;
        CourtCamera->GetCameraComponent()->SetFieldOfView(bRally ? 60 : 56);
        auto& Settings = CourtCamera->GetCameraComponent()->PostProcessSettings;
        Settings.bOverride_AutoExposureBias = true;
        Settings.AutoExposureBias = -.85f;
        Settings.bOverride_MotionBlurAmount = true;
        Settings.MotionBlurAmount = .12f;
        GetWorld()->GetFirstPlayerController()->SetViewTarget(CourtCamera);
        break;
    }
    UE_LOG(LogTemp,Display,TEXT("Baseline: practice camera %s"),*GetNameSafe(CourtCamera));
}

void ABaselineGameMode::PlayImpact(Tennis::Event Event)
{
    const bool Hit = Event==Tennis::Event::Hit;
    if (Hit && (!bRally || Match.FarReceiving))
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
    if (ReviewFrame>=0)
    {
        CaptureTechnique();
        return;
    }
    auto Pressed = [PC](FKey A,FKey B) {return PC->WasInputKeyJustPressed(A)||PC->WasInputKeyJustPressed(B);};
    if (Pressed(EKeys::Gamepad_Special_Right,EKeys::P))
    {
        bFrozen=!bFrozen;
        Record(bFrozen ? TEXT("pause") : TEXT("resume"),false,{});
    }
    if (bFrozen)
    {
        const int Rows=int(Tennis::Setting::Count)+int(bRally);
        if (Pressed(EKeys::Gamepad_DPad_Up,EKeys::Up)) Selection=(Selection+Rows-1)%Rows;
        if (Pressed(EKeys::Gamepad_DPad_Down,EKeys::Down)) Selection=(Selection+1)%Rows;
        const int Delta=int(Pressed(EKeys::Gamepad_DPad_Right,EKeys::Right))-int(Pressed(EKeys::Gamepad_DPad_Left,EKeys::Left));
        if (Delta && bRally && Selection==0) Match.Level=1-Match.Level;
        else if (Delta) Game.Settings.Change(Tennis::Setting(Selection-int(bRally)),Delta);
        return;
    }
    FVector Stick(PC->GetInputAnalogKeyState(EKeys::Gamepad_LeftY),
                  PC->GetInputAnalogKeyState(EKeys::Gamepad_LeftX),0);
    Stick.X += int(PC->IsInputKeyDown(EKeys::W))-int(PC->IsInputKeyDown(EKeys::S));
    Stick.Y += int(PC->IsInputKeyDown(EKeys::D))-int(PC->IsInputKeyDown(EKeys::A));
    Stick = Stick.Size()<.14 ? FVector::ZeroVector : Stick.GetClampedToMaxSize(1.);
    if (!DriveFolder.IsEmpty()) Stick=ReviewInput();
    else if (bCheck)
    {
        CheckFrame();
        Stick = Game.Time>7.55 && Game.Time<8.1 ? FVector(0,1,0) : FVector::ZeroVector;
    }
    else
    {
        if (Pressed(EKeys::Gamepad_FaceButton_Left,EKeys::X))
        {
            if (!bRally) Game.Toggle();
            else if (!Match.Started) Match.Start(Game);
        }
        if (Pressed(EKeys::Gamepad_FaceButton_Top,EKeys::Y)) bGuides=!bGuides;
        if (Pressed(EKeys::Gamepad_DPad_Down,EKeys::M))
        {
            Record(TEXT("mark"),Match.FarReceiving,Stick);
            MarkUntil=Game.Time+.9;
        }
        if (bLiveMotion && !bDemo && Pressed(EKeys::Gamepad_LeftShoulder,EKeys::H))
            SetHuman(!bHuman);
        if (Rig && Pressed(EKeys::Gamepad_RightShoulder,EKeys::R))
        {
            Rig->SetVisibility(!Rig->GetVisibleFlag());
            if (FarRig) FarRig->SetVisibility(Rig->GetVisibleFlag());
            if (FarMesh) FarMesh->ClearAllMeshSections();
            AthleteMesh->ClearAllMeshSections();
        }
        if (Pressed(EKeys::Gamepad_FaceButton_Right,EKeys::B))
            Game.Settings.Change(Tennis::Setting::Return,1);
        if (Game.Swing>.8) Game.Return=Tennis::Stroke(Game.Settings.Get(Tennis::Setting::Return));
        if ((!bRally || Match.Started) && Pressed(EKeys::Gamepad_FaceButton_Bottom,EKeys::SpaceBar))
        {
            Game.Press();
            Record(Game.Holding ? TEXT("load") : TEXT("ignoredPress"),false,Stick);
        }
        if (!bDemo && !PC->IsInputKeyDown(EKeys::Gamepad_FaceButton_Bottom) && !PC->IsInputKeyDown(EKeys::SpaceBar))
        {
            if (Game.Holding)
            {
                Game.Release();
                Record(TEXT("release"),false,Stick);
            }
        }
    }
    const double Start=bCheck ? FPlatformTime::Seconds() : 0;
    const double Elapsed=bFixedFrames ? 1./60 : FMath::Min(DeltaSeconds,.08f);
    Accumulator += Elapsed;
    int Steps=0;
    while (Accumulator>=Tennis::Step)
    {
        Accumulator -= Tennis::Step;
        ++Steps;
        const auto Event = PlayStep(Stick);
        if (bLiveMotion)
        {
            const double LastPhase=Motion[0].Frame;
            Motion[0].Advance(Game,Match.Opponent,Game.FeedNumber,bAllowStep,bPreviousMotion);
            Motion[1].Advance(Match.Opponent,Game,Game.FeedNumber,bAllowStep,bPreviousMotion);
            if (Strokes.Clips.Num())
            {
                Performance[0].Advance(Strokes,Motion[0],Game,Game.FeedNumber);
                Performance[1].Advance(Strokes,Motion[1],Match.Opponent,Game.FeedNumber);
                static const bool TimingReview=FParse::Param(FCommandLine::Get(),TEXT("TimingReview"));
                if (TimingReview && !Match.FarReceiving && Game.State==Tennis::Phase::Incoming)
                    UE_LOG(LogTemp,Display,TEXT("TimingPhase %d %d %d %.5f %.5f %.5f %d %d"),
                        Game.FeedNumber,Game.Frame,Game.HitFrame,Motion[0].Frame,Motion[0].Frame-LastPhase,
                        Performance[0].Influence,int(Game.Holding),int(Game.Committed));
            }
        }
        if (Event!=Tennis::Event::None)
        {
            PlayImpact(Event);
            if (Event==Tennis::Event::Hit)
            {
                const bool Far=bRally && !Match.FarReceiving;
                const auto& Hitter=Far ? Match.Opponent : Game;
                Tennis::Pose P(Hitter);
                if (bLiveMotion)
                {
                    if (Performance[int(Far)].Current) P=*Performance[int(Far)].Current;
                    else Motion[int(Far)].Apply(Hitter,P);
                    if (bDemo)
                        UE_LOG(LogTemp,Display,TEXT("Impact %d %d %d %.5f %.5f %.5f %.5f %.5f %.5f %.5f %.5f %.5f"),
                            Evaluations[int(Far)]+1,int(Far),Game.FeedNumber,Hitter.Contact.X,Hitter.Contact.Y,Hitter.Contact.Z,
                            P.Racket.X,P.Racket.Y,P.Racket.Z,P.Face.X,P.Face.Y,P.Face.Z);
                }
                UE_LOG(LogTemp,Display,TEXT("Baseline: %.0f km/h, strings %.2f cm from centre"),
                    Hitter.Pace,FVector::Dist(Hitter.B.P,P.Racket));
            }
        }
    }
    if (SoundUntil>0 && Game.Time>=SoundUntil)
    {
        ImpactSound->Stop();
        SoundUntil=0;
    }
    const double AfterSim=bCheck ? FPlatformTime::Seconds() : 0;
    if (bRally)
    {
        DrawRallyPlayer(false);
        DrawRallyPlayer(true);
        if (!DriveFolder.IsEmpty()) ReviewDrive();
        else if (!StudyFolder.IsEmpty())
        {
            const int Frame=FMath::RoundToInt32(Game.Time*60);
            if (Frame>=285 && Frame<465)
                FScreenshotRequest::RequestScreenshot(FPaths::ConvertRelativePathToFull(StudyFolder/
                    FString::Printf(TEXT("%03d.png"),Frame)),true,false);
            if (Frame==466) FPlatformMisc::RequestExit(false);
        }
        else if (bDemo)
        {
            constexpr double Times[]={.65,1.35,2.15,3.4,5.3,7.5,10.,13.,16.};
            float From=1.43f,To=1.83f;
            const bool Window=FParse::Value(FCommandLine::Get(),TEXT("FramesFrom="),From) &&
                FParse::Value(FCommandLine::Get(),TEXT("FramesTo="),To);
            if ((Window || FParse::Param(FCommandLine::Get(),TEXT("SwingFrames"))) && Game.Time>From && Game.Time<To)
                FScreenshotRequest::RequestScreenshot(FPaths::ConvertRelativePathToFull((Window ? FilmFolder : FPaths::ProjectSavedDir())/
                    FString::Printf(TEXT("%s%d.png"),Window ? TEXT("Frame") : TEXT("Swing"),FMath::RoundToInt32(Game.Time*60))),true,false);
            else if (CheckStage<UE_ARRAY_COUNT(Times) && Game.Time>=Times[CheckStage])
                FScreenshotRequest::RequestScreenshot(FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()/
                    FString::Printf(TEXT("Rally%d.png"),CheckStage++)),true,false);
            ++StepsPerFrame[FMath::Min(Steps,8)];
            FrameMs.Add(DeltaSeconds*1000);
            if (Game.Time>ReviewSeconds)
            {
                PoseStream.Reset();
                FrameMs.Sort();
                FString Counts;
                for (int i=0;i<=8;++i)
                    if (StepsPerFrame[i]) Counts+=FString::Printf(TEXT(" %d:%d"),i,StepsPerFrame[i]);
                UE_LOG(LogTemp,Display,TEXT("Rally pacing: %d frames, interval median %.2f p95 %.2f max %.2f ms, simulation steps per frame%s"),
                    FrameMs.Num(),FrameMs[FrameMs.Num()/2],FrameMs[FrameMs.Num()*95/100],FrameMs.Last(),*Counts);
                UE_LOG(LogTemp,Display,TEXT("Rally playback: longest %d, points %d"),Match.Longest,Match.Played);
                FPlatformMisc::RequestExit(false);
            }
        }
    }
    else DrawAthlete(Tennis::Pose(Game,Accumulator));
    if (bCheck && Game.Time>.45)
    {
        const double AfterPose=FPlatformTime::Seconds();
        SimulationMs.Add((AfterSim-Start)*1000);
        PoseMs.Add((AfterPose-AfterSim)*1000);
        FrameMs.Add(DeltaSeconds*1000);
    }
    if (!DriveFolder.IsEmpty()) return;
    if (CourtCamera && bGripCamera)
    {
        const FVector Focus=AthleteMesh->GetComponentTransform().TransformPosition(FVector(9,0,0));
        const FVector Offset(38,125,50);
        CourtCamera->SetActorLocationAndRotation(Focus+Offset,(-Offset).Rotation());
        CourtCamera->GetCameraComponent()->SetFieldOfView(38);
    }
    else if (CourtCamera && bCourtLevel)
    {
        const FVector Eye(-900,620,134);
        CourtCamera->SetActorLocationAndRotation(Eye,(FVector(-1220,80,90)-Eye).Rotation());
        CourtCamera->GetCameraComponent()->SetFieldOfView(58);
    }
    else if (CourtCamera)
    {
        // A critically damped follow keeps a hard first step from shaking the whole court.
        const double Target=(Game.Player.Y+Game.Velocity.Y*Accumulator)*.38;
        constexpr double Stiffness=9;
        const double Offset=bCameraSet ? CameraY-Target : 0.;
        const double Carry=(CameraSpeed+Stiffness*Offset)*Elapsed;
        const double Decay=FMath::Exp(-Stiffness*Elapsed);
        CameraSpeed=bCameraSet ? (CameraSpeed-Stiffness*Carry)*Decay : 0.;
        CameraY=Target+(Offset+Carry)*Decay;
        bCameraSet=true;
        CourtCamera->SetActorLocation(FVector(-2380,CameraY,825));
        // Track sideways without rotating subpixel service lines through the pixel grid.
        CourtCamera->SetActorRotation(FRotator(bRally ? -24.2 : -24.9,0,0));
    }
}

void ABaselineGameMode::CaptureTechnique()
{
    constexpr int Frames=60;
    const bool Timing=FParse::Param(FCommandLine::Get(),TEXT("Timing"));
    const bool Capture=FParse::Param(FCommandLine::Get(),TEXT("CapturePose"));
    const bool Compare=FParse::Param(FCommandLine::Get(),TEXT("HybridReview"));
    const int Take=ReviewFrame/Frames, Frame=ReviewFrame%Frames;
    bHybrid=Compare && Take>=16;
    const int Clip=bHybrid ? (Take%4)*2+1 : Capture ? Take%8 : Timing ? 2*Take+1 : Take;
    struct Example { int Wing,Spin,StartY,MoveTicks,PrepareTicks; };
    constexpr Example Examples[]={
        {2,0,28,0,209}, {2,2,-32,0,182}, {2,0,80,0,111}, {1,0,-180,60,151}
    };
    if (Capture ? Take>=(Compare ? 24 : 16) : Clip>=8)
    {
        FPlatformMisc::RequestExit(false);
        return;
    }
    const auto Example=Examples[Clip/2];
    if (!Frame)
    {
        Game=Tennis::Practice{};
        Game.StepIn=Clip%2 ? 1 : .45;
        if (Rig)
        {
            Game.StepIn=1;
            Rig->SetVisibility(Capture || Clip%2!=0);
            AthleteMesh->ClearAllMeshSections();
        }
        Game.Settings={{Example.Wing,0,Example.Spin,0,0,0,0,0}};
        Game.Player.Y=Example.StartY;
        for (auto& Foot : Game.Feet) Foot.At.Y+=Example.StartY;
        Game.Feed();
        CourtCamera->SetActorLocation(FVector(-1810,Example.MoveTicks ? -55 : 0,146));
        CourtCamera->SetActorRotation(FRotator(-5,0,0));
        CourtCamera->GetCameraComponent()->SetFieldOfView(48);
        if (Capture)
        {
            if (!LoadTrack(Clip/2,MotionFrames))
            {
                UE_LOG(LogTemp,Error,TEXT("Missing or invalid clip %d"),Clip/2);
                FPlatformMisc::RequestExit(false);
                return;
            }
            if (bHybrid ? Take>=20 : Take>=8)
            {
                CourtCamera->SetActorLocation(FVector(-1230,Clip/2==3 ? 545 : -545,140));
                CourtCamera->SetActorRotation(FRotator(-5,Clip/2==3 ? -90 : 90,0));
            }
        }
    }
    const int Steps=Frame ? 8 : Game.HitFrame-240;
    for (int i=0;i<Steps;++i)
    {
        const int UntilPress=Game.HitFrame-Example.PrepareTicks-Game.Frame;
        if (Game.State==Tennis::Phase::Incoming && UntilPress==0) Game.Press();
        if (Game.Holding && Game.ReleaseIn<=0) Game.Release();
        Game.Tick(UntilPress>0 && UntilPress<=Example.MoveTicks ? FVector(0,1,0) : FVector::ZeroVector);
    }
    Tennis::Pose Body(Game);
    if (Capture && Clip%2) ApplyMotion(Body,Frame);
    if (bHybrid) Body.TransferWeight(Game);
    DrawAthlete(Body);
    UE_LOG(LogTemp,Display,TEXT("Technique %d %d: hip %.1f %.1f %.1f turn %.1f feet %.1f %.1f gap %.1f pace %.1f"),
        Clip,Frame,Body.Hip.X,Body.Hip.Y,Body.Hip.Z,Body.Turn,Game.Feet[0].At.Z,Game.Feet[1].At.Z,
        FVector::Dist(Body.Racket,Game.B.P),Game.Pace);
    const TCHAR* Folder=Compare ? TEXT("Hybrid") : Capture ? TEXT("Capture") : Timing ? TEXT("Timing") : Rig ? TEXT("Rig") : TEXT("Technique");
    if (!FParse::Param(FCommandLine::Get(),TEXT("AuditOnly")))
        FScreenshotRequest::RequestScreenshot(FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()/
            FString::Printf(TEXT("%s/u%d-%02d.png"),Folder,Capture ? Take : Clip,Frame)),true,false);
    ++ReviewFrame;
}

void ABaselineGameMode::CheckFrame()
{
    if (Game.Time>.6 && !Game.Automatic) Game.Toggle();
    if (Game.State==Tennis::Phase::Incoming && Game.Frame>=84 && Game.Frame<88) Game.Press();
    if (Game.Holding && Game.ReleaseIn<.008) Game.Release();
    bGuides=Game.Time>4 && Game.Time<6.8;
    constexpr double Frames[] = {.48,1.75,2.17,2.47,5.5,6.1,8.05};
    if (!FParse::Param(FCommandLine::Get(),TEXT("NoPracticeShots")) &&
        CheckStage<UE_ARRAY_COUNT(Frames) && Game.Time>=Frames[CheckStage])
    {
        FScreenshotRequest::RequestScreenshot(FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()/
            FString::Printf(TEXT("Practice%d.png"),CheckStage++)),true,false);
    }
    if (Game.Time>8.5)
    {
        auto Report=[](const TCHAR* Name,TArray<double>& Values)
        {
            Values.Sort();
            UE_LOG(LogTemp,Display,TEXT("Drill profile %s: %d frames, median %.4f p95 %.4f max %.4f ms"),
                Name,Values.Num(),Values[Values.Num()/2],Values[Values.Num()*95/100],Values.Last());
        };
        Report(TEXT("simulation"),SimulationMs);
        Report(TEXT("pose"),PoseMs);
        Report(TEXT("frame interval"),FrameMs);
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
    const bool Review=FParse::Param(FCommandLine::Get(),TEXT("Technique"));
    const bool Incoming=G.State==Tennis::Phase::Incoming;
    if (Incoming || G.State==Tennis::Phase::Outgoing || (G.Landed && G.B.P.X<1820))
    {
        FVector Shown=G.B.P+G.B.V*Mode.Accumulator;
        Shown.Z=FMath::Max(Shown.Z,Tennis::BallRadius);
        DrawBall(Shown);
    }
    if (Review || (Mode.IsFootworkStudy() && !FParse::Param(FCommandLine::Get(),TEXT("TimingReview")))) return;
    auto Caption=[&](const FString& Text,FLinearColor Color,float Left,float Top,float Size,bool Center=false)
    {
        auto Font=GEngine->GetMediumFont()->GetLegacySlateFontInfo();
        Font.Size=FMath::RoundToInt(Size*S);
        FCanvasTextItem Item(FVector2D(FMath::RoundToInt(Left),FMath::RoundToInt(Top)),FText::FromString(Text),Font,Color);
        Item.bCentreX=Center;
        Canvas->DrawItem(Item);
    };
    if (G.Time<Mode.MarkUntil)
        Caption(TEXT("Playtest marked"),Lime,W*.5f,36*S,14,true);
    const FString Title = Mode.bRally ? Mode.Match.Score() : G.Automatic ? FString::Printf(TEXT("%s     %d / %d in     |     X   Stop feeds"),
            G.Side>0 ? TEXT("FOREHAND") : TEXT("BACKHAND"),G.In,G.Attempts) :
        TEXT("FREE PRACTICE     |     X   Start feeds");
    DrawRect(Ink,24*S,24*S,380*S,43*S);
    DrawRect(Lime,24*S,24*S,4*S,43*S);
    Caption(Title,Paper,42*S,36*S,14);
    DrawRect(Ink,W-437*S,24*S,413*S,43*S);
    Caption(FString::Printf(TEXT("B   %-10s     Y   Guides     Menu / P   %s"),
        G.Settings.Value(Tennis::Setting::Return),Mode.bRally ? TEXT("Pause") : TEXT("Feeds")),Paper,W-421*S,36*S,13);
    if (Mode.bFrozen)
    {
        const float Left=W*.5-258*S, Top=H*.5-231*S;
        DrawRect(Ink,Left,Top,516*S,462*S);
        Caption(Mode.bRally ? TEXT("RALLY    /    PAUSED") : TEXT("BALL MACHINE    /    PAUSED"),Lime,Left+26*S,Top+23*S,18);
        for (int i=0;i<int(Tennis::Setting::Count)+int(Mode.bRally);++i)
        {
            const float RowY=Top+(73+(Mode.bRally ? 35 : 39)*i)*S;
            const bool Level=Mode.bRally && i==0;
            const auto Key=Tennis::Setting(i-int(Mode.bRally));
            if (i==Mode.Selection) DrawRect(Lime,Left+18*S,RowY-6*S,480*S,33*S);
            const FLinearColor Color=i==Mode.Selection ? Ink : Paper;
            Caption(Level ? TEXT("CPU level") : G.Settings.Label(Key),Color,Left+30*S,RowY,14);
            Caption(Level ? Mode.Match.LevelName() : G.Settings.Value(Key),Color,Left+257*S,RowY,14);
        }
        Caption(TEXT("D-pad / arrows   Change     Menu / P   Resume"),Paper,Left+26*S,Top+397*S,14);
        Caption(TEXT("Feed changes apply from the next ball."),Paper,Left+26*S,Top+426*S,12);
        return;
    }
    if (Mode.bGuides)
    {
        const TCHAR* StepNames[]={TEXT("Set"),TEXT("Adjust"),TEXT("Shuffle"),TEXT("Crossover"),TEXT("Plant")};
        const FVector Root=Project(G.Player), Motion=Project(G.Player+G.Velocity*.28);
        DrawLine(Root.X,Root.Y,Motion.X,Motion.Y,Lime,3*S);
        DrawRect(Ink,24*S,76*S,378*S,58*S);
        Caption(FString::Printf(TEXT("%s   %.1f m/s   Balance %.0f%%"),StepNames[int(G.Movement)],
            G.Velocity.Size2D()*.01,G.Balance*100),Paper,35*S,83*S,13);
        Caption(FString::Printf(TEXT("Contact %.0f cm    Run %.1f m/s"),
            G.ContactHeight,G.SpeedAtHit*.01),Paper,35*S,108*S,13);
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
    if (G.Holding || (G.Landed && G.ResultTime>.14))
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
    const float X=W*.5f, Y=H-52*S;
    const bool Locked=G.ShowMark();
    const bool BarVisible=G.ShowBar();
    const TCHAR* Wing=G.Side>0 ? TEXT("Forehand") : TEXT("Backhand");
    FString Label = TEXT("Left stick   Move     /     Hold A   Aim     /     Release   Swing");
    if (Mode.bRally && !Mode.Match.Started) Label=TEXT("X   Start rally     /     Hold A or Space, release in green");
    if (Locked)
    {
        const int Ms=FMath::RoundToInt(G.Error*1000);
        const FString Timing=Ms ? FString::Printf(TEXT("%d ms %s"),FMath::Abs(Ms),Ms<0 ? TEXT("early") : TEXT("late")) : TEXT("On time");
        Label=FString::Printf(TEXT("%s    /    %s"),Wing,*Timing);
        if (Incoming && !G.MissReason.IsEmpty()) Label+=TEXT("    /    Missed window");
        else if (!G.Feedback.IsEmpty())
        {
            Label+=TEXT("    /    ")+G.Feedback;
            if (G.Pace>0) Label+=FString::Printf(TEXT("    %.0f km/h"),G.Pace);
        }
    }
    else if (Incoming)
    {
        Label = G.Holding ? TEXT("Aim    /    Release in green") : TEXT("Hold A or Space to prepare");
        if (!G.Committed && !G.Holding && FVector::Dist2D(G.Player,G.Setup)>108)
            Label=FMath::Abs(G.Setup.X-G.Player.X)>FMath::Abs(G.Setup.Y-G.Player.Y)
                ? (G.Setup.X>G.Player.X ? TEXT("Move forward") : TEXT("Move back"))
                : (G.Setup.Y>G.Player.Y ? TEXT("Move right") : TEXT("Move left"));
        if (!BarVisible) Label=TEXT("No contact in range");
        else if (!G.Feedback.IsEmpty()) Label=G.Feedback;
        else Label=FString::Printf(TEXT("%s    /    %s"),Wing,*Label);
    }
    else if (!G.Feedback.IsEmpty())
    {
        Label=G.Feedback;
        if (G.Pace>0) Label+=FString::Printf(TEXT("      %.0f km/h"),G.Pace);
    }
    DrawRect(Ink,X-260*S,Y-11*S,520*S,52*S);
    Caption(Label,Paper,X,Y+(BarVisible ? -6 : 4)*S,14,true);
    if (BarVisible)
    {
        const float Bar=X-152*S;
        const float Center=Bar+304*S*Tennis::ReleaseCenter;
        Caption(TEXT("EARLY"),Paper,X-199*S,Y+15*S,10,true);
        Caption(TEXT("LATE"),Paper,X+199*S,Y+15*S,10,true);
        DrawRect(Paper,Bar,Y+21*S,304*S,4*S);
        DrawRect(FLinearColor(.07,.88,.27),Center-304*Tennis::Green*S,Y+18*S,608*Tennis::Green*S,10*S);
        DrawRect(Ink,Center-S,Y+18*S,2*S,10*S);
        const float Needle=Bar+304*S*FMath::Clamp(Tennis::ReleaseCenter+G.ReleaseMark(),0.,1.);
        DrawRect(Ink,Needle-3.5*S,Y+12*S,7*S,22*S);
        const FLinearColor Mark=Locked && !G.InGreen() ? FLinearColor(1,.39,.06) : Lime;
        DrawRect(Mark,Needle-2*S,Y+13*S,4*S,20*S);
    }
    if (G.Holding) DrawRect(FLinearColor(1,.42,.06),X-260*S,Y-11*S,520*S*G.Charge,3*S);
}
