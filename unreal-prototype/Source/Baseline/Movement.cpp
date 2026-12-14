#include "Practice.h"

namespace Tennis
{
void Practice::Move(FVector Stick)
{
    const Athletics& Body=Athletics::For(Settings);
    const double Speed=Velocity.Size2D();
    const double Grip=B.Court.Traction;
    const double Since=Swing-Duration;
    const bool Planting=Assist && State==Phase::Outgoing && Since<PlantTime;
    const double CarryThrough=State==Phase::Outgoing && (Planting || Stick.IsNearlyZero()) ?
        FMath::Abs(RunOut)*(1-FMath::SmoothStep(.12,.32,Since)) : 0.;
    const double Brake=Body.Brake*Grip*(1-Body.CarryEase*CarryThrough);
    const bool Tracking=(Holding || Committed) && State==Phase::Incoming;
    FVector Desired=Stick*RunCap;
    if (Holding || Grace>0 || Since<.13 || Planting) Desired=FVector::ZeroVector;
    const FVector Gap=Setup-Player;
    const double Remaining=FMath::Max(0.,AdjustmentLimit-AssistDistance);
    const double ToHit=(HitFrame-Frame)*Step;
    const bool Adjust=Assist && Tracking && ToHit>0 && ToHit<=AdjustmentWindow;
    double GatherBrake=Brake;
    // With time in hand, shed speed steadily over the whole distance and set as the swing starts.
    // Otherwise hold the run and brake as late as the court allows.
    const auto Close=[&](double Distance,double Run,double Fastest)
    {
        if (Body.Glide>0)
        {
            // Time the arrival to the hit and keep moving through it.
            const double Even=Distance/FMath::Max(Step,ToHit);
            const double Pace=FMath::Max(Even,2*Even-Body.Glide);
            return FMath::Min3(Pace,Fastest,FMath::Sqrt(Body.Glide*Body.Glide+2*Brake*Distance));
        }
        const double Spare=Run*(ToHit-SetTime)-Distance;
        const bool Easing=Spare>0 && Distance<=Spare && Distance>1;
        return FMath::Min(Easing ? Run-Run*Run/(2*Distance)*Step : Fastest,FMath::Sqrt(2*Brake*Distance));
    };
    if (Tracking && !Assist)
    {
        const double Distance=Gap.Size2D();
        Desired=Gap.GetSafeNormal2D()*FMath::Min(Close(Distance,Speed,RunCap),Distance*11);
    }
    else if (Assist && Tracking)
    {
        // Keep only the run already under way. The aim stick cannot steer it.
        const FVector Heading=Carry.GetSafeNormal2D();
        const double Along=FMath::Max(0.,Gap|Heading);
        const double RunSpeed=UnassistedVelocity.Size2D();
        const double Next=FMath::Max3(0.,RunSpeed-Brake*Step,Close(Along,RunSpeed,RunSpeed));
        UnassistedVelocity=Heading*Next;
        CarryDistance+=Next*Step;
        Desired=UnassistedVelocity;
        if (Adjust)
        {
            const double BrakingTime=FMath::Min(ToHit,Next/Brake);
            const double Minimum=Next*BrakingTime-.5*Brake*BrakingTime*BrakingTime;
            const FVector Residual=Gap-Heading*FMath::Clamp(Along,Minimum,Next*ToHit);
            // A short plant can check a sprint before it carries the player through the ball.
            const double Overrun=-(Residual|Heading);
            if (Overrun>0 && Gap.Size2D()<100 && Side*Heading.Y>0)
                GatherBrake+=Grip*Body.Gather*FMath::SmoothStep(24.,64.,Overrun);
            const double Distance=FMath::Min(Remaining,Residual.Size2D());
            const double Nudge=FMath::Min3(265.,FMath::Sqrt(2*Brake*Distance),Distance*16);
            Desired=(Desired+Residual.GetSafeNormal2D()*Nudge).GetClampedToMaxSize(RunCap);
        }
    }
    const bool Braking=(Velocity|Desired)<Speed*Speed-1;
    // The first step is the strongest and fades towards a sprint. Out of a shot the legs take a moment to drive again.
    const double PushOff=State==Phase::Outgoing ? .7+.3*FMath::SmoothStep(PlantTime,PlantTime+.25,Since) : 1.;
    const double Push=Grip*((Body.Push-Body.Fade*Speed/Body.Top)*PushOff);
    const FVector Before=Velocity;
    Velocity+=(Desired-Velocity).GetClampedToMaxSize((Braking ? GatherBrake : Push)*Step);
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
    Effort=FMath::Lerp(Effort,(Velocity-Before)/Step,.055);
    const double Stability=1-.5*Speed/545-(Braking && Speed>140 ? .17 : 0);
    Balance=FMath::Lerp(Balance,Stability,.035);
}
}
