#include "Practice.h"

namespace Tennis
{
namespace
{
FVector Reverse(FVector V) { return {-V.X,-V.Y,V.Z}; }

FVector Recovery(Practice& P,double Left)
{
    P.Destination=FVector(-1220,P.Aim.Y*58,0);
    const FVector Home=P.Destination-P.Player;
    if (P.Swing-P.Duration<.155 || P.State!=Phase::Outgoing) return FVector::ZeroVector;
    const double Gap=Home.Size2D();
    const double Pace=FMath::Clamp(Gap/FMath::Max(.32,Left-.165),120.,340.);
    const double Gather=FMath::Max(0.,Left-.08)*1800;
    const double Launch=FMath::SmoothStep(.155,.277,P.Swing-P.Duration);
    return Home.GetSafeNormal2D()*(Launch*FMath::Min3(Pace,Gather,Gap*7)/P.RunCap);
}

double ApproachSpeed(const Practice& P,double Left)
{
    const FVector Gap=P.Setup-P.Player;
    const double Distance=Gap.Size2D();
    const double Speed=P.Velocity|Gap.GetSafeNormal2D();
    const Athletics& Body=Athletics::For(P.Settings);
    const double Window=FMath::Max(.06,Left-.135);
    const double Push=(1350+340*P.Balance)*Body.Push/2180;
    double Pace=FMath::Min(P.RunCap,Distance/Window);
    // A constant cruise speed loses distance during the push-off and the final brake.
    for (int i=0;i<3;++i)
    {
        const double Launch=FMath::Square(FMath::Max(0.,Pace-Speed))/(2*Push);
        const double Brake=Pace*Pace/(2*Body.Brake);
        Pace=FMath::Min(P.RunCap,(Distance+Launch+Brake)/Window);
    }
    return FMath::Max(140.,Pace);
}

Ball Opposite(Ball B)
{
    B.P=Reverse(B.P);
    B.V=Reverse(B.V);
    B.Spin=Reverse(B.Spin);
    B.Bounce=Reverse(B.Bounce);
    B.Court.Wind=Reverse(B.Court.Wind);
    return B;
}
}

void Rally::VaryOpening(Practice& Near)
{
    const Athletics& Body=Athletics::For(Near.Settings);
    for (int Try=0;Try<6;++Try)
    {
        Practice Feed=Near;
        const double Side=Random.FRand()<.5 ? -1. : 1.;
        const double Width=Random.FRandRange(36.f,373.f);
        const double Depth=Random.FRandRange(550.f,975.f);
        const double Speed=Random.FRandRange(1750.f,2520.f);
        const double Spin=Random.FRandRange(-118.f,220.f);
        const double Origin=Random.FRandRange(-235.f,235.f);
        const double Height=Random.FRandRange(95.f,166.f);
        Feed.B=Ball::Launch({1120,Origin,Height},{-Depth,Width*Side,0},Speed,Spin,Near.B.Court);
        Feed.HitFrame=0;
        Feed.Predict();
        if (!Feed.FirstBounce) continue;
        const FVector Bounce=Feed.Path[Feed.FirstBounce];
        if (Bounce.X>=0 || Bounce.X < -Baseline || FMath::Abs(Bounce.Y)>Sideline) continue;
        Feed.Plan();
        const double Travel=FVector::Dist2D(Feed.Player,Feed.Setup);
        if (!Feed.HitFrame || Feed.HitFrame*Step<Body.FeedLead+Travel/Body.FeedPace ||
            Feed.Contact.Z<42 || Feed.Contact.Z>150 || FMath::Abs(Feed.Setup.Y)>400) continue;
        Near=MoveTemp(Feed);
        break;
    }
}

void Rally::ReadBall(Practice& Receiver)
{
    if (Receiver.Settings.Athletes)
    {
        ReadFrames=Level ? Random.RandRange(32,48) : Random.RandRange(48,67);
        LoadAt=Level ? Random.FRandRange(.81f,1.13f) : Random.FRandRange(.65f,.92f);
        return;
    }
    const bool Club=Level==0;
    if (&Receiver==&Opponent)
    {
        ReadFrames=Club ? Random.RandRange(50,68) : Random.RandRange(40,60);
        LoadAt=.54;
    }
    else
    {
        ReadFrames=Club ? Random.RandRange(57,80) : Random.RandRange(49,76);
        LoadAt=Club ? .41 : .46;
    }
    LoadAt+=Random.FRandRange(-.05f,.05f);
}

void Rally::Start(Practice& Near)
{
    const auto Settings=Near.Settings;
    const double Time=Near.Time;
    Near=Practice{};
    Near.Settings=Settings;
    Near.Time=Time;
    Near.FeedNumber=Played+1;
    Near.Assist=true;
    Near.ReadFrom=Near.Player;
    if (Settings.Athletes) OpenRally(Near);
    else
    {
        Near.Receive({.Width=(Played%2 ? -81. : 99.)*1880/2320});
        VaryOpening(Near);
    }
    ReadBall(Near);
    Opponent=Practice{};
    Opponent.Settings.PlantTurns=Settings.PlantTurns;
    Opponent.Settings.Athletes=Settings.Athletes;
    Opponent.Settings.Values[int(Setting::Movement)]=Settings.Get(Setting::Movement);
    Opponent.B=Opposite(Near.B);
    Opponent.State=Phase::Outgoing;
    if (Settings.Athletes)
    {
        Near.Motion.Recovery=Near.Player;
        Opponent.Motion.Recovery=Opponent.Player;
        Opponent.FeedNumber=Near.FeedNumber;
        Near.State=Phase::Feeding;
        SetFeed();
        Near.B=Opposite(Opponent.B);
    }
    Decision=TEXT("feed");
    Hits=0;
    Started=true;
    FarReceiving=false;
    Restart=0;
    ReleaseAt=0;
    Placement=FVector(0,.4,0);
}

void Rally::ChooseReturn(Practice& Receiver,const Practice& Sender)
{
    const double Gap=FVector::Dist2D(Receiver.Setup,Receiver.Player);
    const double Run=FVector::Dist2D(Receiver.ReadFrom,Receiver.Setup);
    const double Chase=FMath::SmoothStep(340.,550.,Receiver.Velocity.Size2D());
    const double Pressure=FMath::Max3(Chase,FMath::SmoothStep(140.,345.,Gap),FMath::SmoothStep(230.,490.,Run));
    const double Predicted=Sender.Player.Y+.18*Sender.Velocity.Y;
    const bool WrongFoot=FMath::Abs(Sender.Velocity.Y)>190 && Random.FRand()<.38;
    const double Crosscourt=Receiver.Contact.Y>0 ? -1. : 1.;
    const double Open=FMath::Abs(Predicted)>90 ? FMath::Sign(Predicted) :
        (Random.FRand()<.58 ? Crosscourt : -Crosscourt);
    const double Direction=WrongFoot ? FMath::Sign(Sender.Velocity.Y) : Open;
    const bool Low=Receiver.Contact.Z<65;
    const bool Short=Receiver.Contact.X>-1090;
    const bool Attack=Pressure<.4 && !Low && Receiver.Contact.Z<146 && (Short || Receiver.Contact.Z>85);
    const bool Club=Level==0 && &Receiver==&Opponent;
    const double Roll=Random.FRand();
    const double LobChance=Low ? .02 : Sender.Player.X>-975 ? .36 : .065+.17*Pressure;
    const double SliceChance=Low ? .55 : .14+.20*Pressure;
    const Stroke Choice=Roll<LobChance ? Stroke::Lob :
        Roll<LobChance+SliceChance ? Stroke::Slice :
        Attack && Roll>(Short ? .39 : .61) ? Stroke::Flat : Stroke::Topspin;
    const bool Drive=Choice==Stroke::Flat;
    const bool Lob=Choice==Stroke::Lob;
    const bool Cut=Choice==Stroke::Slice;
    const bool Angle=!Lob && !Drive && Pressure<.48 && Random.FRand()<.32;
    const bool Body=!WrongFoot && !Drive && Random.FRand()<.14;
    Decision=Lob ? TEXT("lob deep") : Body ? TEXT("play the body") : WrongFoot ? TEXT("wrong foot") :
        Drive ? TEXT("attack open court") : Angle ? TEXT("short angle") :
        Cut ? TEXT("skid low") : TEXT("push deep");
    const double Coverage=Club ? .78 : .90;
    const double Width=(Lob ? .63 : Cut && !Angle ? .69 : 1.)*Coverage*(1.-.40*Pressure);
    const double Depth=Lob ? .45 : Angle ? -.65 : Cut ? Random.FRandRange(-.35f,.45f) :
        Drive ? Random.FRandRange(-.32f,.56f) : Random.FRandRange(.02f,.52f);
    const double Lane=Body ? FMath::Clamp(-Predicted/356.,-.78,.78) :
        Direction*Width*Random.FRandRange(Drive || Angle ? .78f : .48f,1.f);
    Placement=FVector(Depth,Lane,0);
    Receiver.Return=Choice;
    ReleaseAt=Random.FRandRange(-1.f,1.f)*(.085+.085*Pressure+(Club ? .035 : 0.));
}

void Rally::Award(int Winner)
{
    ++Played;
    ++Points[Winner];
    if (Points[Winner]>=4 && Points[Winner]-Points[1-Winner]>=2)
    {
        ++Games[Winner];
        Points[0]=Points[1]=0;
    }
}

FString Rally::Score() const
{
    const TCHAR* Names[]={TEXT("0"),TEXT("15"),TEXT("30"),TEXT("40")};
    const FString P=FMath::Min(Points[0],Points[1])>=3 ?
        FString(Points[0]==Points[1] ? TEXT("Deuce") : Points[0]>Points[1] ? TEXT("Ad you") : TEXT("Ad CPU")) :
        FString::Printf(TEXT("%s : %s"),Names[Points[0]],Names[Points[1]]);
    return FString::Printf(TEXT("YOU %d : %d CPU     %s     Rally %d"),Games[0],Games[1],*P,Hits);
}

Event Rally::PlayFeed(Practice& Near,FVector Stick,bool Demo)
{
    const double Left=Opponent.Duration-Opponent.Swing;
    Near.Assist=!Demo;
    Near.Motion.ReadOpponent(Near,Left);
    Near.Tick(Demo ? FVector::ZeroVector : Stick);
    Opponent.Tick({});
    Opponent.B.Fly(Step);
    if (Left>Step+.000001)
    {
        Near.B=Opposite(Opponent.B);
        return Event::None;
    }
    Opponent.State=Phase::Outgoing;
    const bool Struck=Opponent.Racket.Apply(Opponent.B);
    check(Struck);
    Opponent.Pace=Opponent.B.V.Size()*.036;
    Near.State=Phase::Incoming;
    Near.B=Opposite(Opponent.B);
    Near.ReadFrom=Near.Player;
    Near.Predict();
    Near.Plan();
    return Event::Feed;
}

Event Rally::Tick(Practice& Near,FVector Stick,bool Demo)
{
    if (!Started) return Event::None;
    if (Near.State==Phase::Feeding) return PlayFeed(Near,Stick,Demo);
    if (Restart>0)
    {
        Near.Destination=Opponent.Destination=FVector::ZeroVector;
        Near.Tick({});
        Opponent.Tick({});
        const Event E=Near.B.Advance();
        Opponent.B=Opposite(Near.B);
        if (E==Event::Fence) Restart=.82;
        Restart-=Step;
        if (Restart<=0) Start(Near);
        return E;
    }
    Practice& Receiver=FarReceiving ? Opponent : Near;
    Practice& Sender=FarReceiving ? Near : Opponent;
    const double Left=Receiver.HitFrame ? (Receiver.HitFrame-Receiver.Frame)*Step : 1.;
    Near.Destination=FVector::ZeroVector;
    Near.Assist=!Demo;
    Opponent.Settings.Values[int(Setting::Movement)]=Near.Settings.Get(Setting::Movement);
    double TopSpeed=0.;
    if (Near.Settings.Athletes) PlayAthletes(Receiver,Sender,Stick,Demo,Left);
    else
    {
        const double Top=Athletics::For(Near.Settings).Top;
        Near.RunCap=Demo ? (Level==0 ? 510 : 560)*Top/640 : Top;
        Opponent.RunCap=(Level==0 ? 510 : 640)*Top/640;
        TopSpeed=Receiver.RunCap;
        if (FarReceiving && !Demo && Stick.IsNearlyZero() && Near.Settings.Help.Recovery)
            Stick=Recovery(Sender,Left)*(.01*Near.Settings.Help.Recovery);
        Sender.Tick(FarReceiving && !Demo ? Stick : Recovery(Sender,Left));
        if (FarReceiving || Demo)
        {
            const double Preparation=LoadAt-.04;
            const FVector Gap=Receiver.Setup-Receiver.Player;
            if (Receiver.Frame<ReadFrames)
                Stick=Recovery(Receiver,Left);
            else
            {
                if (Receiver.HitFrame && !Receiver.Holding && !Receiver.Committed) Receiver.RunCap=ApproachSpeed(Receiver,Left);
                Stick=(Gap/(Receiver.RunCap/11)).GetClampedToMaxSize(1.);
            }
            if (Receiver.HitFrame && Receiver.Frame>=ReadFrames && Receiver.ReleaseIn<Preparation && Receiver.ReleaseIn>0 &&
                !Receiver.Committed && !Receiver.Holding)
            {
                Receiver.RunCap=TopSpeed;
                Receiver.Press();
                if (Receiver.Holding) ChooseReturn(Receiver,Sender);
            }
            if (Receiver.Frame>=ReadFrames) Receiver.Destination=Receiver.Setup;
            if (Receiver.Holding)
            {
                Stick=Placement;
                if (Receiver.ReleaseIn<=ReleaseAt) Receiver.Release();
            }
        }
    }
    const Event E=Receiver.Tick(Stick);
    if (!Near.Settings.Athletes) Receiver.RunCap=TopSpeed;
    Sender.B=Opposite(Receiver.B);
    const bool FirstBounce=E==Event::Bounce && Receiver.B.Bounces==1;
    const bool Short=FirstBounce && Receiver.B.Bounce.X>=0;
    const bool Wide=FMath::Abs(Receiver.B.Bounce.Y)>Sideline+BallRadius;
    const bool Out=FirstBounce && (Short || Wide || Receiver.B.Bounce.X < -Baseline-BallRadius);
    if (Near.Settings.Athletes && FirstBounce && !Out && Hits)
    {
        auto& Read=WideDrives[int(FarReceiving)];
        const double Width=FMath::SmoothStep(214.,323.,FMath::Abs(Receiver.B.Bounce.Y));
        const double Pace=FMath::SmoothStep(94.,128.,Sender.Pace);
        Read=FMath::Lerp(Read,Width*Pace,.43);
    }
    if (Out || E==Event::Net || E==Event::Fence || E==Event::Miss)
    {
        const bool Fault=Out || E==Event::Net || (E==Event::Fence && !Receiver.B.Bounces);
        const int Winner=Fault ? int(FarReceiving) : int(!FarReceiving);
        Award(Winner);
        if (!Fault && Receiver.MissReason.IsEmpty())
            Receiver.MissReason=Receiver.Holding ? TEXT("Late release") : !Receiver.HitFrame ? TEXT("No reachable bounce") :
                TEXT("No swing");
        const TCHAR* Call=E==Event::Net ? TEXT("Net") : Short ? TEXT("Short") :
            Fault ? (Wide ? TEXT("Wide") : TEXT("Long")) :
            FarReceiving ? TEXT("Winner") : *Receiver.MissReason;
        Near.Finish(*FString::Printf(TEXT("%s   /   %s"),Winner ? TEXT("CPU point") : TEXT("Your point"),Call));
        Opponent.Finish(Call);
        Near.Pace=0;
        Restart=E==Event::Fence || E==Event::Net ? 1.35 : 2.35;
    }
    else if (E==Event::Hit)
    {
        if (Near.Settings.Athletes && (FarReceiving || Demo))
            Receiver.Motion.Recovery.X-=WideDrives[int(FarReceiving)]*120.;
        Longest=FMath::Max(Longest,++Hits);
        FarReceiving=!FarReceiving;
        Sender.State=Phase::Incoming;
        Sender.Frame=Sender.HitFrame=0;
        Sender.Released=Sender.Controlled=false;
        Sender.Racket={};
        Sender.Rescued=false;
        Sender.Charge=0;
        Sender.Aim=FVector::ZeroVector;
        Sender.AssistDistance=0;
        Sender.CarryDistance=0;
        Sender.ReadFrom=Sender.Player;
        Sender.MissReason.Reset();
        Sender.Error=0;
        Sender.Feedback.Reset();
        if (Sender.Settings.Athletes)
        {
            Sender.Return=Stroke::Topspin;
            Sender.Motion.Preview=INDEX_NONE;
            if (Sender.Motion.PhaseTime(Sender)>Sender.Motion.Plan.Exit+.19) Sender.Motion.Plan={};
        }
        Sender.Predict();
        if (Sender.FirstBounce) Sender.Plan();
        else Sender.ReleaseIn=4;
        ReadBall(Sender);
    }
    return E;
}
}
