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
    const bool Club=Level==0;
    if (&Receiver==&Opponent)
    {
        ReadFrames=Club ? Random.RandRange(61,79) : Random.RandRange(40,60);
        LoadAt=Club ? .4 : .52;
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
    Near.Receive({.Width=(Played%2 ? -81. : 99.)*1880/2320});
    VaryOpening(Near);
    ReadBall(Near);
    Opponent=Practice{};
    Opponent.Settings.Values[int(Setting::Movement)]=Settings.Get(Setting::Movement);
    Opponent.B=Opposite(Near.B);
    Opponent.State=Phase::Outgoing;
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
    const double Open=FMath::Abs(Predicted)>70 ? FMath::Sign(Predicted) :
        (Receiver.Contact.Y>0 ? -1. : 1.);
    const double Direction=WrongFoot ? FMath::Sign(Sender.Velocity.Y) : Open;
    const bool Low=Receiver.Contact.Z<56;
    const bool Attack=Pressure<.35 && Receiver.Contact.Z>75 && Receiver.Contact.X>-1220;
    const bool Lift=Pressure>.5 && !Low && Random.FRand()<.42;
    const bool Defend=Pressure>.72 || (Low && Pressure>.36);
    const Stroke Choice=Lift ? Stroke::Loop : Defend ? Stroke::Slice : Attack ? Stroke::Flat : Stroke::Topspin;
    Decision=Lift ? TEXT("loop deep") : Choice==Stroke::Slice ? TEXT("defend deep") : WrongFoot ? TEXT("wrong foot") :
        Attack ? TEXT("attack open court") : Low ? TEXT("lift low ball") : TEXT("move opponent");
    const bool Club=Level==0 && &Receiver==&Opponent;
    const bool ClubDemo=Level==0 && &Receiver!=&Opponent;
    const double Coverage=(Club ? .89 : ClubDemo ? .95 : 1.)*Athletics::For(Receiver.Settings).Width;
    const double Width=(Lift ? .72 : Choice==Stroke::Slice ? .45 : Attack ? 1. : .92)*Coverage;
    const float Inside=Attack ? .69f : .55f;
    Placement=FVector(Lift || Choice==Stroke::Slice ? .5 : Random.FRandRange(-.85f,.52f),
        Direction*Width*Random.FRandRange(Inside,1.f),0);
    Receiver.Settings.Values[int(Setting::Return)]=int(Choice);
    Receiver.Return=Choice;
    ReleaseAt=Random.FRandRange(-1.f,1.f)*(.087+.125*Pressure+(Club ? .04 : ClubDemo ? .03 : 0.));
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

Event Rally::Tick(Practice& Near,FVector Stick,bool Demo)
{
    if (!Started) return Event::None;
    if (Restart>0)
    {
        Near.Destination=Opponent.Destination=FVector::ZeroVector;
        Near.Tick({});
        Opponent.Tick({});
        Restart-=Step;
        if (Restart<=0) Start(Near);
        return Event::None;
    }
    Practice& Receiver=FarReceiving ? Opponent : Near;
    Practice& Sender=FarReceiving ? Near : Opponent;
    const double Left=Receiver.HitFrame ? (Receiver.HitFrame-Receiver.Frame)*Step : 1.;
    Near.Destination=FVector::ZeroVector;
    Near.Assist=!Demo;
    Opponent.Settings.Values[int(Setting::Movement)]=Near.Settings.Get(Setting::Movement);
    const double Top=Athletics::For(Near.Settings).Top;
    Near.RunCap=Demo ? (Level==0 ? 510 : 560)*Top/640 : FMath::Min(Near.RunCap,Top);
    Opponent.RunCap=(Level==0 ? 510 : 640)*Top/640;
    const double TopSpeed=Receiver.RunCap;
    Sender.Tick(FarReceiving && !Demo ? Stick : Recovery(Sender,Left));
    if (FarReceiving || Demo)
    {
        const double Preparation=LoadAt-.04;
        const FVector Gap=Receiver.Setup-Receiver.Player;
        if (Receiver.Frame<ReadFrames)
            Stick=Recovery(Receiver,Left);
        else
        {
            if (Receiver.HitFrame) Receiver.RunCap=ApproachSpeed(Receiver,Left);
            Stick=(Gap/(Receiver.RunCap/11)).GetClampedToMaxSize(1.);
        }
        if (Receiver.HitFrame && Receiver.Frame>=ReadFrames && Receiver.ReleaseIn<Preparation && Receiver.ReleaseIn>0 &&
            !Receiver.Committed && !Receiver.Holding)
        {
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
    const Event E=Receiver.Tick(Stick);
    Receiver.RunCap=TopSpeed;
    Sender.B=Opposite(Receiver.B);
    const bool Out=E==Event::Bounce && Receiver.B.Bounces==1 &&
        (Receiver.B.Bounce.X>=0 || Receiver.B.Bounce.X < -Baseline-BallRadius || FMath::Abs(Receiver.B.Bounce.Y)>Sideline+BallRadius);
    if (Out || E==Event::Net || E==Event::Miss)
    {
        const bool Fault=Out || E==Event::Net;
        const int Winner=Fault ? int(FarReceiving) : int(!FarReceiving);
        Award(Winner);
        if (!Fault && Receiver.MissReason.IsEmpty())
            Receiver.MissReason=Receiver.Holding ? TEXT("Late release") : !Receiver.HitFrame ? TEXT("No reachable bounce") :
                TEXT("No swing");
        Near.Feedback=FString::Printf(TEXT("%s   /   %s"),Winner ? TEXT("CPU point") : TEXT("Your point"),
            Out ? TEXT("Out") : E==Event::Net ? TEXT("Net") : *Receiver.MissReason);
        Near.State=Opponent.State=Phase::Result;
        Near.Holding=Opponent.Holding=false;
        Near.Pace=0;
        Restart=1.65;
    }
    else if (E==Event::Hit)
    {
        Longest=FMath::Max(Longest,++Hits);
        FarReceiving=!FarReceiving;
        Sender.State=Phase::Incoming;
        Sender.Frame=Sender.HitFrame=0;
        Sender.Released=false;
        Sender.Rescued=false;
        Sender.AssistDistance=0;
        Sender.CarryDistance=0;
        Sender.ReadFrom=Sender.Player;
        Sender.MissReason.Reset();
        Sender.Error=0;
        Sender.Feedback.Reset();
        Sender.Predict();
        if (Sender.FirstBounce) Sender.Plan();
        else Sender.ReleaseIn=4;
        ReadBall(Sender);
    }
    return E;
}
}
