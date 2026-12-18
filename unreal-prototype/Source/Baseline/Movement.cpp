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

void LateralPlant::Advance(double Position,double Before,double Wanted,double Brake,double& After)
{
    const bool Reverse=Before*Wanted<0 && FMath::Abs(Wanted)>90;
    const bool Gather=FMath::Abs(Before)>320 && FMath::Abs(Wanted)<60;
    if (!Active() && FMath::Abs(Before)>210 && (Reverse || Gather))
    {
        Entry=Before;
        Duration=FMath::Clamp(FMath::Abs(Entry)/Brake*(Reverse ? 1. : .5/(.5+.4/6)),.20,.46);
        Time=-Duration;
        // Integral of the braking curve below, with the half-step offset for semi-implicit motion.
        StopY=Position+Entry*(Duration*(.5+.4/6)-.5*Step);
    }
    if (!Active()) return;
    if ((Time<0 && Wanted*Entry>0 && FMath::Abs(Wanted)>90) || FMath::Abs(Position)>=550.)
    {
        Time=1;
        return;
    }
    Time+=Step;
    if (Time<0)
    {
        const double T=1.+Time/Duration;
        After=Entry*(1.-T)*(1.+.4*T);
    }
    else if (Time<Step) After=0;
    else if (Time<.12 && After*Entry<0)
        After=FMath::Lerp(Before,After,.62+.38*FMath::SmoothStep(0.,.12,Time));
}

void Practice::Move(FVector Stick)
{
    if (Settings.Athletes) return Motion.Move(*this,Stick);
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
    if (Settings.PlantTurns && (TurnPlant.Active() || FMath::Abs(Before.Y)>FMath::Abs(Before.X)*2.))
        TurnPlant.Advance(Player.Y,Before.Y,Desired.Y,Brake,Velocity.Y);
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
