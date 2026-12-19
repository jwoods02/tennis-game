#include "Athlete.h"

namespace Tennis
{
void Rally::OpenRally(Practice& Near)
{
    Near.RunCap=AthleteLimits::For(Near.Settings.Get(Setting::Movement)).Speed;
    for (int Try=0;Try<8;++Try)
    {
        const double Sign=Random.FRand()<.5 ? -1. : 1.;
        const double Lane=Sign*(Played==0 ? 117. : Random.FRandRange(67.f,275.f));
        const double Start=Random.FRandRange(-202.f,10.f);
        const bool Deep=Played && Random.FRand()<.44;
        const double Pace=Deep ? Random.FRandRange(2450.f,2800.f) : Random.FRandRange(2070.f,2470.f);
        const double Depth=Deep ? Random.FRandRange(913.f,1060.f) : Random.FRandRange(694.f,906.f);
        const double Spin=Deep ? Random.FRandRange(137.f,221.f) : Random.FRandRange(111.f,212.f);
        Near.Receive({.Depth=Depth,.Width=Lane,.Height=Deep ? 118. : 103.,.Pace=Pace,.Spin=Spin,.From=Start});
        if (!Near.FirstBounce || !Near.HitFrame) continue;
        const FVector Bounce=Near.Path[Near.FirstBounce];
        if (Bounce.X< -Baseline+15. || Bounce.X>=0 || FMath::Abs(Bounce.Y)>Sideline-12.) continue;
        if (Near.ContactIn()>1.1 && Near.Contact.Z>=53 && Near.Contact.Z<137 &&
            FVector::Dist2D(Near.Player,Near.Setup)<287) return;
    }
    Near.Receive({.Depth=825,.Width=96,.Height=102,.Pace=2140,.Spin=164});
}

void Rally::SetFeed()
{
    auto& G=Opponent;
    G.State=Phase::Feeding;
    constexpr int TossSteps=96;
    G.Duration=TossSteps*Step;
    G.Swing=0.;
    G.Contact=G.B.P;
    G.Charge=.28;
    G.Quality=1.;
    G.RunCap=AthleteLimits::For(G.Settings.Get(Setting::Movement)).Speed;
    const auto& Bank=*G.Settings.Athletes;
    auto& Plan=G.Motion.Plan;
    Plan.Lead=.49;
    Plan.PathScale=.78;
    double Best=BIG_NUMBER;
    for (int I : Bank.Strokes[1])
    {
        const auto& C=Bank.Clips[I];
        if (C.Kind!=MotionKind::Drive || C.QualityCost>15.) continue;
        const FVector Reach=C.Palm+C.Shaft*Racquet::PalmToCenter+FVector(BallRadius,0,0);
        const FVector Hand=C.At(-G.Duration).Joint(19)+C.Position(-G.Duration)*Plan.PathScale;
        const double Cost=FVector::Dist(Reach,FVector(47,96,G.Contact.Z))+.11*C.Entry.Size2D()+
            .10*C.Exit.Size2D()+.32*FVector::Dist(Hand,FVector(36,34,125))+C.Effort*12.;
        if (Cost>=Best) continue;
        Best=Cost;
        Plan.Shot=I;
        Plan.PredictedReach=Reach;
        Plan.Exit=C.Release;
    }
    Plan.Target=G.Contact-Plan.PredictedReach;
    Plan.Target.Z=0;
    G.Player=Plan.Target+Plan.Path(Bank,-G.Duration);
    G.Velocity=Plan.Pace(Bank,-G.Duration);
    const auto& C=Bank.Clips[Plan.Shot];
    const FVector Hand=G.Player+C.At(-G.Duration).Joint(19);
    const Ball Intended=G.B;
    G.B.Spin=FVector::ZeroVector;
    G.B.V=(G.Contact-Hand)/G.Duration-FVector::UpVector*(490.5*G.Duration);
    G.Racket=RacketImpact::Solve(G.B,Intended,1);
    G.Racket.Axis=FVector::VectorPlaneProject(C.Shaft,G.Racket.Normal).GetSafeNormal();
    G.Racket.Centre=G.Contact-G.Racket.Normal*BallRadius;
    G.Motion.Arc.Fit(Plan,C,G.Duration,Plan.Target,Plan.Pace(Bank,0.),G.Racket);
    for (int I=0;I<TossSteps;++I) G.B.Fly(-Step);
}

void Rally::Tactics(Practice& Receiver,const Practice& Sender)
{
    const bool Club=Level==0 && &Receiver==&Opponent;
    const double Left=Receiver.ContactIn();
    const double Gap=FVector::Dist2D(Receiver.Player,Receiver.Setup);
    const double Pace=Gap/FMath::Max(.12,Left);
    const double Stretch=FMath::SmoothStep(195.,447.,Pace);
    const double Rush=FMath::SmoothStep(.16,.63,.78-Left);
    const double Pressure=FMath::Max3(Stretch,Rush,FMath::SmoothStep(340.,547.,Receiver.Velocity.Size2D()));
    const double Pattern=WideDrives[int(FarReceiving)];
    const double Threat=FMath::SmoothStep(89.,126.,Sender.Pace)*FMath::SmoothStep(206.,368.,FMath::Abs(Receiver.Contact.Y));
    const bool Low=Receiver.Contact.Z<65.;
    const bool StepIn=Receiver.Contact.X>-1075. && Receiver.Contact.Z>81.;
    const bool Attack=Pressure<.38 && (StepIn || (Receiver.Contact.Z>94. && Receiver.Contact.Z<137.));
    const double Track=Sender.Player.Y+.22*Sender.Velocity.Y;
    const bool Returning=Sender.Player.Y*Sender.Velocity.Y<0 && FMath::Abs(Sender.Velocity.Y)>157.;
    const bool Behind=Returning && Pressure<.57 && Random.FRand()<(Club ? .21 : .41);
    const bool Spread=FMath::Abs(Track)>94.;
    const double Cross=Receiver.Contact.Y>=0 ? -1. : 1.;
    const bool Open=Spread && !Behind && Random.FRand()<(Attack ? .94 : .69);
    const bool Body=!Open && !Behind && !Attack && Random.FRand()<.15;
    const bool Angle=!Body && !Behind && !Low && !Attack && Pressure<.53 && Random.FRand()<.25;
    const double Side=Behind ? FMath::Sign(Sender.Velocity.Y) : Open ? FMath::Sign(Track) :
        (Angle || Random.FRand()<.72 ? Cross : -Cross);
    const double Roll=Random.FRand();
    const bool Counter=Threat>.31 && !Angle && !Behind && Roll<.25+.58*Pattern;
    const bool Punch=Counter && !Low && Receiver.Contact.Z>77. && Pressure<.75 && Left>.40;
    const bool Lob=Roll<(Sender.Player.X>-919 ? .64 : .028+.12*Pressure);
    const bool Cut=!Lob && !Angle && (Low ? Roll<.42 : Roll<.10+.23*Pressure);
    const bool Drive=!Lob && !Cut && !Low && !Angle && (Attack ? Roll>.33 : Roll>.87 && Pressure<.25);
    const Stroke Type=Counter ? (Punch ? Stroke::Flat : Low || Roll<.39 ? Stroke::Slice : Stroke::Topspin) :
        Lob ? Stroke::Lob : Cut ? Stroke::Slice : Drive ? Stroke::Flat : Stroke::Topspin;
    Decision=Counter ? (Punch ? TEXT("counterattack") : Low ? TEXT("skid crosscourt") : TEXT("change direction")) :
        Behind ? TEXT("behind recovery") : Lob ? TEXT("high reset") : Body ? TEXT("jam the body") :
        Angle ? TEXT("short crosscourt") : Cut ? TEXT("low slice") : Open ? TEXT("open court") :
        Attack ? TEXT("step in") : Pressure>.5 ? TEXT("buy time") : TEXT("build crosscourt");
    const double MaxWidth=(Club ? .84 : 1.)*(1.-.28*Pressure);
    const double Width=Angle || Behind || Open ? MaxWidth : MaxWidth*Random.FRandRange(.51f,.91f);
    const double Y=Body ? FMath::Clamp(-Track/360.,-.82,.82) : Side*Width*(Lob ? .64 : 1.);
    const double X=Angle ? -.19 : Cut ? Random.FRandRange(-.21f,.67f) :
        Lob || Pressure>.54 ? .61 : Attack && !Club ? Random.FRandRange(-.21f,.32f) : Random.FRandRange(.04f,.8f);
    if (Counter)
    {
        const double Lane=Spread ? FMath::Sign(Track) : Roll>.28 ? Cross : -Cross;
        Placement=FVector(Punch ? .12 : .22,Lane*(.96-.12*Pressure),0.);
    }
    else Placement=FVector(X,Y,0.).GetClampedToMaxSize(1.);
    const double Noise=(Random.FRand()+Random.FRand()-1.)*(.165+.117*Pressure+(Club ? .084 : 0.));
    ReleaseAt=Counter ? (Punch || Low ? Noise : 2.) :
        Angle || Body || (Pressure>.38 && Roll<.77) ? 2. : Noise;
    Receiver.Press(Type,(Receiver.Setup-Receiver.Player).GetSafeNormal2D());
}

void Rally::PlayAthletes(Practice& Receiver,Practice& Sender,FVector& Stick,bool Demo,double Left)
{
    const double Top=AthleteLimits::For(Receiver.Settings.Get(Setting::Movement)).Speed;
    Receiver.RunCap=Sender.RunCap=Top;
    Opponent.RunCap=Level ? Top : .90*Top;
    const bool Manual=FarReceiving && !Demo;
    const FVector Exit=Sender.Motion.Recover(Sender,Left,Manual ? Stick : FVector::ZeroVector,!Manual);
    Sender.Tick(Exit);
    if (!FarReceiving && !Demo) return;
    const FVector Goal=Receiver.Setup-Receiver.Player;
    const bool Reading=Receiver.Frame<ReadFrames || !Receiver.HitFrame;
    if (Reading)
    {
        const FVector Gap=Receiver.Motion.Recovery-Receiver.Player;
        Stick=(Gap/96.).GetClampedToMaxSize(.33);
        if (Receiver.Frame>=(Level ? 17 : 24) && Receiver.B.V.X< -780.)
        {
            const double Travel=(Receiver.Player.X-Receiver.B.P.X)/Receiver.B.V.X;
            const double Line=Receiver.B.P.Y+Travel*Receiver.B.V.Y-Receiver.Player.Y;
            const double Read=FMath::SmoothStep(121.,300.,FMath::Abs(Line));
            Stick.Y=FMath::Lerp(Stick.Y,.79*FMath::Sign(Line),Read);
        }
        return;
    }
    Receiver.Destination=Receiver.Setup;
    const double Run=FMath::Max(.12,Left-.32);
    const double Speed=FMath::Clamp(1.27*Goal.Size2D()/Run,142.,Receiver.RunCap);
    Stick=Goal.GetSafeNormal2D()*(FMath::Min(Speed,Goal.Size2D()*9.)/Receiver.RunCap);
    if (Left<LoadAt && Left>.012 && !Receiver.Committed && !Receiver.Holding && !Receiver.Released)
        Tactics(Receiver,Sender);
    if (Receiver.Holding || Receiver.Committed)
    {
        Stick=Placement;
        const bool Touch=ReleaseAt>1.;
        if (Receiver.Holding && (Touch ? Receiver.Motion.Held>=.106 :
            Receiver.ReleaseIn<=ReleaseAt || Receiver.ContactIn()<=.083)) Receiver.Release();
    }
}
}
