#include "Athlete.h"

namespace Tennis
{
namespace
{
bool CheckBackhandGrip()
{
    for (int Hold : {12,78,185})
    {
        Practice G;
        G.Settings={{2,0,0,0,0,0,0,0}};
        G.Feed();
        bool Joined=false,Released=false;
        double LastGrip=0;
        for (int i=0;i<700;++i)
        {
            if (G.Frame==G.HitFrame-37-Hold && G.State==Phase::Incoming) G.Press();
            if (G.Holding && G.ReleaseIn<=0) G.Release();
            G.Tick(FVector::ZeroVector);
            const Pose P(G);
            const double Gap=FVector::Dist(P.Hands[0],P.Hands[1]+P.Axis*8);
            if (G.Side!=-1 || (i==0 && Gap<20) || FMath::Abs(P.SupportGrip-LastGrip)>.1)
            {
                UE_LOG(LogTemp,Error,TEXT("Grip transition at %d: %.3f to %.3f gap %.2f"),i,LastGrip,P.SupportGrip,Gap);
                return false;
            }
            if ((P.SupportGrip==1 || (i+1==G.HitFrame && G.State==Phase::Outgoing)) && Gap>.01)
            {
                UE_LOG(LogTemp,Error,TEXT("Grip separation at %d: %.2f"),i,Gap);
                return false;
            }
            Joined|=P.SupportGrip==1 && G.Frame<G.HitFrame;
            Released|=Joined && G.State!=Phase::Incoming && Gap>20;
            LastGrip=P.SupportGrip;
            for (int Arm=0;Arm<2;++Arm)
                if (FVector::Dist(P.Shoulders[Arm],P.Hands[Arm])>70.01)
                {
                    UE_LOG(LogTemp,Error,TEXT("Grip reach at %d arm %d: %.2f"),i,Arm,FVector::Dist(P.Shoulders[Arm],P.Hands[Arm]));
                    return false;
                }
        }
        UE_LOG(LogTemp,Display,TEXT("Grip hold %d pace %.1f joined %d released %d"),Hold,G.Pace,Joined,Released);
        if (!G.Pace || !Joined || !Released) return false;
    }
    return true;
}

bool CheckFinish()
{
    for (int Wing : {-1,1})
    {
        Practice G;
        G.Side=Wing;
        G.Load=G.Charge=1;
        G.Swing=G.Duration+.29;
        const Pose Drive(G);
        if (Drive.Hands[1].Z<=Drive.Chest.Z || (Drive.Hands[1].Y-Drive.Chest.Y)*Wing>=0) return false;
        G.Return=Stroke::Slice;
        const Pose Slice(G);
        if (Slice.Hands[1].Z>=Slice.Chest.Z || Slice.SupportGrip!=0) return false;
    }
    return true;
}

bool CheckPreparation()
{
    Practice G;
    G.Settings={{2,0,0,0,0,0,0,0}};
    G.Feed();
    const int ContactFrame=G.HitFrame;
    while (G.Frame<ContactFrame-111) G.Tick(FVector::ZeroVector);
    const Pose Before(G);
    UE_LOG(LogTemp,Display,TEXT("Preparation: turn %.1f racket X %.1f"),Before.Turn,Before.Racket.X-G.Player.X);
    if (G.Charge!=0 || Before.Turn>-55 || Before.Racket.X>G.Player.X) return false;
    G.Press();
    while (G.ReleaseIn>0) G.Tick(FVector::ZeroVector);
    const Pose Loaded(G);
    G.Release();
    const double Jump=FVector::Dist(Loaded.Racket,Pose(G).Racket);
    if (Jump>1)
    {
        UE_LOG(LogTemp,Error,TEXT("Racket jump at release %.2f cm"),Jump);
        return false;
    }
    while (G.Frame<ContactFrame && G.State==Phase::Incoming) G.Tick(FVector::ZeroVector);
    const Pose Impact(G);
    for (int i=0;i<36;++i) G.Tick(FVector::ZeroVector);
    UE_LOG(LogTemp,Display,TEXT("Backhand shoulders: before input %.1f, contact %.1f, follow %.1f"),
        Before.Turn,Impact.Turn,Pose(G).Turn);
    return G.State==Phase::Outgoing && FMath::Abs(Impact.Hips)<FMath::Abs(Impact.Turn)
        && Impact.Turn<-35 && Pose(G).Turn>0;
}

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
    Machine Config;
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

bool CheckRunningContact()
{
    for (int Wing : {1,-1})
    {
        bool Running=false;
        const int Press=Wing>0 ? 72 : 76;
        Practice G;
        G.Settings={{Wing==1 ? 4 : 5,0,0,2,0,0,0,0}};
        G.Toggle();
        for (int Frame=0;Frame<700 && !G.Attempts;++Frame)
        {
            if (Frame==Press) G.Press();
            if (G.Holding && G.ReleaseIn<=0) G.Release();
            const auto E=G.Tick(Frame<Press ? FVector(0,Wing,0) : FVector::ZeroVector);
            if (E!=Event::Hit) continue;
            const double Position=G.Player.Y;
            const double Gap=FVector::Dist(Pose(G).Racket,G.B.P);
            for (int i=0;i<24;++i) G.Tick(FVector::ZeroVector);
            const double Follow=Wing*(G.Player.Y-Position);
            UE_LOG(LogTemp,Display,TEXT("Running contact: wing %d press %d speed %.0f follow %.0f gap %.1f"),
                Wing,Press,G.SpeedAtHit,Follow,Gap);
            Running=G.Side==Wing && G.SpeedAtHit>140 && Follow>13 && G.ImpactBalance<.95 && Gap<5;
            break;
        }
        if (!Running) return false;
    }
    return true;
}

bool CheckMachine()
{
    int Failures=0,Count=0;
    double Lowest=1000,Highest=0;
    Practice G;
    for (int Pace=0;Pace<3;++Pace)
    for (int Spin=0;Spin<3;++Spin)
    for (int Depth=0;Depth<3;++Depth)
    for (int Arc=0;Arc<2;++Arc)
    for (int Surface=0;Surface<3;++Surface)
    for (int Air=0;Air<4;++Air)
    for (int Placement : {1,2,3,4,5})
    {
        G.Settings={{Placement,Depth,Spin,Pace,Arc,Surface,Air,0}};
        G.Feed();
        ++Count;
        if (!G.FirstBounce || G.HitFrame<=G.FirstBounce || G.Contact.Z>162 || G.Contact.Z<28)
        {
            if (Failures<8)
                UE_LOG(LogTemp,Display,TEXT("Bad feed pace %d spin %d depth %d arc %d surface %d air %d: bounce %d hit %d height %.0f"),
                    Pace,Spin,Depth,Arc,Surface,Air,G.FirstBounce,G.HitFrame,G.Contact.Z);
            ++Failures;
        }
        Lowest=FMath::Min(Lowest,G.Contact.Z);
        Highest=FMath::Max(Highest,G.Contact.Z);
    }
    UE_LOG(LogTemp,Display,TEXT("Machine: %d feeds, %d unreachable, heights %.1f to %.1f"),Count,Failures,Lowest,Highest);
    return !Failures;
}

bool CheckReturns()
{
    int Errors=0;
    for (int Wing=1;Wing<=2;++Wing)
    for (int Incoming=0;Incoming<3;++Incoming)
    for (int Shot=0;Shot<3;++Shot)
    {
        Practice G;
        G.Settings={{Wing,0,Incoming,0,0,0,0,Shot}};
        G.Toggle();
        G.Press();
        double Gap=1000;
        for (int i=0;i<1000 && !G.Attempts;++i)
        {
            if (G.Holding && G.ReleaseIn<=0) G.Release();
            if (G.Tick(FVector::ZeroVector)==Event::Hit)
                Gap=FVector::Dist(Pose(G).Racket,G.B.P);
        }
        if (G.In!=1 || Gap>5 || G.Side!=(Wing==1 ? 1 : -1)) ++Errors;
        UE_LOG(LogTemp,Display,TEXT("Return %d/%d/%d: %s, height %.1f, gap %.1f, clearance %.1f, pace %.0f"),
            Wing,Incoming,Shot,*G.Feedback,G.ContactHeight,Gap,G.B.NetClearance,G.Pace);
    }
    return !Errors;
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
        if (E==Event::Net) return false;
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
    G.Settings.Values[int(Setting::Return)]=int(Type);
    const int Release=G.HitFrame-FMath::RoundToInt((Windup-Timing)/Step);
    const int Wing=G.Side;
    const FVector Contact=G.Contact;
    for (int i=0;i<960 && !Match.Played;++i)
    {
        if (G.Frame==Release-Hold) G.Press();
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
        {76,false,TEXT("Early release")},{75,true,TEXT("Rescued")},
        {56,true,TEXT("Early")},{55,true,TEXT("Clean")},{37,true,TEXT("Clean")},
        {19,true,TEXT("Clean")},{18,true,TEXT("Late")},{1,true,TEXT("Rescued")},
        {0,false,TEXT("Late release")},{-1,false,TEXT("Late release")}
    };
    int ContactFrame=0;
    for (int Wing : {-1,1})
    {
        Practice Feed;
        Feed.Rallying=Feed.Assist=Feed.ModelStroke=true;
        Feed.State=Phase::Incoming;
        const double Y=Wing>0 ? 99. : -81.;
        Feed.B=Ball::Launch({1120,Y,125},{-760,Y,0},2080,42,{});
        Feed.Predict();
        Feed.PlanRally();
        if (Feed.Side!=Wing || Feed.HitFrame<=88 || (ContactFrame && Feed.HitFrame!=ContactFrame)) return false;
        ContactFrame=Feed.HitFrame;
        for (int i=0;i<ContactFrame-88;++i) Feed.Tick({});
        for (const Attempt& A : Cases)
        {
            Practice G=Feed;
            const int LoadAt=A.TicksLeft<37 ? 37 : 88;
            for (int i=88;i>LoadAt;--i) G.Tick({});
            G.Press();
            for (int i=LoadAt;i>A.TicksLeft;--i) G.Tick({});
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
        for (int i=88;i>37;--i) Feed.Tick({});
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

bool CheckLoopTargets()
{
    int Trials=0, RushedOut=0;
    double Clearance=1.e9, Low=1.e9, High=0;
    for (int Wing : {-1,1})
    for (int Pace=0;Pace<3;++Pace)
    for (int Spin=0;Spin<3;++Spin)
    {
        Practice Feed;
        Feed.Settings={{Wing>0 ? 1 : 2,0,Spin,Pace,0,0,0,int(Stroke::Loop)}};
        Feed.Rallying=Feed.Assist=Feed.ModelStroke=true;
        Feed.Feed();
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
                    UE_LOG(LogTemp,Error,TEXT("Loop failure: wing %d feed %d/%d aim %.1f/%.1f rush %d charge %.2f pace %.2f -> %.2f"),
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
    UE_LOG(LogTemp,Display,TEXT("Mixed loops: %d trials, %d rushed out, lowest clearance %.0f cm, apex %.0f to %.0f cm"),
        Trials,RushedOut,Clearance,Low,High);
    return true;
}

bool CheckMixedReturns()
{
    Rally Match;
    Match.Mixed=true;
    Match.Random.Initialize(481);
    bool Valid=CheckLoopTargets();
    for (int Wing : {-1,1})
    {
        Practice Feed;
        // Keep the opener within one adjustment so the same neutral input works at all hold lengths.
        int Tries=0;
        do
        {
            Match.Start(Feed);
            if (++Tries>128 || !Feed.ModelStroke || !Match.Opponent.ModelStroke) return false;
        }
        while (Feed.Side!=Wing || Feed.ReleaseIn<.85 || FVector::Dist2D(Feed.Setup,Feed.Player)>30);
        ReturnSample Full[4];
        for (Stroke Type : {Stroke::Topspin,Stroke::Flat,Stroke::Slice,Stroke::Loop})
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
        const auto& Loop=Full[int(Stroke::Loop)];
        Valid&=Flat.Spin<Top.Spin && Top.Spin<Loop.Spin && Loop.Apex>Top.Apex;
    }
    return Valid;
}

bool CheckRun()
{
    Practice G;
    G.Player.Y=-300;
    for (auto& F : G.Feet) F.At.Y-=300;
    G.Toggle();
    bool Carried=false;
    for (int Frame=0;Frame<960 && !G.Attempts;++Frame)
    {
        if (Frame==72) G.Press();
        if (G.Holding && G.ReleaseIn<=0) G.Release();
        G.Tick(Frame<120 ? FVector(0,1,0) : FVector::ZeroVector);
        if (Frame==100) Carried=G.Velocity.Y>180 && G.Load>0 && G.Aim.IsNearlyZero();
    }
    UE_LOG(LogTemp,Display,TEXT("Run: %s, carried %d, position %.0f, target %.0f, hit speed %.0f"),
        *G.Feedback,Carried,G.Player.Y,G.Setup.Y,G.SpeedAtHit);
    return Carried && G.In==1;
}
}

bool CheckPractice()
{
    const bool GripOK=CheckBackhandGrip() && CheckPreparation() && CheckFinish();
    UE_LOG(LogTemp,Display,TEXT("Backhand grip: %d"),GripOK);
    const bool FlightOK=CheckFlight() && GripOK;
    const bool MovingOK=CheckRunningContact();
    UE_LOG(LogTemp,Display,TEXT("Ball forces %d running contact %d"),FlightOK,MovingOK);
    const bool MachineOK=CheckMachine();
    const bool ReturnsOK=CheckReturns();
    const bool TimingOK=CheckReleaseTiming();
    UE_LOG(LogTemp,Display,TEXT("Paired rally release timing %d"),TimingOK);
    const bool MixedOK=CheckMixedReturns();
    const bool RunOK=CheckRun();
    struct Case
    {
        double ReleaseIn, StartY, Direction;
        bool Hit;
    };
    const Case Shots[] = {
        {0,0,0,true}, {.067,-64,-1,true}, {-.062,72,1,true},
        {.24,0,0,false}, {-.14,0,0,false}, {0,300,0,false}
    };
    for (const auto& Shot : Shots)
    {
        Practice G;
        G.Player.Y=Shot.StartY;
        for (Foot& F : G.Feet) F.At.Y+=Shot.StartY;
        G.Toggle();
        G.Press();
        bool Hit=false;
        for (int Frame=0;Frame<960 && !G.Attempts;++Frame)
        {
            if (G.Holding && G.ReleaseIn<=Shot.ReleaseIn) G.Release();
            if (G.Tick({0,Shot.Direction,0})==Event::Hit)
            {
                Hit=true;
                const Pose Body(G);
                if (FVector::Dist(G.B.P,Body.Racket)>5 || G.B.V.X<=0) return false;
            }
        }
        UE_LOG(LogTemp,Display,TEXT("Practice case: %.0f ms, start %.0f, hit %d, %s"),
            Shot.ReleaseIn*1000,Shot.StartY,Hit,*G.Feedback);
        if (Hit!=Shot.Hit || G.Attempts!=1 || G.In!=int(Shot.Hit)) return false;
        if (Hit && Shot.Direction*G.B.P.Y<0) return false;
    }

    Practice G;
    G.Press();
    for (int i=0;i<16;++i) G.Tick(FVector::ZeroVector);
    const Pose Tap(G);
    for (int i=0;i<154;++i) G.Tick(FVector::ZeroVector);
    const Pose Full(G);
    UE_LOG(LogTemp,Display,TEXT("Wind-up: %.1f to %.1f degrees, racket travel %.1f cm"),
        Tap.Turn, Full.Turn, Tap.Racket.X-Full.Racket.X);
    if (Tap.Turn>15 || Full.Turn<85 || Tap.Racket.X-Full.Racket.X<90) return false;
    G.Release();
    for (int i=0;i<240;++i) G.Tick(FVector::ZeroVector);
    if (G.Attempts || FMath::Abs(Pose(G).Turn)>1) return false;
    return MachineOK && ReturnsOK && TimingOK && MixedOK && RunOK && FlightOK && MovingOK;
}
}
