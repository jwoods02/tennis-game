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

constexpr int ChallengeFrames=192;
struct TimingPair
{
    int LoadTicks, ReleaseTicks;
};
constexpr TimingPair TimingPairs[]={
    {156,36}, {108,48}, {108,28}, {128,64}, {128,12}, {84,36},
    {44,12}, {44,4}, {48,44}, {152,84}, {84,-24}, {124,-240}, {-240,-240}
};

struct ChallengeFeed
{
    const TCHAR* Name;
    Feed Ball;
    double Width;
    Tennis::Stroke Shot;
    int React;
    double Preparation, Aim, ReleaseAt=0;
    int Redirect=0;
    double InitialStick=0;
};

using Tennis::Stroke;
constexpr ChallengeFeed Challenges[]={
    {TEXT("Low skid out wide"),      {735,136,2310,-140}, 376,Stroke::Topspin,  8,.41,-.94},
    {TEXT("High kicking backhand"),  {676,184,1810, 204},-235,Stroke::Topspin, 11,.49, .72},
    {TEXT("Flat down the line"),     {823,108,2375,  33}, 217,Stroke::Flat,    10,.76, .93},
    {TEXT("Flat crosscourt"),        {874,139,2420,  73},-195,Stroke::Flat,     7,.74, .97},
    {TEXT("Retreating slice"),       {1049,150,3060, 104},-183,Stroke::Slice,  36,.17, .54},
    {TEXT("Lift a low backhand"),    {676,119,2140,-148},-329,Stroke::Loop,    17,.36, .84},
    {TEXT("Reverse a sprint"),       {828,154,1990,  55}, 318,Stroke::Topspin,  7,.28,-.63,0,21,-1},
    {TEXT("Late change of wing"),    {790,143,1860,  78},  83,Stroke::Topspin, 44,.27,-.21,0,64, 1},
    {TEXT("Short preparation"),      {946,131,2870,  82},-215,Stroke::Flat,    26,.12, .38},
    {TEXT("High ball on the run"),   {641,192,1780, 211}, 432,Stroke::Topspin, 62,.31,-.85},
    {TEXT("Full charge high loop"),  {757,159,2010, 128}, 203,Stroke::Loop,     7,.81, .24},
    {TEXT("Inside the baseline"),    {544,127,1890,-109},-157,Stroke::Slice,    9,.34,-.81},
    {TEXT("Early rescue"),           {865,162,2350,  86}, 345,Stroke::Topspin,  8,.54,-.47,.15},
    {TEXT("Late block"),             {921,142,2570,  61},-291,Stroke::Topspin, 19,.22,-.34,-.11},
    {TEXT("Released too early"),     {797,142,1800,  35}, 223,Stroke::Flat,    12,.62,-.76,.23},
    {TEXT("Outside reach"),          {825,140,1760,  43},-474,Stroke::Topspin, 79,.46, .67}
};

bool ChallengeMode()
{
    static const bool Enabled=FParse::Param(FCommandLine::Get(),TEXT("Challenge")) &&
        !FParse::Param(FCommandLine::Get(),TEXT("TimingReview"));
    return Enabled;
}

bool TimingMode()
{
    static const bool Enabled=FParse::Param(FCommandLine::Get(),TEXT("TimingReview"));
    return Enabled;
}

const PressureFeed* PressureForTake(int Take)
{
    if (Take<StandardTakes || Take>=LibraryTakes) return nullptr;
    return &PressureFeeds[(Take-StandardTakes)/2];
}
}

FVector ABaselineGameMode::ReviewInput()
{
    using namespace Tennis;
    const int Frames=ChallengeMode() ? ChallengeFrames : TakeFrames;
    const int Take=DriveFrame/Frames;
    const int Frame=DriveFrame%Frames;
    const auto* Pair=TimingMode() ? &TimingPairs[Take/2] : nullptr;
    const auto* Challenge=ChallengeMode() ? &Challenges[Take] : nullptr;
    const int FeedIndex=Take>=30 ? (Take%2 ? 4 : 1) : Take%6;
    const bool Wide=Take>=24 && Take<30;
    const auto* Test=PressureForTake(Take);
    if (!Frame)
    {
        constexpr Feed Feeds[]={{780,125,2440,-125},{780,125,2080,42},{650,195,1820,208}};
        const auto F=Challenge ? Challenge->Ball : Test ? Test->Ball : Feeds[FeedIndex%3];
        Match=Rally{};
        Match.Played=Take;
        Game.Settings.Values[int(Setting::Return)]=Pair ? 0 : Challenge ? int(Challenge->Shot) : Take<24 ? Take/6 : 0;
        Match.Start(Game);
        Game.ModelStroke=Match.Opponent.ModelStroke=FParse::Param(FCommandLine::Get(),TEXT("SwingModel"));
        const double Right=Test ? Test->Width : Wide ? 395 : 279;
        const double Width=Challenge ? Challenge->Width : FeedIndex<3 ? Right : 18-Right;
        if (Pair)
        {
            const double Y=Take%2 ? -81. : 99.;
            Game.B=Ball::Launch({1120,Y,125},{-760,Y,0},2080,42,Game.B.Court);
            UE_LOG(LogTemp,Display,TEXT("TimingPair %d %d %d"),Take,Pair->LoadTicks,Pair->ReleaseTicks);
        }
        else Game.B=Ball::Launch({1120,0,F.Height},{-F.Depth,Width*(1120+F.Depth)/2320,0},F.Pace,F.Spin,Game.B.Court);
        Game.HitFrame=0;
        Game.Predict();
        Game.Plan();
        History[0]=History[1]=FStrokeHistory{};
        if (Challenge) UE_LOG(LogTemp,Display,TEXT("Challenge %d %s"),Take,Challenge->Name);
    }
    if (Pair)
    {
        if (!Match.Hits && Game.State==Phase::Incoming && Game.MissReason.IsEmpty())
        {
            const int Left=Game.HitFrame-Game.Frame;
            if (Left<=Pair->LoadTicks && !Game.Holding && !Game.Committed)
            {
                Game.Press();
                Record(TEXT("load"),false,{});
            }
            if (Game.Holding && Left<=Pair->ReleaseTicks)
            {
                Game.Release();
                Record(TEXT("release"),false,{});
            }
        }
        return {};
    }
    if (Game.State==Phase::Outgoing)
        return ((FVector(-1250,0,0)-Game.Player)/75).GetClampedToMaxSize(1.);
    if (Game.State!=Phase::Incoming || Frame<(Challenge ? Challenge->React : Test ? Test->ReactionFrame : 12)) return {};
    if (Challenge && (Match.Hits || !Game.MissReason.IsEmpty())) return {};
    if (Challenge && Frame<Challenge->Redirect) return {0,Challenge->InitialStick,0};
    const double Preparation=Challenge ? Challenge->Preparation : Test ? Test->Preparation : Take>=32 ? .72 : Take>=30 ? .25 : .52;
    if (Game.ReleaseIn<Preparation && !Game.Holding && !Game.Committed) Game.Press();
    if (Game.Holding && Game.ReleaseIn<=(Challenge ? Challenge->ReleaseAt : 0.)) Game.Release();
    if (Game.Holding || Game.Committed) return {0,Challenge ? Challenge->Aim : -Game.Side*.45,0};
    const FVector RunPast(0,Test ? Game.Side*Test->Overrun : 0,0);
    return ((Game.Setup+RunPast-Game.Player)/72).GetClampedToMaxSize(1.);
}

void ABaselineGameMode::ReviewDrive()
{
    const int Frames=ChallengeMode() ? ChallengeFrames : TakeFrames;
    const int Take=DriveFrame/Frames;
    if (CourtCamera)
    {
        const auto* Test=PressureForTake(Take);
        const double Side=ChallengeMode() ? FMath::Sign(Challenges[Take].Width) : Test ? (Take%2 ? -1 : 1) : Take<3 ? 1 : -1;
        const bool Deep=ChallengeMode() ? Challenges[Take].Ball.Depth>950 : Test ? Test->Ball.Depth>950 : Take%3==2;
        const FVector Focus(Deep && !TimingMode() ? -1360 : -1225,TimingMode() ? 0 : Side*145,103);
        const FVector Offset=bCourtLevel ? FVector(400,Side*330,40) : FVector(-1775-Focus.X,0,160);
        CourtCamera->SetActorLocationAndRotation(Focus+Offset,(-Offset).Rotation());
        CourtCamera->GetCameraComponent()->SetFieldOfView(Deep && !bCourtLevel ? 69 : 56);
    }
    if (!FParse::Param(FCommandLine::Get(),TEXT("AuditOnly")))
        FScreenshotRequest::RequestScreenshot(FPaths::ConvertRelativePathToFull(DriveFolder/
            FString::Printf(TEXT("%04d.png"),DriveFrame)),true,false);
    const int Takes=TimingMode() ? UE_ARRAY_COUNT(TimingPairs)*2 : ChallengeMode() ? UE_ARRAY_COUNT(Challenges) : bLibrary ? LibraryTakes : 6;
    if (++DriveFrame==Takes*Frames)
    {
        PoseStream.Reset();
        UE_LOG(LogTemp,Display,TEXT("Drives complete: %d frames"),DriveFrame);
        FPlatformMisc::RequestExit(false);
    }
}
