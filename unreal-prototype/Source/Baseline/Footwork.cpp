#include "Practice.h"

namespace Tennis
{
void Practice::Move(FVector Stick)
{
    const double Speed=Velocity.Size2D();
    const double Grip=State==Phase::Free ? Conditions::From(Settings).Traction : B.Court.Traction;
    const double Brake=910*Grip;
    const bool Tracking=(Holding || Committed) && State==Phase::Incoming && Chase;
    FVector Desired=Stick*545;
    if (Holding || Grace>0 || Swing<Duration+.13) Desired=FVector::ZeroVector;
    const FVector Gap=Setup-Player;
    if (Tracking)
    {
        const double Cap=FMath::Max(195.,Carry.Size2D());
        const double Distance=Gap.Size2D();
        const double StopSpeed=FMath::Sqrt(2*Brake*Distance);
        Desired=Gap.GetSafeNormal2D()*FMath::Min3(Cap,StopSpeed,Distance*11);
    }
    const bool Braking=(Velocity|Desired)<Speed*Speed-1;
    const double Plant=FMath::Max(Feet[0].Progress<1 ? 1-Feet[0].Progress : 0.,
                                  Feet[1].Progress<1 ? 1-Feet[1].Progress : 0.);
    const double Push=Grip*(980-340*Speed/545)*(.85+.34*Plant);
    Velocity+=(Desired-Velocity).GetClampedToMaxSize((Braking ? Brake : Push)*Step);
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
    const bool Plant=Movement==Gait::Plant;
    const double Interval=Movement==Gait::Adjust ? .125 : .17-.065*Run;
    const double Heading=FMath::Clamp(Velocity.Y/420.,-1.,1.)*72*Run;
    auto Goal=[&](int Index,double Lead)
    {
        const double S=Index ? 1. : -1.;
        const FVector Stance=FVector(-S*(4+Side*Load*13),S*(30+Load*3-Run*19+(Plant ? 4 : 0)),0)
            .RotateAngleAxis(Heading,FVector::UpVector);
        return Player+Stance+Velocity*Lead;
    };
    if (Feet[0].Progress>=1 && Feet[1].Progress>=1)
    {
        const double Left=FVector::Dist2D(Feet[0].At,Goal(0,Interval*.65));
        const double Right=FVector::Dist2D(Feet[1].At,Goal(1,Interval*.65));
        if (FMath::Max(Left,Right)<9) return;
        int Index=FMath::Abs(Left-Right)<5 ? NextFoot : int(Right>Left);
        if (Movement==Gait::Shuffle && FMath::Abs(Velocity.Y)>100)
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
        F.EndYaw=Heading+(Index ? 12 : -12)+Side*Load*17;
    }
    F.At=FMath::Lerp(F.Start,F.End,Blend);
    F.At=Player+(F.At-Player).GetClampedToMaxSize2D(46.);
    F.At.Z=F.Progress>=1 ? 0 : (3+Run*12)*FMath::Square(FMath::Sin(PI*F.Progress));
    F.Yaw=FMath::Lerp(F.StartYaw,F.EndYaw,Blend);
}
}
