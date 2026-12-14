#include "BaselineGameMode.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"

namespace
{
using Tennis::Stroke;
constexpr int DrillFrames=192;

// Times are seconds before the planned release. Stick values are sideways, from -1 to 1.
struct Drill
{
    const TCHAR* Name;
    Tennis::FeedShot Ball;
    Stroke Shot;
    int React;
    double Preparation, Aim, ReleaseAt=0;
    int Redirect=0;
    double InitialStick=0;
    bool Still=false;
};

constexpr Tennis::FeedShot From(double Depth,double Height,double Pace,double Spin,double Width)
{
    return {Depth,Width*(1120+Depth)/2320,Height,Pace,Spin};
}

// Append new drills. Inserting one renumbers the rest in saved results.
constexpr Drill Drills[]={
    {TEXT("Low skid out wide"),      From(735,136,2310,-140, 376),Stroke::Topspin,  8,.41,-.94},
    {TEXT("High kicking backhand"),  From(676,184,1810, 204,-235),Stroke::Topspin, 11,.49, .72},
    {TEXT("Flat down the line"),     From(823,108,2375,  33, 217),Stroke::Flat,    10,.76, .93},
    {TEXT("Flat crosscourt"),        From(874,139,2420,  73,-195),Stroke::Flat,     7,.74, .97},
    {TEXT("Retreating slice"),       From(1049,150,3060,104,-183),Stroke::Slice,   36,.17, .54},
    {TEXT("Lift a low backhand"),    From(676,119,2140,-148,-329),Stroke::Lob,    17,.36, .84},
    {TEXT("Reverse a sprint"),       From(828,154,1990,  55, 318),Stroke::Topspin,  7,.28,-.63,0,21,-1},
    {TEXT("Late change of wing"),    From(790,143,1860,  78,  83),Stroke::Topspin, 44,.27,-.21,0,64, 1},
    {TEXT("Short preparation"),      From(946,131,2870,  82,-215),Stroke::Flat,    26,.12, .38},
    {TEXT("High ball on the run"),   From(641,192,1780, 211, 432),Stroke::Topspin, 62,.31,-.85},
    {TEXT("Full charge lob"),  From(757,159,2010, 128, 203),Stroke::Lob,     7,.81, .24},
    {TEXT("Inside the baseline"),    From(544,127,1890,-109,-157),Stroke::Slice,    9,.34,-.81},
    {TEXT("Early rescue"),           From(865,162,2350,  86, 345),Stroke::Topspin,  8,.54,-.47,.15},
    {TEXT("Late block"),             From(921,142,2570,  61,-291),Stroke::Topspin, 19,.22,-.34,-.11},
    {TEXT("Released too early"),     From(797,142,1800,  35, 223),Stroke::Flat,    12,.62,-.76,.29},
    {TEXT("Outside reach"),          From(825,140,1760,  43,-474),Stroke::Topspin, 98,.46, .67},
    {TEXT("Straight at the body"),   From(850,125,2400,  90,   0),Stroke::Topspin, 12,.60, .40,0,0,0,true},
    {TEXT("Lob to let drop"),  From(973,110,1950, 252,  99),Stroke::Topspin, 12,.60, .30},
    {TEXT("Short ball to attack"),   From(420,120,1500,  40,  99),Stroke::Flat,    10,.60, .90},
    {TEXT("Left to reach the fence"),From(850,125,2800, 188, 250),Stroke::Topspin,DrillFrames,0,0}
};
constexpr int Count=UE_ARRAY_COUNT(Drills);

bool CheckRecovery(Tennis::RecordedRally Motion)
{
    using namespace Tennis;
    Practice Player;
    Player.Settings.Values[int(Setting::Movement)] = 1;
    const HumanPose& Body = Motion.CurrentBody();
    for (double T=0; T<.4; T+=Step) Motion.Advance(Player,Player.FeedNumber);
    const FVector Waiting = Body.Hip;
    ++Player.FeedNumber;
    Motion.Advance(Player,Player.FeedNumber);
    if (!Body.Hip.Equals(Waiting, .5)) return false;

    for (double Side : {-1., 1.})
    {
        for (double T=0; T<.75; T+=Step)
        {
            Player.Move(T<.25 ? FVector(0,Side,0) : FVector::ZeroVector);
            Motion.Advance(Player,Player.FeedNumber);
        }
        if (!Player.Velocity.IsNearlyZero()) return false;
        const FVector Pivot(16,0,-13.4657);
        auto Toe = [&](int I) { return Body.Ankle[I]+Body.Foot[I].RotateVector(Pivot); };
        const FVector Left = Toe(0), Right = Toe(1);
        FBox Travel(ForceInit);
        for (double T=0; T<.8; T+=Step)
        {
            Motion.Advance(Player,Player.FeedNumber);
            Travel += Body.Hip;
            if (!Toe(0).Equals(Left,.1) || !Toe(1).Equals(Right,.1)) return false;
        }
        if (Travel.GetSize().Y<2. || Travel.GetSize().Z<1.) return false;
    }
    return true;
}

bool CheckContactHeights(const Tennis::RecordedRally& Source)
{
    using namespace Tennis;
    double Worst=0;
    for (int Side : {-1,1})
    for (Stroke Type : {Stroke::Flat,Stroke::Slice})
    {
        const double Lane=Side>0 ? 99. : -81.;
        Practice Feed;
        Feed.Assist=true;
        Feed.Receive({.Depth=925,.Width=Lane,.Height=105,.Pace=1710,.Spin=138,.From=Lane});
        if (!Feed.Path.IsValidIndex(Feed.ApexFrame+55) || Feed.FirstBounce+55>=Feed.ApexFrame) return false;
        for (int Offset : {-55,0,55})
        {
            RecordedRally Motion=Source;
            Practice G=Feed;
            G.Player.X=G.Path[G.ApexFrame+Offset].X-50;
            G.HitFrame=0;
            G.Plan();
            if (G.Side!=Side || !G.Press(Type)) return false;
            const int Hit=G.HitFrame;
            for (int i=0;i<Hit;++i)
            {
                if (G.Holding && G.ReleaseIn<=0) G.Release();
                G.Tick({});
                Motion.Advance(G,G.FeedNumber);
            }
            if (G.State!=Phase::Outgoing || (Offset==0 && G.Contact.Z<160)) return false;
            Worst=FMath::Max(Worst,FVector::Dist(Motion.Grip.Racket,G.Racket.Centre));
        }
    }
    UE_LOG(LogTemp,Display,TEXT("Recorded lob returns: maximum gap %.3f cm"),Worst);
    return Worst<.1;
}

bool CheckCuts(const Tennis::RecordedRally& Source)
{
    using namespace Tennis;
    for (int Side : {-1,1})
    {
        Practice G;
        RecordedRally Motion = Source;
        G.Assist = true;
        const double Width = Side>0 ? 99. : -81.;
        G.Receive({.Width=Width,.From=Width});
        if (G.Side!=Side || !G.HitFrame) return false;
        G.Press(Stroke::Slice);
        double Before = 0;
        for (int T=0;T<G.HitFrame+6;++T)
        {
            if (G.Holding && G.ReleaseIn<=0) G.Release();
            const Event E = G.Tick({});
            Motion.Advance(G,G.FeedNumber);
            if (G.HitFrame-G.Frame==5) Before = Motion.Grip.Racket.Z;
            if (E==Event::Miss || (E==Event::Hit && !Motion.Grip.Racket.Equals(G.Racket.Centre,.01))) return false;
            if (G.State!=Phase::Outgoing) continue;
            if (G.Swing-G.Duration<4.5*Step) continue;
            const double Vertical = (Motion.Grip.Racket.Z-Before)/(10*Step);
            UE_LOG(LogTemp,Display,TEXT("Recorded slice %d vertical %.1f cm/s"),Side,Vertical);
            if (Vertical>=-100) return false;
            break;
        }
        if (G.State!=Phase::Outgoing) return false;
    }
    return true;
}

bool CheckLateBackhand(const Tennis::RecordedRally& Motion)
{
    using namespace Tennis;
    Practice OnTime;
    OnTime.Assist = true;
    OnTime.Settings.Values[int(Setting::Movement)] = 1;
    OnTime.Receive({.Width=-81.*1880/2320});
    if (!OnTime.HitFrame || OnTime.Side!=-1) return false;
    while (OnTime.ContactIn()>.29)
        if (OnTime.Tick({})==Event::Miss || OnTime.State!=Phase::Incoming) return false;
    OnTime.Press();
    Practice Late = OnTime;
    RecordedRally NormalMotion = Motion, LateMotion = Motion;
    while (Late.Frame<Late.HitFrame)
    {
        if (OnTime.Holding && OnTime.ReleaseIn<=0) OnTime.Release();
        if (Late.Frame+1==Late.HitFrame) Late.Release();
        OnTime.Tick({});
        Late.Tick({});
        NormalMotion.Advance(OnTime,OnTime.FeedNumber);
        LateMotion.Advance(Late,Late.FeedNumber);
        if (Late.ContactIn()>=.075 && !NormalMotion.Grip.Racket.Equals(LateMotion.Grip.Racket,.001))
        {
            UE_LOG(LogTemp,Warning,TEXT("Backhand paths diverge %.1f ms before impact by %.3f cm"),
                Late.ContactIn()*1000, FVector::Dist(NormalMotion.Grip.Racket,LateMotion.Grip.Racket));
            return false;
        }
    }
    return Late.State==Phase::Outgoing && LateMotion.Grip.Racket.Equals(Late.Racket.Centre,.001) && Late.Racket.Offset>OnTime.Racket.Offset;
}
}

const TCHAR* ABaselineGameMode::DrillName() const { return Drills[FMath::Min(DrillFrame/DrillFrames,Count-1)].Name; }

FVector ABaselineGameMode::DrillInput()
{
    using namespace Tennis;
    const int Take=DrillFrame/DrillFrames, Frame=DrillFrame%DrillFrames;
    const Drill& D=Drills[Take];
    if (bRecorded && DrillFrame==0)
    {
        UE_LOG(LogTemp,Display,TEXT("Active recovery: %s"), CheckRecovery(Recorded[0]) ? TEXT("passed") : TEXT("failed"));
        UE_LOG(LogTemp,Display,TEXT("Lob return contacts: %s"), CheckContactHeights(Recorded[0]) ? TEXT("passed") : TEXT("failed"));
        UE_LOG(LogTemp,Display,TEXT("Descending slices: %s"), CheckCuts(Recorded[0]) ? TEXT("passed") : TEXT("failed"));
        UE_LOG(LogTemp,Display,TEXT("Last-tick backhand: %s"), CheckLateBackhand(Recorded[0]) ? TEXT("passed") : TEXT("failed"));
    }
    if (!Frame)
    {
        Match=Rally{};
        Match.Played=Take;
        Match.Start(Game);
        Game.Receive(D.Ball);
        Game.Return=D.Shot;
        History[0]=History[1]=FStrokeHistory{};
        UE_LOG(LogTemp,Display,TEXT("Challenge %d %s"),Take,D.Name);
    }
    if (Game.State==Phase::Outgoing)
        return ((FVector(-1250,0,0)-Game.Player)/75).GetClampedToMaxSize(1.);
    if (Game.State!=Phase::Incoming || Frame<D.React || Match.Hits || !Game.MissReason.IsEmpty()) return {};
    if (Frame<D.Redirect) return {0,D.InitialStick,0};
    if (Game.ReleaseIn<D.Preparation && !Game.Holding && !Game.Committed) Game.Press(D.Shot);
    if (Game.Holding && Game.ReleaseIn<=D.ReleaseAt) Game.Release();
    if (Game.Holding || Game.Committed) return {0,D.Aim,0};
    return D.Still ? FVector::ZeroVector : ((Game.Setup-Game.Player)/72).GetClampedToMaxSize(1.);
}

void ABaselineGameMode::AdvanceDrill()
{
    if (CourtCamera && bCourtLevel)
    {
        const double Side=Drills[DrillFrame/DrillFrames].Ball.Width<0 ? -1 : 1;
        const FVector Focus(-1225,Side*145,103), Offset(400,Side*330,40);
        CourtCamera->SetActorLocationAndRotation(Focus+Offset,(-Offset).Rotation());
        CourtCamera->GetCameraComponent()->SetFieldOfView(56);
    }
    else FollowPlayer(1./60);
    if (bFilm) Film(DrillFrame+1);
    if (++DrillFrame<Count*DrillFrames) return;
    PoseStream.Reset();
    UE_LOG(LogTemp,Display,TEXT("Drives complete: %d frames"),DrillFrame);
    FPlatformMisc::RequestExit(false);
}
