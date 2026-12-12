#include "Practice.h"

namespace Tennis
{
void Practice::Move(FVector Stick)
{
    const double Speed=Velocity.Size2D();
    const double Grip=State==Phase::Free ? Conditions::From(Settings).Traction : B.Court.Traction;
    const bool Planting=Assist && State==Phase::Outgoing && Swing-Duration<PlantTime;
    const double CarryThrough=State==Phase::Outgoing && (Planting || Stick.IsNearlyZero()) ?
        FMath::Abs(RunOut)*(1-FMath::SmoothStep(.12,.32,Swing-Duration)) : 0.;
    const double Brake=(Rallying ? 2250 : 910)*Grip*(1-.66*CarryThrough);
    const bool Tracking=(Holding || Committed) && State==Phase::Incoming && Chase;
    FVector Desired=Stick*(Rallying ? RunCap : 545);
    if (Holding || Grace>0 || Swing<Duration+.13 || Planting) Desired=FVector::ZeroVector;
    const FVector Gap=Setup-Player;
    const double Remaining=FMath::Max(0.,AdjustmentLimit-AssistDistance);
    const double ToHit=(HitFrame-Frame)*Step;
    const bool Adjust=Assist && Tracking && ToHit>0 && ToHit<=AdjustmentWindow;
    if (Tracking && !Assist)
    {
        const double Cap=Rallying ? RunCap : FMath::Max(195.,Carry.Size2D());
        const double Distance=Gap.Size2D();
        const double StopSpeed=FMath::Sqrt(2*Brake*Distance);
        Desired=Gap.GetSafeNormal2D()*FMath::Min3(Cap,StopSpeed,Distance*11);
    }
    else if (Assist && Tracking)
    {
        // Keep only the run already under way. The aim stick cannot steer it.
        const FVector Heading=Carry.GetSafeNormal2D();
        const double Along=FMath::Max(0.,Gap|Heading);
        const double RunSpeed=UnassistedVelocity.Size2D();
        const double StopSpeed=FMath::Sqrt(2*Brake*Along);
        const double Next=FMath::Max(RunSpeed-Brake*Step,FMath::Min(RunSpeed,StopSpeed));
        UnassistedVelocity=Heading*Next;
        CarryDistance+=Next*Step;
        Desired=UnassistedVelocity;
        if (Adjust)
        {
            const double BrakingTime=FMath::Min(ToHit,Next/Brake);
            const double Minimum=Next*BrakingTime-.5*Brake*BrakingTime*BrakingTime;
            const FVector Residual=Gap-Heading*FMath::Clamp(Along,Minimum,Next*ToHit);
            const double Distance=FMath::Min(Remaining,Residual.Size2D());
            const double Nudge=FMath::Min3(265.,FMath::Sqrt(2*Brake*Distance),Distance*16);
            Desired=(Desired+Residual.GetSafeNormal2D()*Nudge).GetClampedToMaxSize(RunCap);
        }
    }
    const bool Braking=(Velocity|Desired)<Speed*Speed-1;
    const double Plant=FMath::Max(Feet[0].Progress<1 ? 1-Feet[0].Progress : 0.,
                                  Feet[1].Progress<1 ? 1-Feet[1].Progress : 0.);
    const double Push=Grip*(Rallying ? 2140-420*Speed/640 : 980-340*Speed/545)*(.85+.34*Plant);
    Velocity+=(Desired-Velocity).GetClampedToMaxSize((Braking ? Brake : Push)*Step);
    if (Adjust)
    {
        const FVector Correction=(Velocity-UnassistedVelocity).GetClampedToMaxSize(Remaining/Step);
        Velocity=UnassistedVelocity+Correction;
        AssistDistance+=Correction.Size2D()*Step;
    }
    Player+=Velocity*Step;
    if (Player.X < -1390 || Player.X > -700) Velocity.X=0;
    if (Player.Y < -490 || Player.Y > 490) Velocity.Y=0;
    Player.X=FMath::Clamp(Player.X,-1390.,-700.);
    Player.Y=FMath::Clamp(Player.Y,-490.,490.);
    Movement=Speed<18 ? Gait::Set : Braking && Speed>140 ? Gait::Plant :
        Speed>310 ? Gait::Cross : Speed<115 || (Tracking && Gap.Size2D()<48) ? Gait::Adjust : Gait::Shuffle;
    const double Stability=1-.5*Speed/545-(Braking && Speed>140 ? .17 : 0);
    Balance=FMath::Lerp(Balance,Stability,.035);
}

void Practice::Footwork()
{
    const double Speed=Velocity.Size2D();
    const double Run=FMath::SmoothStep(170.,420.,Speed);
    const double Settle=FMath::SmoothStep(0.,.46,Load)*(1-FMath::SmoothStep(65.,160.,Speed));
    const bool Setting=Settle>.1 && Speed<160;
    if (Setting && Swing<Duration+.1 && Speed<18 &&
        Feet[0].Progress>=1 && Feet[1].Progress>=1) return;
    const bool Plant=Movement==Gait::Plant;
    const double Interval=Setting ? .115 : Movement==Gait::Adjust ? .125 : .17-.065*Run;
    const double Heading=FMath::Clamp(Velocity.Y/420.,-1.,1.)*72*Run;
    const double Follow=Setting && !Holding && Speed<18 ?
        FMath::SmoothStep(.01,.21,Swing-Duration)*Settle : 0.;
    const bool MovingLoad=Holding && Chase && Speed>105 && Speed<310;
    const double Gather=MovingLoad ? FMath::SmoothStep(55.,115.,FVector::Dist2D(Setup,Player)) : 0;
    const double Trail=State==Phase::Outgoing ? FMath::Abs(RunOut)*
        FMath::SmoothStep(0.,.12,Swing-Duration)*(1-FMath::SmoothStep(.24,.48,Swing-Duration)) : 0.;
    auto Goal=[&](int Index,double Lead)
    {
        const double S=Index ? 1. : -1.;
        const double Stagger=FMath::Lerp(4.+Side*Load*13,Side>0 ? 21. : -28.,Settle);
        const double Width=FMath::Lerp(30+Load*3-Run*19+(Plant ? 4 : 0),Side>0 ? 27. : 20.,Settle)-Gather*12*StepIn;
        const double StepThrough=Index==int(Side>0) ? 36*Follow : 0;
        const double Pass=S*RunOut<0 ? Trail : 0.;
        const FVector Stance=FVector(-S*Stagger+StepThrough+Pass*16,S*(Width-Pass*32),0)
            .RotateAngleAxis(Heading,FVector::UpVector);
        return Player+Stance+Velocity*Lead;
    };
    if (Feet[0].Progress>=1 && Feet[1].Progress>=1)
    {
        const double Left=FVector::Dist2D(Feet[0].At,Goal(0,Interval*.65));
        const double Right=FVector::Dist2D(Feet[1].At,Goal(1,Interval*.65));
        if (FMath::Max(Left,Right)<(Setting ? 5 : 9)) return;
        int Index=FMath::Abs(Left-Right)<5 ? NextFoot : int(Right>Left);
        if (Setting && FMath::Min(Left,Right)>8 && Feet[int(Side>0)].At.X>Player.X-10) Index=int(Side>0);
        else if (Movement==Gait::Shuffle && FMath::Abs(Velocity.Y)>100)
        {
            const double Spread=Feet[1].At.Y-Feet[0].At.Y;
            if (Spread<50) Index=int(Velocity.Y>0);
            if (Spread>68) Index=int(Velocity.Y<0);
        }
        Foot& F=Feet[Index];
        F.Start=F.At;
        F.StartYaw=F.Yaw;
        F.Progress=0;
        NextFoot=1-Index;
    }
    const int Index=1-NextFoot;
    Foot& F=Feet[Index];
    const FVector Anchor=Feet[NextFoot].At;
    Player=Anchor+(Player-Anchor).GetClampedToMaxSize2D(46.);
    F.Progress=FMath::Min(1.,F.Progress+Step/Interval);
    const double Blend=FMath::SmoothStep(0.,1.,F.Progress);
    if (F.Progress<.8)
    {
        F.End=Goal(Index,Interval*(1.48-F.Progress));
        const bool Rear=Index==int(Side>0);
        F.EndYaw=Heading*.6+(Index ? 12 : -12)+Side*Settle*(Rear ? 45 : 23)*(1-Follow);
    }
    F.At=FMath::Lerp(F.Start,F.End,Blend);
    F.At=Player+(F.At-Player).GetClampedToMaxSize2D(46.);
    if (Setting) Movement=Gait::Adjust;
    F.At.Z=F.Progress>=1 ? 0 : (Setting ? 6 : 4+Run*11)*FMath::Square(FMath::Sin(PI*F.Progress));
    F.Yaw=FMath::Lerp(F.StartYaw,F.EndYaw,Blend);
}
}
