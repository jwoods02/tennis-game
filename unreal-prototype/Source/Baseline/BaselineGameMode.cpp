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
#include "Skin.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Components/AudioComponent.h"
#include "Components/SkeletalMeshComponent.h"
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
    AthleteMesh=CreateMesh(TEXT("Hitter"));
    FarMesh=CreateMesh(TEXT("Opponent"));
}

bool ABaselineGameMode::PreparePlayers()
{
    const TCHAR* Missing=!InitRig() ? TEXT("the player skeleton (AnimGenOffline engine plugin)") :
        !Strokes.Load() ? TEXT("Content/Player/Groundstrokes.opt") :
        !Footage.Load() ? TEXT("Content/Player/CourtSteps.opt") :
        !Tennis::LoadSkin() ? TEXT("Content/Player/Athlete.skin") : nullptr;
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
    if (FParse::Param(Flags,TEXT("ContinuousCapture")))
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
    else if (FParse::Param(Flags,TEXT("RecordedRally")))
    {
        if (!Recorded.Emplace().Load() || !Tennis::LoadSkin())
        {
            UE_LOG(LogTemp,Error,TEXT("Failed to load Rally.opt or Athlete.skin"));
            bCourt=false;
            FPlatformMisc::RequestExit(false);
            return;
        }
        Match.Started=true;
        bDemo=FParse::Param(Flags,TEXT("AutoPlay"));
        bFilm=FParse::Param(Flags,TEXT("Film"));
        FParse::Value(Flags,TEXT("ReviewSeconds="),ReviewSeconds);
        FilmFolder=FPaths::ProjectSavedDir()/TEXT("Recorded/Frames");
    }
    else StartRally(Flags);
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
        GetWorld()->GetFirstPlayerController()->SetViewTarget(CourtCamera);
        break;
    }
    UE_LOG(LogTemp,Display,TEXT("Baseline: court camera %s"),*GetNameSafe(CourtCamera));
}

void ABaselineGameMode::StartRally(const TCHAR* Flags)
{
    if (FParse::Param(Flags,TEXT("BaselineCheck")))
    {
        const struct { const TCHAR* Name; bool Passed; } Suites[]={
            {TEXT("Stroke"),Tennis::CheckStrokes()},{TEXT("Rally"),Tennis::CheckRally()},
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
    bContinuous=FParse::Param(Flags,TEXT("Continuous"));
    bFilm=FParse::Param(Flags,TEXT("Film"));
    bCourtLevel=FParse::Param(Flags,TEXT("CourtLevel"));
    bFixedFrames=bDemo && !FParse::Param(Flags,TEXT("RealTime"));
    if (!PreparePlayers())
    {
        bCourt=false;
        FPlatformMisc::RequestExit(false);
        return;
    }
    if (FParse::Param(Flags,TEXT("Competitive"))) Match.Level=1;
    if (FParse::Param(Flags,TEXT("HumanMovement"))) Game.Settings.Values[int(Tennis::Setting::Movement)]=1;
    int32 Seed;
    if (FParse::Value(Flags,TEXT("RallySeed="),Seed)) Match.Random.Initialize(Seed);
    FParse::Value(Flags,TEXT("ReviewSeconds="),ReviewSeconds);
    ReviewSeconds=FMath::Clamp(ReviewSeconds,3.,600.);

    const TCHAR* Mode=bDrills ? TEXT("Drills") : TEXT("Rally");
    FilmFolder=FPaths::ProjectSavedDir()/Mode/TEXT("Frames");
    const FString Logs=FPaths::ProjectSavedDir()/TEXT("Playtests");
    for (const FString& Folder : {FilmFolder,Logs}) IFileManager::Get().MakeDirectory(*Folder,true);
    PlaytestFile=Logs/FString::Printf(TEXT("%s-%s-%s.jsonl"),bDemo ? TEXT("auto") : TEXT("rally"),
        *FDateTime::Now().ToString(TEXT("%Y%m%d-%H%M%S")),*FGuid::NewGuid().ToString().Left(6));
    UE_LOG(LogTemp,Display,TEXT("Playtest: %s"),*PlaytestFile);
    if (bDemo && FParse::Param(Flags,TEXT("ExportMotion")))
    {
        const FString Path=FPaths::ProjectSavedDir()/Mode/TEXT("motion.bin");
        PoseStream.Reset(IFileManager::Get().CreateFileWriter(*Path));
        if (!PoseStream) UE_LOG(LogTemp,Error,TEXT("Cannot create %s"),*Path);
    }

    FarMesh->SetRelativeRotation(FRotator(0,180,0));
    Motion[0].Footage=Motion[1].Footage=&Footage;
    if (bDemo) Match.Start(Game);
}

void ABaselineGameMode::PlayImpact(Tennis::Event Event)
{
    const bool Hit = Event==Tennis::Event::Hit;
    if (Hit && Match.FarReceiving)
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
    if (!bCourt || !PC) return;
    if (Capture)
    {
        if (CourtCamera) Capture->Update(*PC,*CourtCamera,*AthleteMesh,DeltaSeconds);
        return;
    }
    if (Recorded)
    {
        PlayRecorded(*PC,DeltaSeconds);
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
        constexpr int Rows=int(Tennis::Setting::Count)+1;
        if (Pressed(EKeys::Gamepad_DPad_Up,EKeys::Up)) Selection=(Selection+Rows-1)%Rows;
        if (Pressed(EKeys::Gamepad_DPad_Down,EKeys::Down)) Selection=(Selection+1)%Rows;
        const int Delta=int(Pressed(EKeys::Gamepad_DPad_Right,EKeys::Right))-int(Pressed(EKeys::Gamepad_DPad_Left,EKeys::Left));
        if (Delta && Selection==0) Match.Level=1-Match.Level;
        else if (Delta) Game.Settings.Change(Tennis::Setting(Selection-1),Delta);
        return;
    }
    FVector Stick(PC->GetInputAnalogKeyState(EKeys::Gamepad_LeftY),
                  PC->GetInputAnalogKeyState(EKeys::Gamepad_LeftX),0);
    Stick.X += int(PC->IsInputKeyDown(EKeys::W))-int(PC->IsInputKeyDown(EKeys::S));
    Stick.Y += int(PC->IsInputKeyDown(EKeys::D))-int(PC->IsInputKeyDown(EKeys::A));
    Stick = Stick.Size()<.14 ? FVector::ZeroVector : Stick.GetClampedToMaxSize(1.);
    if (bDrills) Stick=DrillInput();
    else
    {
        if (Pressed(EKeys::Gamepad_FaceButton_Left,EKeys::X) && !Match.Started) Match.Start(Game);
        if (Pressed(EKeys::Gamepad_FaceButton_Top,EKeys::Y)) bGuides=!bGuides;
        if (Pressed(EKeys::Gamepad_DPad_Down,EKeys::M))
        {
            Record(TEXT("mark"),Match.FarReceiving,Stick);
            MarkUntil=Game.Time+.9;
        }
        if (Pressed(EKeys::Gamepad_FaceButton_Right,EKeys::B))
            Game.Settings.Change(Tennis::Setting::Return,1);
        if (Game.Swing>.8) Game.Return=Tennis::Stroke(Game.Settings.Get(Tennis::Setting::Return));
        if (Match.Started && Pressed(EKeys::Gamepad_FaceButton_Bottom,EKeys::SpaceBar))
        {
            Game.Press();
            Record(Game.Holding ? TEXT("load") : TEXT("ignoredPress"),false,Stick);
        }
        if (!bDemo && Game.Holding && !PC->IsInputKeyDown(EKeys::Gamepad_FaceButton_Bottom) && !PC->IsInputKeyDown(EKeys::SpaceBar))
        {
            Game.Release();
            Record(TEXT("release"),false,Stick);
        }
    }
    const double Elapsed=bFixedFrames ? 1./60 : FMath::Min(DeltaSeconds,.08f);
    Accumulator += Elapsed;
    int Steps=0;
    for (;Accumulator>=Tennis::Step;++Steps)
    {
        Accumulator -= Tennis::Step;
        AdvanceSimulation(Stick);
    }
    if (SoundUntil>0 && Game.Time>=SoundUntil)
    {
        ImpactSound->Stop();
        SoundUntil=0;
    }
    for (bool Far : {false,true})
    {
        const auto& Action=Performance[int(Far)];
        if (!Action.Current) continue;
        if (bDemo && bFixedFrames && Action.Clip)
            UE_LOG(LogTemp,Display,TEXT("Optical %d %d %d%s%d %.5f %.5f"),Evaluations[int(Far)]+1,int(Far),Action.Clip->Player,
                Action.Clip->Wing>0 ? TEXT("F") : TEXT("B"),Action.Clip->Shot,Action.SourceFrame,Action.Influence);
        DrawAthlete(*Action.Current,Far);
    }
    if (bDrills) AdvanceDrill();
    else
    {
        if (bDemo) ReviewRally(Steps,DeltaSeconds);
        FollowPlayer(Elapsed);
    }
}

void ABaselineGameMode::PlayRecorded(APlayerController& PC,double DeltaSeconds)
{
    FVector Stick(PC.GetInputAnalogKeyState(EKeys::Gamepad_LeftY),PC.GetInputAnalogKeyState(EKeys::Gamepad_LeftX),0);
    Stick.X += int(PC.IsInputKeyDown(EKeys::W))-int(PC.IsInputKeyDown(EKeys::S));
    Stick.Y += int(PC.IsInputKeyDown(EKeys::D))-int(PC.IsInputKeyDown(EKeys::A));
    Stick = Stick.Size()<.14 ? FVector::ZeroVector : Stick.GetClampedToMaxSize(1.);
    if (PC.WasInputKeyJustPressed(EKeys::Gamepad_FaceButton_Right) || PC.WasInputKeyJustPressed(EKeys::B))
        Game.Settings.Change(Tennis::Setting::Return,1);
    bool Held=PC.IsInputKeyDown(EKeys::Gamepad_FaceButton_Bottom) || PC.IsInputKeyDown(EKeys::SpaceBar);
    if (bDemo)
    {
        // A scripted player for films and checks: prepare early, release on time, aim to alternate corners.
        DeltaSeconds=1./60;
        Held=Game.State==Tennis::Phase::Incoming && Game.HitFrame && Game.ReleaseIn<.5 && Game.ReleaseIn>.004;
        Stick=FVector(.3,Game.FeedNumber%2 ? .6 : -.6,0);
        if (bFilm) Film(++DrillFrame);
        if (Game.Time>ReviewSeconds)
        {
            UE_LOG(LogTemp,Display,TEXT("Recorded playback: %s"),*Recorded->Title());
            FPlatformMisc::RequestExit(false);
        }
    }
    Accumulator += FMath::Min(DeltaSeconds,.08);
    for (;Accumulator>=Tennis::Step;Accumulator-=Tennis::Step)
        PlayImpact(Recorded->Advance(Game,Held,Stick));
    if (SoundUntil>0 && Game.Time>=SoundUntil)
    {
        ImpactSound->Stop();
        SoundUntil=0;
    }
    Recorded->Draw(*AthleteMesh);
    if (!CourtCamera) return;
    CameraY += (Recorded->Root().Y*.38-CameraY)*(1-FMath::Exp(-6*DeltaSeconds));
    CourtCamera->SetActorLocationAndRotation(FVector(-2380,CameraY,825),FRotator(-24.2,0,0));
}

void ABaselineGameMode::AdvanceSimulation(FVector Stick)
{
    const auto Event = PlayStep(Stick);
    Motion[0].Advance(Game,Match.Opponent,Game.FeedNumber);
    Motion[1].Advance(Match.Opponent,Game,Game.FeedNumber);
    Performance[0].Advance(Strokes,Motion[0],Game,Game.FeedNumber);
    Performance[1].Advance(Strokes,Motion[1],Match.Opponent,Game.FeedNumber);
    if (Event==Tennis::Event::None) return;
    PlayImpact(Event);
    if (Event!=Tennis::Event::Hit) return;
    const bool Far=!Match.FarReceiving;
    const auto& Hitter=Far ? Match.Opponent : Game;
    const Tennis::Pose& P=*Performance[int(Far)].Current;
    if (bDemo)
        UE_LOG(LogTemp,Display,TEXT("Impact %d %d %d %.5f %.5f %.5f %.5f %.5f %.5f %.5f %.5f %.5f"),
            Evaluations[int(Far)]+1,int(Far),Game.FeedNumber,Hitter.Contact.X,Hitter.Contact.Y,Hitter.Contact.Z,
            P.Racket.X,P.Racket.Y,P.Racket.Z,P.Face.X,P.Face.Y,P.Face.Z);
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

void ABaselineGameMode::FollowPlayer(double Elapsed)
{
    if (!CourtCamera) return;
    // A critically damped follow keeps a hard first step from shaking the whole court.
    const double Target=(Game.Player.Y+Game.Velocity.Y*Accumulator)*.38;
    constexpr double Stiffness=9;
    const double Offset=bCameraSet ? CameraY-Target : 0.;
    const double Carry=(CameraSpeed+Stiffness*Offset)*Elapsed;
    const double Decay=FMath::Exp(-Stiffness*Elapsed);
    CameraSpeed=bCameraSet ? (CameraSpeed-Stiffness*Carry)*Decay : 0.;
    CameraY=Target+(Offset+Carry)*Decay;
    bCameraSet=true;
    // Track sideways without rotating subpixel service lines through the pixel grid.
    CourtCamera->SetActorLocationAndRotation(FVector(-2380,CameraY,825),FRotator(-24.2,0,0));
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
    if (!Mode.Capture && (Incoming || G.State==Tennis::Phase::Outgoing))
    {
        FVector Shown=G.B.P+G.B.V*Mode.Accumulator;
        Shown.Z=FMath::Max(Shown.Z,Tennis::BallRadius);
        DrawBall(Shown);
    }
    if (Mode.Recorded && Mode.Recorded->Tail) DrawBall(Mode.Recorded->Tail->P);
    auto Caption=[&](const FString& Text,FLinearColor Color,float Left,float Top,float Size,bool Center=false)
    {
        auto Font=GEngine->GetMediumFont()->GetLegacySlateFontInfo();
        Font.Size=FMath::RoundToInt(Size*S);
        FCanvasTextItem Item(FVector2D(FMath::RoundToInt(Left),FMath::RoundToInt(Top)),FText::FromString(Text),Font,Color);
        Item.bCentreX=Center;
        Canvas->DrawItem(Item);
    };
    if (Mode.Capture)
    {
        FVector Ball;
        if (Mode.Capture->Ball(Ball)) DrawBall(Ball);
        if (!Mode.Capture->ShowControls) return;
        DrawRect(Ink,24*S,24*S,488*S,43*S);
        DrawRect(Lime,24*S,24*S,4*S,43*S);
        Caption(Mode.Capture->Status(),Paper,42*S,36*S,14);
        DrawRect(Ink,0,H-48*S,W,48*S);
        Caption(TEXT("Left / Right   Take        Space   Pause        S   Half speed        C   Camera        R   Restart        Up / Down   Step        H   Hide"),
            Paper,W*.5f,H-32*S,13,true);
        return;
    }
    if (G.Time<Mode.MarkUntil)
        Caption(TEXT("Playtest marked"),Lime,W*.5f,36*S,14,true);
    const FString Title = Mode.Recorded ? Mode.Recorded->Title() : Mode.bDrills ? FString(Mode.DrillName()) : Mode.Match.Score();
    DrawRect(Ink,24*S,24*S,380*S,43*S);
    DrawRect(Lime,24*S,24*S,4*S,43*S);
    Caption(Title,Paper,42*S,36*S,14);
    DrawRect(Ink,W-437*S,24*S,413*S,43*S);
    Caption(FString::Printf(TEXT("B   %-10s     Y   Guides     Menu / P   %s"),
        G.Settings.Value(Tennis::Setting::Return),TEXT("Pause")),Paper,W-421*S,36*S,13);
    if (Mode.bFrozen)
    {
        const float Left=W*.5-258*S, Top=H*.5-168*S;
        DrawRect(Ink,Left,Top,516*S,335*S);
        Caption(TEXT("RALLY    /    PAUSED"),Lime,Left+26*S,Top+23*S,18);
        for (int i=0;i<=int(Tennis::Setting::Count);++i)
        {
            const float RowY=Top+(73+35*i)*S;
            const bool Level=i==0;
            const auto Key=Tennis::Setting(i-1);
            if (i==Mode.Selection) DrawRect(Lime,Left+18*S,RowY-6*S,480*S,33*S);
            const FLinearColor Color=i==Mode.Selection ? Ink : Paper;
            Caption(Level ? TEXT("CPU level") : G.Settings.Label(Key),Color,Left+30*S,RowY,14);
            Caption(Level ? Mode.Match.LevelName() : G.Settings.Value(Key),Color,Left+257*S,RowY,14);
        }
        Caption(TEXT("D-pad / arrows   Change     Menu / P   Resume"),Paper,Left+26*S,Top+270*S,14);
        Caption(TEXT("Court and air changes apply from the next point."),Paper,Left+26*S,Top+299*S,12);
        return;
    }
    if (Mode.bGuides)
    {
        const FVector Root=Project(G.Player), Motion=Project(G.Player+G.Velocity*.28);
        DrawLine(Root.X,Root.Y,Motion.X,Motion.Y,Lime,3*S);
        DrawRect(Ink,24*S,76*S,378*S,58*S);
        Caption(FString::Printf(TEXT("%.1f m/s   Balance %.0f%%"),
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
    if (G.Holding)
    {
        const FVector P=Project(G.Target());
        for (int i=0;i<32;++i)
        {
            const double T=PI*i/16, U=PI*(i+1)/16;
            DrawLine(P.X+17*S*FMath::Cos(T),P.Y+6*S*FMath::Sin(T),
                P.X+17*S*FMath::Cos(U),P.Y+6*S*FMath::Sin(U),Lime,2*S);
        }
    }
    const float X=W*.5f, Y=H-52*S;
    const bool Locked=G.ShowMark();
    const bool BarVisible=G.ShowBar();
    const TCHAR* Wing=G.Side>0 ? TEXT("Forehand") : TEXT("Backhand");
    FString Label = TEXT("Left stick   Move     /     Hold A   Aim     /     Release   Swing");
    if (!Mode.Match.Started) Label=TEXT("X   Start rally     /     Hold A or Space, release in green");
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
