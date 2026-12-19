#include "ShotReview.h"

namespace Tennis
{
FVector ShotInput::ReadStick(double Forward,double Right)
{
    const FVector Raw(Forward,Right,0.);
    const double Reach=Raw.Size2D();
    constexpr double DeadZone=.14, Edge=.96;
    if (Reach<=DeadZone) return {};
    return Raw*(FMath::Min(1.,(Reach-DeadZone)/(Edge-DeadZone))/Reach);
}

bool ShotInput::Apply(Practice& Player) const
{
    const bool Accepted=Pressed>=0 && Player.Press(Stroke(Pressed),Stick);
    if (Player.Holding && !(Held & (1<<int(Player.Return))))
    {
        if (Player.Charge==0) Player.Aim=Stick;
        Player.Release();
    }
    return Accepted;
}

void ShotBuffer::Advance(ShotInput& Input,Phase State)
{
    if (State==Phase::Outgoing || State==Phase::Feeding)
    {
        if (Input.Pressed>=0)
        {
            Button=Input.Pressed;
            Left=.19;
        }
        Left-=Step;
        if (Button>=0 && Left<=0. && !(Input.Held & (1<<Button))) Button=INDEX_NONE;
        return;
    }
    if (State==Phase::Incoming && Input.Pressed<0 && Button>=0) Input.Pressed=Button;
    *this=ShotBuffer{};
}

static Ball Follow(Ball Probe,TArray<FVector>& Points)
{
    Points.Reset();
    for (int I=0;I<1200;++I)
    {
        if (I%6==0) Points.Add(Probe.P);
        const Event E=Probe.Advance();
        if (E==Event::Bounce || E==Event::Net || E==Event::Fence) break;
    }
    Points.Add(Probe.Bounces ? Probe.Bounce : Probe.P);
    return Probe;
}

void ShotReview::Measure(const Practice& G)
{
    *this=ShotReview{};
    Hit=G.State==Phase::Outgoing;
    Feedback=Hit ? G.Feedback : G.MissReason;
    Contact=G.Contact;
    Setup=G.Setup;
    Balance=G.Balance;
    Charge=G.Charge;
    Raw=G.Error*1000;
    Residual=G.Racket.Residual*1000;
    Gap=FVector::Dist2D(G.Setup,G.Player);
    if (!Hit)
    {
        Outcome=TEXT("Miss");
        return;
    }
    Follow(G.Racket.Intended,Plan);
    const Ball End=Follow(G.B,Flight);
    Net=End.NetClearance;
    Landing=Flight.Last();
    Outcome=Net<0 ? TEXT("Net") : Landing.X<=0 ? TEXT("Short") :
        FMath::Abs(Landing.Y)>Sideline+BallRadius ? TEXT("Wide") :
        !End.Bounces || Landing.X>Baseline+BallRadius ? TEXT("Long") : TEXT("In");
    Offset=G.Racket.Offset;
    Pace=G.Pace;
    Spin=(G.B.Spin|(FVector::UpVector^G.B.V.GetSafeNormal2D()))*30/PI;
}

FString ShotReview::Summary() const
{
    if (!Hit) return Feedback;
    return FString::Printf(TEXT("%s    %.0f km/h    %+.0f rpm"),*Outcome,Pace,Spin);
}
}
