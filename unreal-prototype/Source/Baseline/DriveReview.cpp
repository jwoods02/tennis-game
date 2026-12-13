#include "BaselineGameMode.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "UnrealClient.h"

namespace
{
constexpr int TakeFrames=174;
constexpr int StandardTakes=34;
struct Feed { double Depth, Height, Pace, Spin; };
struct PressureFeed
{
    Feed Ball;
    double Width;
    int ReactionFrame;
    double Preparation, Overrun;
};
constexpr PressureFeed PressureFeeds[]={
    {{780,125,2470,42},395,29,.52,0},
    {{780,125,2080,42},279,25,.52,70},
    {{1030,145,3100,98},180,36,.18,0}
};
constexpr int LibraryTakes=StandardTakes+2*UE_ARRAY_COUNT(PressureFeeds);

const PressureFeed* PressureForTake(int Take)
{
    if (Take<StandardTakes || Take>=LibraryTakes) return nullptr;
    return &PressureFeeds[(Take-StandardTakes)/2];
}
}

FVector ABaselineGameMode::ReviewInput()
{
    using namespace Tennis;
    const int Take=DriveFrame/TakeFrames;
    const int Frame=DriveFrame%TakeFrames;
    const int FeedIndex=Take>=30 ? (Take%2 ? 4 : 1) : Take%6;
    const bool Wide=Take>=24 && Take<30;
    const auto* Test=PressureForTake(Take);
    if (!Frame)
    {
        constexpr Feed Feeds[]={{780,125,2440,-125},{780,125,2080,42},{650,195,1820,208}};
        const auto F=Test ? Test->Ball : Feeds[FeedIndex%3];
        Match=Rally{};
        Match.Played=Take;
        Game.Settings.Values[int(Setting::Return)]=Take<24 ? Take/6 : 0;
        Match.Start(Game);
        const double Right=Test ? Test->Width : Wide ? 395 : 279;
        const double Width=FeedIndex<3 ? Right : 18-Right;
        Game.B=Ball::Launch({1120,0,F.Height},{-F.Depth,Width*(1120+F.Depth)/2320,0},F.Pace,F.Spin,Game.B.Court);
        Game.HitFrame=0;
        Game.Predict();
        Game.Plan();
        History[0]=History[1]=FStrokeHistory{};
    }
    if (Game.State==Phase::Outgoing)
        return ((FVector(-1250,0,0)-Game.Player)/75).GetClampedToMaxSize(1.);
    if (Game.State!=Phase::Incoming || Frame<(Test ? Test->ReactionFrame : 12)) return {};
    const double Preparation=Test ? Test->Preparation : Take>=32 ? .72 : Take>=30 ? .25 : .52;
    if (Game.ReleaseIn<Preparation && !Game.Holding && !Game.Committed) Game.Press();
    if (Game.Holding && Game.ReleaseIn<=0) Game.Release();
    if (Game.Holding || Game.Committed) return {0,-Game.Side*.45,0};
    const FVector RunPast(0,Test ? Game.Side*Test->Overrun : 0,0);
    return ((Game.Setup+RunPast-Game.Player)/72).GetClampedToMaxSize(1.);
}

void ABaselineGameMode::ReviewDrive()
{
    const int Take=DriveFrame/TakeFrames;
    if (CourtCamera)
    {
        const auto* Test=PressureForTake(Take);
        const double Side=Test ? (Take%2 ? -1 : 1) : Take<3 ? 1 : -1;
        const bool Deep=Test ? Test->Ball.Depth>950 : Take%3==2;
        const FVector Focus(Deep ? -1360 : -1225,Side*145,103);
        const FVector Offset=bCourtLevel ? FVector(400,Side*330,40) : FVector(-1775-Focus.X,0,160);
        CourtCamera->SetActorLocationAndRotation(Focus+Offset,(-Offset).Rotation());
        CourtCamera->GetCameraComponent()->SetFieldOfView(Deep && !bCourtLevel ? 69 : 56);
    }
    if (!FParse::Param(FCommandLine::Get(),TEXT("AuditOnly")))
        FScreenshotRequest::RequestScreenshot(FPaths::ConvertRelativePathToFull(DriveFolder/
            FString::Printf(TEXT("%04d.png"),DriveFrame)),true,false);
    if (++DriveFrame==(bLibrary ? LibraryTakes : 6)*TakeFrames)
    {
        PoseStream.Reset();
        UE_LOG(LogTemp,Display,TEXT("Drives complete: %d frames"),DriveFrame);
        FPlatformMisc::RequestExit(false);
    }
}
