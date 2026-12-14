#include "Practice.h"

namespace Tennis
{
namespace
{
bool CheckFlight()
{
    Ball Flat=Ball::Launch({1100,0,125},{-760,0,0},2200,0,{});
    Ball Top=Flat, Under=Flat, Wind=Flat;
    Top.Spin.Y=-215;
    Under.Spin.Y=122;
    Wind.Court.Wind.Y=400;
    for (int i=0;i<95;++i)
        for (auto* BallPtr : {&Flat,&Top,&Under,&Wind}) BallPtr->Advance();
    if (!(Top.P.Z<Flat.P.Z && Flat.P.Z<Under.P.Z && Wind.P.Y>0 && Top.Spin.Size()<215)) return false;
    MatchSettings Config;
    Config.Change(Setting::Surface,1);
    Ball Fast,Grippy;
    Fast.P={-810,0,4};
    Fast.V={-1930,0,-702};
    Fast.Court=Conditions::From(Config);
    Grippy=Fast;
    Config.Change(Setting::Surface,1);
    Grippy.Court=Conditions::From(Config);
    if (Fast.Advance()!=Event::Bounce || Grippy.Advance()!=Event::Bounce) return false;
    return Fast.V.Size2D()>Grippy.V.Size2D() && Fast.V.Z<Grippy.V.Z &&
        Grippy.V.Size()<1930 && Grippy.Spin.Y<0;
}

struct ReturnSample
{
    double Charge=0, Forward=0, Pace=0, Horizontal=0, Spin=0, Error=0, Apex=0, Flight=0;
    bool In=false;
    double Net=0;
};

bool TrackReturn(const Practice& G,ReturnSample& Sample)
{
    Ball B=G.B;
    Sample.Charge=G.Charge;
    Sample.Forward=G.Delivery.Forward;
    Sample.Pace=B.V.Size()*.036;
    Sample.Horizontal=B.V.Size2D()*.036;
    Sample.Spin=B.Spin|(FVector::UpVector^B.V.GetSafeNormal2D());
    if (B.V.X<=0 || !FMath::IsNearlyEqual(Sample.Pace,G.Pace,.001) ||
        (G.Return==Stroke::Slice ? Sample.Spin>=0 : Sample.Spin<=0)) return false;
    for (int i=0;i<960;++i)
    {
        const Event E=B.Advance();
        Sample.Apex=FMath::Max(Sample.Apex,B.P.Z);
        if (E==Event::Net)
        {
            Sample.Error=FVector::Dist2D(B.P,G.Target());
            Sample.Net=B.NetClearance;
            return true;
        }
        if (E!=Event::Bounce) continue;
        Sample.Flight=(i+1)*Step;
        Sample.Net=B.NetClearance;
        Sample.Error=FVector::Dist2D(B.Bounce,G.Target());
        Sample.In=B.Bounce.X>0 && B.Bounce.X<=Baseline+BallRadius &&
            FMath::Abs(B.Bounce.Y)<=Sideline+BallRadius;
        return true;
    }
    return false;
}

bool PlayReturn(Rally Match,Practice G,Stroke Type,int Hold,double Timing,ReturnSample& Sample)
{
    const int Release=G.HitFrame-FMath::RoundToInt((Windup-Timing)/Step);
    const int Wing=G.Side;
    const FVector Contact=G.Contact;
    for (int i=0;i<960 && !Match.Played;++i)
    {
        if (G.Frame==Release-Hold) G.Press(Type);
        if (G.Frame==Release) G.Release();
        if (Match.Tick(G,{},false)!=Event::Hit) continue;
        const Ball& Opposite=Match.Opponent.B;
        const auto Reverse=[](FVector V){return FVector(-V.X,-V.Y,V.Z);};
        return Match.FarReceiving && G.Assist && G.Return==Type && G.Side==Wing && G.B.P==Contact &&
            FMath::Abs(G.Error-Timing)<=Step*.5 && G.Charge>0 && G.Charge<=1 &&
            Opposite.V==Reverse(G.B.V) && Opposite.Spin==Reverse(G.B.Spin) && TrackReturn(G,Sample);
    }
    return false;
}

bool CheckReleaseTiming()
{
    struct Attempt { int TicksLeft; bool Hit; const TCHAR* Label; };
    const Attempt Cases[]={
        {96,false,TEXT("Early release")},{94,true,TEXT("Rescued")},
        {56,true,TEXT("Early")},{55,true,TEXT("Clean")},{37,true,TEXT("Clean")},
        {19,true,TEXT("Clean")},{18,true,TEXT("Late")},{1,true,TEXT("Rescued")},
        {0,true,TEXT("Rescued")}
    };
    int ContactFrame=0;
    for (int Wing : {-1,1})
    {
        Practice Feed;
        Feed.Assist=true;
        const double Y=Wing>0 ? 99. : -81.;
        Feed.Receive({.Width=Y,.From=Y});
        if (Feed.Side!=Wing || Feed.HitFrame<=88 || (ContactFrame && Feed.HitFrame!=ContactFrame)) return false;
        ContactFrame=Feed.HitFrame;
        for (int i=0;i<ContactFrame-113;++i) Feed.Tick({});
        for (const Attempt& A : Cases)
        {
            Practice G=Feed;
            const int LoadAt=A.TicksLeft<37 ? 37 : 113;
            for (int i=113;i>LoadAt;--i) G.Tick({});
            G.Press();
            for (int i=LoadAt;i>FMath::Max(1,A.TicksLeft);--i) G.Tick({});
            if (!A.TicksLeft)
            {
                if (G.Tick({})!=Event::Hit || G.Holding || !G.Controlled || G.Error!=0 || G.Feedback!=TEXT("Rally swing")) return false;
                continue;
            }
            G.Release();
            const bool Timing=G.Committed==A.Hit && FMath::Abs(G.Error-(Windup-A.TicksLeft*Step))<1.e-6;
            Event E=Event::None;
            for (int i=0;i<360 && E!=Event::Hit && E!=Event::Miss;++i) E=G.Tick({});
            const bool Outcome=A.Hit ? E==Event::Hit && G.Frame==ContactFrame && G.B.P==Feed.Contact &&
                G.Feedback==A.Label : E==Event::Miss && G.MissReason==A.Label;
            if (!Timing || !Outcome)
            {
                UE_LOG(LogTemp,Error,TEXT("Release timing wing %d ticks %d expected %s got %s at frame %d"),
                    Wing,A.TicksLeft,A.Label,E==Event::Hit ? *G.Feedback : *G.MissReason,G.Frame);
                return false;
            }
        }
        // Crossing the planned contact just before pressing must not switch wings or reset the clock.
        for (int i=113;i>37;--i) Feed.Tick({});
        Feed.Player.Y+=Wing*180;
        Feed.Press();
        if (!Feed.Holding || Feed.Side!=Wing || Feed.HitFrame!=ContactFrame) return false;
    }
    return true;
}

bool CheckStrokeBalance(Practice Feed,Stroke Type)
{
    Feed.Return=Type;
    Feed.Charge=.6;
    Feed.Player=Feed.Setup;
    for (;Feed.Frame<Feed.HitFrame;++Feed.Frame) Feed.B.Advance();
    Practice Moving=Feed, Wide=Feed;
    Moving.Balance=.45;
    Wide.Player.Y-=Feed.Side*36;
    ReturnSample Set, Rushed, Stretch;
    if (Feed.Strike()!=Event::Hit || Moving.Strike()!=Event::Hit || Wide.Strike()!=Event::Hit ||
        !TrackReturn(Feed,Set) || !TrackReturn(Moving,Rushed) || !TrackReturn(Wide,Stretch)) return false;
    UE_LOG(LogTemp,Display,TEXT("Mixed balance %d/%d set/unsteady/wide: pace %.1f/%.1f/%.1f target cm %.1f/%.1f/%.1f"),
        Feed.Side,int(Type),Set.Pace,Rushed.Pace,Stretch.Pace,Set.Error,Rushed.Error,Stretch.Error);
    return Set.Forward>FMath::Max(Rushed.Forward,Stretch.Forward) && Set.Pace>FMath::Max(Rushed.Pace,Stretch.Pace) &&
        Set.Error<FMath::Min(Rushed.Error,Stretch.Error);
}

bool CheckLobTargets()
{
    int Trials=0, RushedOut=0;
    double Clearance=1.e9, Low=1.e9, High=0;
    for (int Wing : {-1,1})
    for (int Pace=0;Pace<3;++Pace)
    for (int Spin=0;Spin<3;++Spin)
    {
        Practice Feed;
        constexpr double Speeds[]={2080,1760,2550}, Spins[]={42,236,-127};
        Feed.Assist=true;
        Feed.Receive({.Width=(Wing>0 ? 99. : -81.)*1880/2320,.Pace=Speeds[Pace],.Spin=Spins[Spin]});
        Feed.Return=Stroke::Lob;
        if (Feed.Side!=Wing || !Feed.FirstBounce || Feed.HitFrame<=Feed.FirstBounce) return false;
        Feed.Player=Feed.Setup;
        for (;Feed.Frame<Feed.HitFrame;++Feed.Frame) Feed.B.Advance();
        const FVector Targets[]={{0,0,0},{-1,0,0},{1,0,0},{-.6,-.8*Wing,0},{0,1,0},{0,-1,0}};
        for (FVector Aim : Targets)
        for (int Rush : {-1,0,1})
        {
            Practice Setup=Feed;
            Setup.Aim=Aim;
            if (Rush)
            {
                Setup.Balance=.45;
                Setup.Error=Rush*.12;
                Setup.Player.Y-=Wing*36;
                Setup.Velocity={Rush*240.,Wing*430.,0};
            }
            ReturnSample Last;
            for (double Charge : {0.,.25,.5,.75,1.})
            {
                Practice G=Setup;
                G.Charge=Charge;
                ReturnSample Shot;
                if (G.Strike()!=Event::Hit || !TrackReturn(G,Shot) || (!Rush && !Shot.In) ||
                    Shot.Pace<=Last.Pace || Shot.Horizontal<=Last.Horizontal || (Charge>0 && Shot.Flight>=Last.Flight))
                {
                    UE_LOG(LogTemp,Error,TEXT("Lob failure: wing %d feed %d/%d aim %.1f/%.1f rush %d charge %.2f pace %.2f -> %.2f"),
                        Wing,Pace,Spin,Aim.X,Aim.Y,Rush,Charge,Last.Pace,Shot.Pace);
                    return false;
                }
                ++Trials;
                RushedOut+=!Shot.In;
                Clearance=FMath::Min(Clearance,Shot.Net);
                Low=FMath::Min(Low,Shot.Apex);
                High=FMath::Max(High,Shot.Apex);
                Last=Shot;
            }
        }
    }
    UE_LOG(LogTemp,Display,TEXT("Mixed lobs: %d trials, %d rushed out, lowest clearance %.0f cm, apex %.0f to %.0f cm"),
        Trials,RushedOut,Clearance,Low,High);
    return true;
}

bool CheckPlacement()
{
    for (int Wing : {-1,1})
    {
        Practice Feed;
        Feed.Settings.Values[int(Setting::Movement)]=2;
        Feed.Assist=true;
        const double Lane=Wing>0 ? 99. : -81.;
        Feed.Receive({.Width=Lane,.From=Lane});
        if (Feed.Side!=Wing || Feed.HitFrame<193) return false;
        double Short=0;
        for (int Ticks : {16,154})
        {
            Practice G=Feed;
            const FVector Aim(0,-Wing,0);
            while (G.Frame<G.HitFrame-37-Ticks) G.Tick({});
            if (!G.Press(Stroke::Topspin,Aim)) return false;
            for (int i=0;i<Ticks;++i) G.Tick(Aim);
            G.Release();
            while (G.Frame<G.HitFrame && G.State==Phase::Incoming) G.Tick({});
            if (G.State!=Phase::Outgoing) return false;
            for (int i=0;i<720 && !G.B.Bounces;++i)
                if (G.B.Advance()==Event::Net) return false;
            const FVector At=G.B.Bounce;
            UE_LOG(LogTemp,Display,TEXT("Topspin wing %d hold %.0f ms: depth %.0f width %.0f cm"),Wing,Ticks*Step*1000,At.X,At.Y);
            if (!G.B.Bounces || -Wing*At.Y<335 || FMath::Abs(At.Y)>Sideline || At.X>Baseline) return false;
            if (Ticks==16)
            {
                Short=At.X;
                if (Short<360 || Short>640) return false;
            }
            else if (At.X<Short+220) return false;
        }
        Practice Cut=Feed;
        Cut.Player=Cut.Setup;
        Cut.Return=Stroke::Slice;
        Cut.Charge=1;
        for (;Cut.Frame<Cut.HitFrame;++Cut.Frame) Cut.B.Advance();
        if (Cut.Strike()!=Event::Hit || Cut.B.Spin.Z*Wing<65) return false;
        const FVector From=Cut.B.P, To=Cut.Target();
        double Bend=0;
        for (int i=0;i<720 && !Cut.B.Bounces;++i)
        {
            if (Cut.B.Advance()==Event::Net) return false;
            const double Straight=FMath::Lerp(From.Y,To.Y,(Cut.B.P.X-From.X)/(To.X-From.X));
            Bend=FMath::Max(Bend,Wing*(Straight-Cut.B.P.Y));
        }
        UE_LOG(LogTemp,Display,TEXT("Slice wing %d bend %.1f cm, target error %.1f cm"),Wing,Bend,FVector::Dist2D(To,Cut.B.Bounce));
        if (!Cut.B.Bounces || Bend<15 || FVector::Dist2D(To,Cut.B.Bounce)>35) return false;
    }
    return true;
}

bool CheckWindows()
{
    bool Valid=true;
    for (int Wing : {-1,1})
    for (bool Lob : {false,true})
    {
        Practice Feed;
        Feed.Assist=true;
        Feed.Settings.Values[int(Setting::Movement)]=2;
        Feed.RunCap=Athletics::For(Feed.Settings).Top;
        const double Lane=Wing>0 ? 99. : -81.;
        Feed.Receive({.Depth=Lob ? 925. : 770.,.Width=Lane,.Height=105,
            .Pace=Lob ? 1710. : 2050.,.Spin=Lob ? 138. : 55.,.From=Lane});
        if (!Feed.Path.IsValidIndex(Feed.ApexFrame+55) || Feed.FirstBounce+55>=Feed.ApexFrame) return false;
        int Last=0;
        double Margin=0, RisePace=0;
        for (int PhaseOffset : {-55,0,55})
        {
            Practice G=Feed;
            G.Player.X=Feed.Path[Feed.ApexFrame+PhaseOffset].X-50;
            if (G.Player.X < -BackLimit || G.Player.X > -655) return false;
            G.HitFrame=0;
            G.Plan();
            const int Plan=G.HitFrame;
            if (!G.Press(Stroke::Flat) || !Feed.Path.IsValidIndex(Plan)) return false;
            for (int i=0;i<Plan;++i)
            {
                if (G.Holding && G.ReleaseIn<=0) G.Release();
                G.Tick({0,-Wing,0});
            }
            UE_LOG(LogTemp,Display,TEXT("Window %s %d %s: %.0f ms from apex, height %.0f cm, depth %.0f cm, green %.0f ms, pace %.1f km/h"),
                Lob ? TEXT("lob") : TEXT("drive"),Wing,G.WindowName(),1000*G.FromApex(),G.Contact.Z,-G.Contact.X,1000*G.GreenTime(),G.Pace);
            Valid&=G.State==Phase::Outgoing && G.Side==Wing && G.Frame==Plan && G.InGreen() &&
                G.Contact.Equals(Feed.Path[Plan],.01) && FMath::Abs(G.FromApex()-PhaseOffset*Step)<.10 && Plan>Last+22;
            Valid&=G.GreenTime()>Margin && (PhaseOffset!=0 || G.GreenTime()==Green*G.TimingScale());
            if (PhaseOffset<0) RisePace=G.Pace;
            if (Lob && PhaseOffset>0) Valid&=G.Pace<RisePace;
            Margin=G.GreenTime();
            Last=Plan;
        }
    }
    return Valid;
}

bool CheckMixedReturns()
{
    Rally Match;
    Match.Random.Initialize(481);
    bool Valid=CheckLobTargets() && CheckPlacement();
    for (int Wing : {-1,1})
    {
        Practice Feed;
        // Keep the opener within one adjustment so the same neutral input works at all hold lengths.
        int Tries=0;
        do
        {
            Match.Start(Feed);
            if (++Tries>128) return false;
        }
        while (Feed.Side!=Wing || Feed.ReleaseIn<.85 || FVector::Dist2D(Feed.Setup,Feed.Player)>30);
        ReturnSample Full[4];
        for (Stroke Type : {Stroke::Topspin,Stroke::Flat,Stroke::Slice,Stroke::Lob})
        {
            Valid&=CheckStrokeBalance(Feed,Type);
            ReturnSample Previous;
            for (int Hold : {36,96,156})
            {
                ReturnSample Clean, Early, Late;
                if (!PlayReturn(Match,Feed,Type,Hold,0,Clean) || !PlayReturn(Match,Feed,Type,Hold,-.12,Early) ||
                    !PlayReturn(Match,Feed,Type,Hold,.12,Late))
                {
                    UE_LOG(LogTemp,Error,TEXT("Mixed input failure: wing %d stroke %d hold %d"),Wing,int(Type),Hold);
                    Valid=false;
                    continue;
                }
                const bool Power=Clean.Charge>Previous.Charge && Clean.Charge==Early.Charge &&
                    Clean.Charge==Late.Charge && Clean.Forward>Previous.Forward &&
                    Clean.Pace>Previous.Pace && Clean.Horizontal>Previous.Horizontal &&
                    FMath::Abs(Clean.Spin)>FMath::Abs(Previous.Spin);
                const bool Timing=Clean.In && Clean.Error<FMath::Min(Early.Error,Late.Error) &&
                    Clean.Forward>FMath::Max(Early.Forward,Late.Forward);
                UE_LOG(LogTemp,Display,TEXT("Mixed stroke %d/%d hold %d: charge %.2f forward %.0f pace %.1f horizontal %.1f spin %.1f apex %.1f flight %.2f target cm %.1f/%.1f/%.1f power %d timing %d"),
                    Wing,int(Type),Hold,Clean.Charge,Clean.Forward,Clean.Pace,Clean.Horizontal,Clean.Spin,Clean.Apex,
                    Clean.Flight,Early.Error,Clean.Error,Late.Error,Power,Timing);
                Valid&=Power && Timing;
                Previous=Clean;
            }
            Full[int(Type)]=Previous;
        }
        const auto& Top=Full[int(Stroke::Topspin)];
        const auto& Flat=Full[int(Stroke::Flat)];
        const auto& Loop=Full[int(Stroke::Lob)];
        Valid&=Flat.Spin<Top.Spin && Loop.Spin>0 && Loop.Spin<Top.Spin && Loop.Apex>Top.Apex;
    }
    return Valid;
}

}

bool CheckStrokes()
{
    const bool Flight=CheckFlight(), Timing=CheckReleaseTiming(), Returns=CheckMixedReturns(), Windows=CheckWindows();
    UE_LOG(LogTemp,Display,TEXT("Stroke checks: flight %d release timing %d returns %d windows %d"),Flight,Timing,Returns,Windows);
    return Flight && Timing && Returns && Windows;
}
}
