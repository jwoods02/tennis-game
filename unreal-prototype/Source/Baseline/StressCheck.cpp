#include "Practice.h"

namespace Tennis
{
namespace
{
constexpr double InertiaRatio=.63;

double Energy(const Ball& B)
{
    return .5*B.V.SizeSquared()+981*B.P.Z+.5*InertiaRatio*FMath::Square(BallRadius)*B.Spin.SizeSquared();
}

FVector Slip(const Ball& B)
{
    return FVector(B.V.X,B.V.Y,0)+(B.Spin^FVector(0,0,-BallRadius));
}

// Flight and bounce across the pace and spin a rally can produce, well past what the strokes ask for.
bool CheckBall()
{
    int Launches=0;
    double WorstLanding=0,WorstGain=0,WorstPhase=0;
    for (double Speed : {1400.,2000.,2600.,3200.,3800.})
    for (double Spin : {-400.,-250.,-100.,0.,150.,300.,450.,600.})
    for (double Height : {35.,100.,170.})
    for (double Distance : {1500.,1950.,2350.})
    {
        const FVector From(-Distance+900,60,Height), To(900,-140,0);
        Ball B=Ball::Launch(From,To,Speed,Spin,{});
        if (B.V.ContainsNaN() || FMath::Abs(B.V.Z)>2950) continue;
        ++Launches;
        Ball Late=B;
        Late.Fly(Step*.6);
        FVector Before{};
        for (int i=0;i<1400 && B.Bounces<2;++i)
        {
            const Ball Old=B;
            const Event E=B.Advance(false);
            if (B.P.ContainsNaN() || B.V.ContainsNaN() || B.Spin.ContainsNaN()) return false;
            WorstGain=FMath::Max(WorstGain,(Energy(B)-Energy(Old))/Energy(Old));
            if (E!=Event::Bounce) continue;
            const FVector In=Slip(Old), Out=Slip(B);
            if (Out.Size()>In.Size()+1.e-6 || (In|Out)<-1.e-6) return false;
            const double Rebound=B.V.Z/-Old.V.Z;
            if (Rebound<.5 || Rebound>.87) return false;
            if (B.Bounces==1) Before=B.Bounce;
        }
        if (B.Bounces<2) return false;
        WorstLanding=FMath::Max(WorstLanding,FVector::Dist2D(Before,To));
        for (int i=0;i<1400 && !Late.Bounces;++i) Late.Advance(false);
        WorstPhase=FMath::Max(WorstPhase,FVector::Dist2D(Before,Late.Bounce));
    }
    UE_LOG(LogTemp,Display,TEXT("Stress ball: %d launches, landing within %.1f cm, tick phase within %.2f cm, largest energy gain %.1e"),
        Launches,WorstLanding,WorstPhase,WorstGain);
    if (Launches<300 || WorstLanding>9 || WorstPhase>1 || WorstGain>1.e-7) return false;

    struct Bounce { double Dip,Angle,Kept,Apex; };
    const auto Measure=[](double Spin)
    {
        Ball B=Ball::Launch({-1150,0,90},{850,0,0},2600,Spin,{});
        Bounce Result{B.V.Z,0,0,0};
        for (int i=0;i<2400 && B.Bounces<2;++i)
        {
            const FVector Old=B.V;
            if (B.Advance()==Event::Bounce && B.Bounces==1)
            {
                Result.Angle=FMath::RadiansToDegrees(FMath::Atan2(-Old.Z,Old.Size2D()));
                Result.Kept=B.V.Size2D()/Old.Size2D();
            }
            if (B.Bounces==1) Result.Apex=FMath::Max(Result.Apex,B.P.Z);
        }
        return Result;
    };
    const Bounce Slice=Measure(-250), Flat=Measure(0), Top=Measure(250), Heavy=Measure(500);
    UE_LOG(LogTemp,Display,TEXT("Stress spin at 94 km/h: descent %.1f/%.1f/%.1f/%.1f deg, pace kept %.2f/%.2f/%.2f/%.2f, second apex %.0f/%.0f/%.0f/%.0f cm (slice/flat/topspin/heavy)"),
        Slice.Angle,Flat.Angle,Top.Angle,Heavy.Angle,Slice.Kept,Flat.Kept,Top.Kept,Heavy.Kept,Slice.Apex,Flat.Apex,Top.Apex,Heavy.Apex);
    // Topspin dips steeper, keeps more pace through the bounce and kicks up. Slice skids through low.
    return Slice.Dip<Flat.Dip && Flat.Dip<Top.Dip && Top.Dip<=Heavy.Dip &&
        Slice.Angle<Flat.Angle && Flat.Angle<Top.Angle && Top.Angle<=Heavy.Angle &&
        Flat.Kept<Top.Kept && Top.Kept<Heavy.Kept && Heavy.Kept<1 &&
        Slice.Apex<Flat.Apex && Flat.Apex<Top.Apex;
}

// Every stroke from a set position against varied feeds, charge, timing and aim.
bool CheckShots()
{
    struct Tally { int Shots=0,In=0,Net=0,Green=0,GreenIn=0; double Pace=0,Turn=0,Lowest=1.e9,Apex=0; } Strokes[4];
    const double FeedSpin[]={42,236,-127}, FeedSpeed[]={1760,2080,2550};
    for (int Shot=0;Shot<4;++Shot)
    for (double Charge : {0.,.5,1.})
    for (double Error : {-.15,-.07,0.,.07,.15})
    for (FVector Aim : {FVector(1,0,0),FVector(-1,0,0),FVector(0,1,0),FVector(.6,.8,0)})
    for (int Rotation=0;Rotation<3;++Rotation)
    for (int Pace=0;Pace<3;++Pace)
    {
        Practice G;
        G.Assist=true;
        G.State=Phase::Incoming;
        G.B=Ball::Launch({1120,0,125},{-760,99,0},FeedSpeed[Pace],FeedSpin[Rotation],{});
        G.Predict();
        if (!G.FirstBounce) return false;
        G.Plan();
        if (G.HitFrame<=G.FirstBounce) return false;
        G.Player=G.Setup;
        for (;G.Frame<G.HitFrame;++G.Frame) G.B.Advance();
        G.Return=Stroke(Shot);
        G.Charge=Charge;
        G.Error=Error;
        G.Aim=Aim;
        if (G.Strike()!=Event::Hit) return false;
        Tally& T=Strokes[Shot];
        const bool Timed=FMath::Abs(Error)<G.GreenTime();
        ++T.Shots;
        T.Green+=Timed;
        if (Charge==1 && Error==0)
        {
            T.Pace+=G.B.V.Size()*.036/36;
            T.Turn+=(G.B.Spin|(FVector::UpVector^G.B.V.GetSafeNormal2D()))/36;
        }
        for (int i=0;i<2400;++i)
        {
            const Event E=G.B.Advance();
            T.Apex=FMath::Max(T.Apex,G.B.P.Z);
            if (E==Event::Net)
            {
                ++T.Net;
                break;
            }
            if (E!=Event::Bounce) continue;
            const FVector L=G.B.Bounce;
            const bool Good=L.X>0 && L.X<=Baseline+BallRadius && FMath::Abs(L.Y)<=Sideline+BallRadius;
            T.In+=Good;
            T.GreenIn+=Good && Timed;
            if (Timed) T.Lowest=FMath::Min(T.Lowest,G.B.NetClearance);
            break;
        }
    }
    bool Valid=true;
    const TCHAR* Names[]={TEXT("topspin"),TEXT("flat"),TEXT("slice"),TEXT("lob")};
    for (int i=0;i<4;++i)
    {
        const Tally& T=Strokes[i];
        UE_LOG(LogTemp,Display,TEXT("Stress %s: %d shots, %.1f%% in, %.1f%% net, %d/%d in when timed, full swing %.0f km/h at %.0f rpm, lowest timed clearance %.0f cm, highest %.0f cm"),
            Names[i],T.Shots,100.*T.In/T.Shots,100.*T.Net/T.Shots,T.GreenIn,T.Green,T.Pace,T.Turn*60/(2*PI),T.Lowest,T.Apex);
        Valid&=T.GreenIn>.86*T.Green && T.In>.65*T.Shots && T.In<.98*T.Shots && T.Net<.17*T.Shots;
    }
    const Tally& Top=Strokes[0], &Flat=Strokes[1], &Slice=Strokes[2], &Loop=Strokes[3];
    return Valid && Flat.Net>0 && Flat.GreenIn<Flat.Green && Flat.Pace>Top.Pace && Top.Pace>Slice.Pace && Slice.Pace>Loop.Pace &&
        Top.Turn>150 && Flat.Turn>0 && Flat.Turn<.5*Top.Turn && Slice.Turn<-150 && Loop.Apex>450 && Flat.Apex<Loop.Apex;
}

double Gaussian(FRandomStream& Random)
{
    return FMath::Sqrt(-2*FMath::Loge(FMath::Max(1.e-9,double(Random.FRand()))))*FMath::Cos(2*PI*Random.FRand());
}

// A stand-in for a person: reacts late, steers by hand, prepares on the run, releases a little early
// and recovers to the middle. It measures how the court plays, not how it feels.
bool CheckManualRally(int Level,int Mode,int& Won)
{
    Rally Match;
    Match.Level=Level;
    Practice G;
    G.Settings.Values[int(Setting::Movement)]=Mode;
    FVector From{},Entry{};
    TArray<FVector> Trail;
    double Since=0,Peak=0;
    bool Feed=false;
    FRandomStream Random(80);
    Match.Start(G);
    int Shots=0,Unreachable=0,Mistimed=0,Stalled=0,Exchanges=0,Played=0,React=60;
    double Lead=.45,ReleaseAt=.05,Carry=0,Assist=0;
    FVector Aim{};
    for (int i=0;i<240*3600 && Match.Played<60;++i)
    {
        FVector Stick{};
        if (Match.Restart<=0 && !Match.FarReceiving && G.State==Phase::Incoming && G.HitFrame)
        {
            if (G.Frame>=React && !G.Holding && !G.Committed)
            {
                Stick=((G.Setup-G.Player)/60).GetClampedToMaxSize(1.);
                if (G.ReleaseIn<Lead && G.ReleaseIn>0 && G.Swing>G.Duration+.64)
                {
                    G.Press(Random.FRand()<.62 ? Stroke::Topspin : Stroke::Flat,Stick);
                    Aim=FVector(Random.FRandRange(-.3f,.6f),(Match.Opponent.Player.Y<0 ? -1 : 1)*Random.FRandRange(.5f,.95f),0);
                    ReleaseAt=.05+.055*Gaussian(Random);
                }
            }
            if (G.Holding)
            {
                Stick=Aim;
                if (G.ReleaseIn<=ReleaseAt) G.Release();
            }
        }
        else if (Match.Restart<=0 && Match.FarReceiving && G.Swing-G.Duration>PlantTime)
            Stick=((FVector(-1250,0,0)-G.Player)/95).GetClampedToMaxSize(1.);
        const FVector Before=G.Player;
        const Event E=Match.Tick(G,Stick,false);
        if (!Match.FarReceiving && G.State==Phase::Incoming && G.Frame==1)
        {
            From=G.Player;
            Entry=G.Velocity;
            Since=G.Time;
            Peak=0;
            Feed=!Match.Hits;
            Trail.Reset();
        }
        if (G.Frame%12==1) Trail.Add(G.Player-From);
        Peak=FMath::Max(Peak,G.Velocity.Size2D());
        // One line per ball reached, for Scripts/coverage.py. Log verbosity keeps it out of the check baseline.
        if (E==Event::Hit && Match.FarReceiving && Trail.Num()>3)
        {
            const FVector A=Trail[Trail.Num()/4], B=Trail[Trail.Num()/2], C=Trail[Trail.Num()*3/4];
            UE_LOG(LogTemp,Log,TEXT("Reach %d %d %d %.3f %.1f %.1f %.1f %.1f %d %.1f %.1f %.1f %.1f %.1f %.1f %.1f %.1f"),Level,Mode,int(Feed),
                G.Time-Since,G.Player.X-From.X,G.Player.Y-From.Y,Entry.X,Entry.Y,G.Side,G.Velocity.Size2D(),Peak,A.X,A.Y,B.X,B.Y,C.X,C.Y);
        }
        const bool Inside=FMath::Abs(G.Player.Y)<489 && G.Player.X>-1389 && G.Player.X<-701;
        Stalled+=Inside && G.Velocity.Size2D()>120 && FVector::Dist2D(G.Player,Before)<.5*G.Velocity.Size2D()*Step;
        if (E==Event::Hit && Match.FarReceiving)
        {
            ++Shots;
            Carry+=G.CarryDistance;
            Assist+=G.AssistDistance;
        }
        if (E==Event::Hit && !Match.FarReceiving)
        {
            Lead=Random.FRandRange(.28f,.86f);
            React=Random.RandRange(48,66);
        }
        if (Match.Played==Played) continue;
        Played=Match.Played;
        Exchanges+=Match.Hits;
        const bool Mine=G.Feedback.StartsWith(TEXT("Your"));
        Won+=Mine;
        Unreachable+=!Mine && G.Feedback.Contains(TEXT("Move"));
        Mistimed+=!Mine && G.Feedback.Contains(TEXT("release"));
    }
    UE_LOG(LogTemp,Display,TEXT("Stress manual rally on %s%s: %d/%d points won, %.1f shots a point, %d shots, %d out of reach, %d mistimed, carry %.0f cm, assist %.0f cm, stalled %d ticks"),
        Match.LevelName(),Mode==2 ? TEXT(", balanced movement") : Mode ? TEXT(", human movement") : TEXT(""),Won,Match.Played,double(Exchanges)/FMath::Max(1,Match.Played),Shots,Unreachable,Mistimed,Carry/FMath::Max(1,Shots),
        Assist/FMath::Max(1,Shots),Stalled);
    return Match.Played==60 && !Stalled && Exchanges>=8*60 && Unreachable<=.06*Shots && Assist<=AdjustmentLimit*Shots;
}

bool CheckLevels(int Mode)
{
    int Club=0, Competitive=0;
    const bool Played=CheckManualRally(0,Mode,Club);
    return CheckManualRally(1,Mode,Competitive) && Played && Club>=25 && Club<=50 &&
        Competitive>=10 && Competitive<=(Mode==0 ? 30 : 35) && Competitive<Club;
}
}

bool CheckStress()
{
    const bool Flight=CheckBall(), Shots=CheckShots();
    const bool Sharp=CheckLevels(0), Human=CheckLevels(1), Balanced=CheckLevels(2);
    UE_LOG(LogTemp,Display,TEXT("Stress checks: ball %d shots %d sharp %d human %d balanced %d"),Flight,Shots,Sharp,Human,Balanced);
    return Flight && Shots && Sharp && Human && Balanced;
}
}
