#include "Practice.h"

namespace Tennis
{
FVector Practice::ProjectReach(FVector Direction) const
{
    Practice Plant=*this;
    if (!Holding && !Committed) Plant.Press(Return,Direction);
    while (Plant.Frame<Plant.HitFrame)
    {
        Plant.Move({});
        ++Plant.Frame;
        Plant.Swing+=Step;
    }
    return Plant.Contact-Plant.Player;
}

void Practice::Move(FVector Stick)
{
    const Athletics& Body=Athletics::For(Settings);
    const double Speed=Velocity.Size2D();
    const double Grip=B.Court.Traction;
    const double Since=Swing-Duration;
    const bool Planting=Assist && State==Phase::Outgoing && Since<PlantTime;
    const double CarryThrough=State==Phase::Outgoing && (Planting || Stick.IsNearlyZero()) ?
        FMath::Abs(RunOut)*(1-FMath::SmoothStep(.12,.32,Since)) : 0.;
    double Brake=Body.Brake*Grip*(1-Body.CarryEase*CarryThrough);
    const bool Tracking=(Holding || Committed) && State==Phase::Incoming && HitFrame>Frame;
    FVector Desired=Stick*RunCap;
    if (Holding || Grace>0 || Since<.13 || Planting) Desired=FVector::ZeroVector;
    if (Tracking)
    {
        const FVector Gap=Approach-Player;
        const double Distance=Gap.Size2D();
        const FVector Direction=Gap.GetSafeNormal2D();
        const double Along=FMath::Max(0.,Velocity|Direction);
        const double TimeLeft=ContactIn();
        const double Overrun=Speed*Speed/(2*Brake)-(Gap|Velocity.GetSafeNormal2D());
        if (Assist && Distance<140 && Side*Velocity.Y>0)
            Brake+=Settings.Help.Brake*.01*Grip*Body.Gather*FMath::SmoothStep(18.,65.,Overrun);

        const double Set=Assist ? .08+.0017*Settings.Help.Brake : .08;
        const double Window=FMath::Max(Step,TimeLeft-Set);
        const double Even=Distance/Window;
        const double Cruise=2*Even+FMath::Max(0.,Even-Along);
        const double Shortfall=Distance-Along*TimeLeft;
        const double Through=Assist && Running ? FMath::SmoothStep(2.,36.,Shortfall)*FMath::SmoothStep(230.,450.,Along) : 0.;
        const double Stop=FMath::Sqrt(2*Brake*Distance+Through*Along*Along);
        double RunSpeed=FMath::Min3(RunCap,Stop,Distance*14);
        if (TimeLeft>Set && Cruise<=Along && Distance>.1)
            RunSpeed=FMath::Min(Stop,Along-Along*Along/(2*Distance)*Step);
        else if (TimeLeft>Set)
            RunSpeed=FMath::Min(RunSpeed,FMath::Max(Along,Cruise));
        Desired=Direction*RunSpeed;
    }
    const bool Braking=(Velocity|Desired)<Speed*Speed-1;
    const double PushOff=State==Phase::Outgoing ? .7+.3*FMath::SmoothStep(PlantTime,PlantTime+.25,Since) : 1.;
    const double Push=Grip*((Body.Push-Body.Fade*Speed/Body.Top)*PushOff);
    const FVector Before=Velocity;
    Velocity+=(Desired-Velocity).GetClampedToMaxSize((Braking ? Brake : Push)*Step);
    if (Tracking && Assist)
    {
        const double Travel=Velocity.Size2D()*Step;
        const double Toward=(Velocity|(Approach-Player).GetSafeNormal2D())*Step;
        const double Adjustment=Running ? 0. : FMath::Max(0.,Toward);
        CarryDistance+=Travel-Adjustment;
        AssistDistance+=Adjustment;
    }
    Player+=Velocity*Step;
    if (Player.X < -BackLimit || Player.X > -655) Velocity.X=0;
    if (Player.Y < -550 || Player.Y > 550) Velocity.Y=0;
    Player.X=FMath::Clamp(Player.X,-BackLimit,-655.);
    Player.Y=FMath::Clamp(Player.Y,-550.,550.);
    Effort=FMath::Lerp(Effort,(Velocity-Before)/Step,.055);
    const double Stability=1-.5*Speed/545-(Braking && Speed>140 ? .17 : 0);
    Balance=FMath::Lerp(Balance,Stability,.035);
}
}
