#include "BaselineGameMode.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "UnrealClient.h"

namespace
{
constexpr int TakeFrames=174;
constexpr int LibraryTakes=34;
}

FVector ABaselineGameMode::ReviewInput()
{
    using namespace Tennis;
    const int Take=DriveFrame/TakeFrames;
    const int Frame=DriveFrame%TakeFrames;
    const int FeedIndex=Take>=30 ? (Take%2 ? 4 : 1) : Take%6;
    const bool Wide=Take>=24 && Take<30;
    if (!Frame)
    {
        struct Feed { double Depth, Height, Pace, Spin; };
        constexpr Feed Feeds[]={{780,125,2440,-125},{780,125,2080,42},{650,195,1820,208}};
        const auto F=Feeds[FeedIndex%3];
        Match=Rally{};
        Match.Played=Take;
        Game.Settings.Values[int(Setting::Return)]=Take<24 ? Take/6 : 0;
        Match.Start(Game);
        const double Width=FeedIndex<3 ? (Wide ? 395 : 279) : (Wide ? -377 : -261);
        Game.B=Ball::Launch({1120,0,F.Height},{-F.Depth,Width*(1120+F.Depth)/2320,0},F.Pace,F.Spin,Game.B.Court);
        Game.HitFrame=0;
        Game.Predict();
        Game.Plan();
        History[0]=History[1]=FStrokeHistory{};
    }
    if (Game.State==Phase::Outgoing)
        return ((FVector(-1250,0,0)-Game.Player)/75).GetClampedToMaxSize(1.);
    if (Game.State!=Phase::Incoming || Frame<12) return {};
    const double Preparation=Take>=32 ? .72 : Take>=30 ? .25 : .52;
    if (Game.ReleaseIn<Preparation && !Game.Holding && !Game.Committed) Game.Press();
    if (Game.Holding && Game.ReleaseIn<=0) Game.Release();
    if (Game.Holding || Game.Committed) return {0,-Game.Side*.45,0};
    return ((Game.Setup-Game.Player)/72).GetClampedToMaxSize(1.);
}

void ABaselineGameMode::ReviewDrive()
{
    const int Take=DriveFrame/TakeFrames;
    const double Side=Take<3 ? 1 : -1;
    if (CourtCamera)
    {
        const bool Deep=Take%3==2;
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
