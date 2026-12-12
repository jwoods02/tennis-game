#include "Practice.h"

namespace Tennis
{
namespace
{
constexpr double Drag = .28, Gravity = 981, Radius = 3.35;
struct Flight
{
    double Decay, Travel, Drop, Curve;
    explicit Flight(double T) : Decay(FMath::Exp(-Drag*T)), Travel((1-Decay)/Drag),
        Drop(Gravity*(T-Travel)/Drag), Curve((Travel-T*Decay)/Drag) {}
};
}

Ball Ball::Launch(FVector From, FVector To, double Speed, double Rotation)
{
    const double Travel = FVector::Dist2D(From,To)/Speed;
    const Flight F(-FMath::Loge(1-Drag*Travel)/Drag);
    FVector Velocity = (To-From)/Travel;
    Velocity.Z = (Radius-From.Z+F.Drop+.001*Rotation*Speed*F.Curve)/Travel;
    return {From, Velocity, Rotation};
}

Event Ball::Advance()
{
    static const Flight F(Step);
    const double OldX = P.X, Magnus = .001*Spin*V.Size2D();
    P += V*F.Travel;
    P.Z -= F.Drop + Magnus*F.Curve;
    V *= F.Decay;
    V.Z -= Magnus*Step*F.Decay + Gravity*F.Travel;
    if (OldX*P.X <= 0 && OldX != 0 && FMath::Abs(P.Y)<640 &&
        P.Z < 91.4+15.6*FMath::Square(P.Y/640)+Radius)
        return Event::Net;
    if (P.Z > Radius || V.Z >= 0) return Event::None;
    P.Z = Radius;
    const double Speed = V.Size2D();
    const double Slip = FMath::Clamp(1-Radius*Spin/Speed,0.,1.6);
    const double DragLoss = (.23-.065*FMath::Clamp((Spin-90)/145,0.,1.))*Slip;
    V.Z *= -FMath::Clamp(.77+.00009*V.Z+.00017*Spin,.55,.8);
    V.X *= 1-DragLoss;
    V.Y *= 1-DragLoss;
    Spin += DragLoss*Speed/Radius;
    ++Bounces;
    return Event::Bounce;
}

double Ball::Arrival(double X, FVector& Hit) const
{
    Ball Copy = *this;
    for (int i=0; i<600; ++i)
    {
        if (Copy.P.X <= X)
        {
            const double Delta = (X-Copy.P.X)/Copy.V.X;
            Hit = Copy.P+Copy.V*Delta;
            return i*Step+Delta;
        }
        if (Copy.Advance()==Event::Net || Copy.Bounces>1) break;
    }
    return -1;
}

FVector Practice::Target() const
{
    return {925+Aim.X*215,Aim.Y*358,0};
}

void Practice::Feed()
{
    B = Ball::Launch({1120,0,125},{-760,81,0},1900,45);
    State = Phase::Incoming;
    Feedback.Reset();
    Pace = 0;
    Landed = false;
    Holding = Committed = false;
    Load = Charge = 0;
    Swing = 1;
    Aim = FVector::ZeroVector;
    ReleaseIn = B.Arrival(Player.X+50,Contact)-Windup;
}

void Practice::Toggle()
{
    Automatic = !Automatic;
    if (Automatic) Feed();
    else
    {
        State = Phase::Free;
        Holding = Committed = false;
        Landed = false;
        Feedback.Reset();
        Swing = 1;
        Load = Charge = 0;
        Contact = Player+FVector(50,100,100);
    }
}

void Practice::Press()
{
    if (Swing < Duration+.64 || (State!=Phase::Incoming && State!=Phase::Free)) return;
    Holding = true;
    Charge = 0;
    Aim = FVector::ZeroVector;
}

void Practice::Release()
{
    if (!Holding) return;
    Holding = false;
    Swing = 0;
    Grace = .22;
    Error = -ReleaseIn;
    Committed = State==Phase::Incoming && FMath::Abs(Error)<.126;
    Duration = Committed ? FMath::Clamp(Windup-Error,.06,.28) : Windup;
    if (!Committed) Contact = Player+FVector(50,100,100);
}

void Practice::Finish(const TCHAR* Message)
{
    Feedback = Message;
    State = Phase::Result;
    ResultTime = 0;
    Holding = Committed = false;
    ++Attempts;
}

Event Practice::Tick(FVector Stick)
{
    Time += Step;
    Grace = FMath::Max(0.,Grace-Step);
    if (Holding)
    {
        Charge = FMath::Min(1.,Charge+Step/.68);
        Aim = FMath::Lerp(Aim, Stick, .075);
    }
    if (Swing > .53) Load = FMath::Clamp(Load+(Holding ? 3.7 : -5)*Step,0.,1.);
    const bool Locked = Swing < Duration+.16;
    FVector Desired = Holding || Grace>0 || Locked ? FVector::ZeroVector : Stick*545;
    if (State==Phase::Incoming && Holding && ReleaseIn>-.05)
    {
        const double Gap = Contact.Y-Player.Y-100;
        if (FMath::Abs(Gap)<145)
            Desired.Y = FMath::Clamp(Gap*7,-195.,195.);
        Desired.X = FMath::Clamp((-1250-Player.X)*4,-125.,125.);
    }
    const double Accel = (Desired|Velocity)<0 ? 1420 : Desired.IsNearlyZero() ? 1720 : 1140;
    Velocity += (Desired-Velocity).GetClampedToMaxSize(Accel*Step);
    if (Locked) Velocity *= .93;
    Player += Velocity*Step;
    if (Player.X < -1330 || Player.X > -950) Velocity.X=0;
    if (Player.Y < -490 || Player.Y > 490) Velocity.Y=0;
    Player.X = FMath::Clamp(Player.X,-1330.,-950.);
    Player.Y = FMath::Clamp(Player.Y,-490.,490.);
    Footwork();
    Swing += Step;
    if (State==Phase::Free) return Event::None;
    if (State==Phase::Result)
    {
        ResultTime += Step;
        if (Landed && B.P.X<1820) B.Advance();
        if (ResultTime>1.35 && Automatic) Feed();
        return Event::None;
    }
    const Event E = B.Advance();
    if (E==Event::Net)
    {
        Finish(TEXT("Net"));
        return E;
    }
    if (State==Phase::Outgoing)
    {
        if (E==Event::Bounce)
        {
            const bool Good = B.P.X>0 && B.P.X<=Baseline && FMath::Abs(B.P.Y)<=Sideline;
            Landing = B.P;
            Landed = true;
            if (Good) ++In;
            Finish(Good ? TEXT("In") : TEXT("Out"));
        }
        return E;
    }
    if (Swing>.55)
        ReleaseIn = B.Arrival(Player.X+50,Contact)-Windup;
    if (Committed && Swing>=Duration)
    {
        Committed = false;
        const FVector Reach = B.P-Player;
        if (Reach.Y>=69 && Reach.Y<=122 && Reach.Z>42 && Reach.Z<150 &&
            FMath::Abs(Reach.X-50)<19)
        {
            Contact = B.P;
            const double Quality = FMath::Clamp(1-FMath::Abs(Error)/.165,0.,1.);
            FVector To = Target();
            To.Y += Error*620;
            const double Speed = FMath::Min(1870+Quality*(460+Charge*750),FVector::Dist2D(B.P,To)/.8);
            B = Ball::Launch(B.P,To,Speed,165+Quality*75);
            Pace = B.V.Size()*.036;
            Feedback = FMath::Abs(Error)<.036 ? TEXT("Clean") : Error<0 ? TEXT("Early") : TEXT("Late");
            State = Phase::Outgoing;
            return Event::Hit;
        }
        Finish(TEXT("Move behind the ball"));
        return Event::Miss;
    }
    if (B.P.X<Player.X-5 || B.Bounces>=2)
    {
        Finish(Swing<.55 ? (Error<0 ? TEXT("Early") : TEXT("Late")) :
            Holding ? TEXT("Late") : TEXT("Hold A, then release"));
        return Event::Miss;
    }
    return E;
}

void Practice::Footwork()
{
    const double Speed = Velocity.Size2D();
    const double Interval = FMath::Clamp(.21-Speed*.00018,.108,.21);
    for (Foot& F : Feet)
    {
        if (F.Progress>=1) continue;
        F.Progress = FMath::Min(1.,F.Progress+Step/Interval);
        F.At = FMath::Lerp(F.Start,F.End,FMath::SmoothStep(0.,1.,F.Progress));
        F.At.Z = (5+Speed*.016)*FMath::Sin(PI*F.Progress);
        return;
    }
    for (int i=0;i<2;++i)
    {
        const int Index = (NextFoot+i)%2;
        Foot& F = Feet[Index];
        const double Side = Index ? 1 : -1;
        const double Run = FMath::SmoothStep(100.,470.,Speed);
        const FVector Stance(-Side*(6+Load*17+Run*9),Side*(33+Load*5-Run*27),0);
        FVector Goal = Player + Stance + Velocity*Interval*1.55;
        if (FVector::Dist2D(Goal,F.At)<14) continue;
        F.Start = F.At;
        F.End = Goal;
        F.Progress = 0;
        NextFoot = 1-Index;
        break;
    }
}
}
