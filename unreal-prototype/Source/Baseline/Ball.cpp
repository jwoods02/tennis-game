#include "Practice.h"

namespace Tennis
{
namespace
{
// World distances are centimetres. Spin is angular velocity in rad/s.
constexpr double Radius=BallRadius, Mass=.0577, Drag=.507, InertiaRatio=.63;
constexpr double AreaOverMass=PI*Radius*Radius/(2.e6*Mass);
const FVector Up(0,0,1);

FVector Acceleration(FVector Air, FVector Spin, double Density)
{
    const double Speed=Air.Size();
    const FVector Lift=Spin^Air;
    const double Factor=FMath::Min(.64*Radius,.34*Speed*Speed/FMath::Max(1.,Lift.Size()));
    return FVector(0,0,-981)+(Lift*Factor-Air*(Drag*Speed))*(Density*AreaOverMass);
}

struct MenuRow
{
    const TCHAR* Title;
    int Count;
    const TCHAR* Options[4];
};
const MenuRow Rows[] = {
    {TEXT("Court"),3,{TEXT("Hard"),TEXT("Fast hard"),TEXT("Grippy hard")}},
    {TEXT("Air"),4,{TEXT("Still"),TEXT("Crosswind"),TEXT("Headwind"),TEXT("Altitude")}},
    {TEXT("Movement"),3,{TEXT("Sharp"),TEXT("Human"),TEXT("Balanced")}}
};
static_assert(UE_ARRAY_COUNT(Rows)==int(Setting::Count));
}

void MatchSettings::Change(Setting Key,int Delta)
{
    const int N=Rows[int(Key)].Count;
    Values[int(Key)]=(Get(Key)+Delta+N)%N;
}
const TCHAR* MatchSettings::Label(Setting Key) const { return Rows[int(Key)].Title; }
const TCHAR* MatchSettings::Value(Setting Key) const { return Rows[int(Key)].Options[Get(Key)]; }

const Athletics& Athletics::For(const MatchSettings& Config)
{
    static const Athletics Sharp{.CarryEase=.45,.BallPace=.94,.Width=.95};
    // Starting and stopping follow professional match tracking. The ball slows to give the time back.
    static const Athletics Human{.Top=590, .Push=1250, .Fade=1150, .Brake=900, .Gather=760, .CarryEase=.3,
        .ReachSpeed=520, .ReachDelay=.3, .FeedLead=.8, .FeedPace=400, .BallPace=.92, .Width=.9};
    static const Athletics Balanced{.Top=615, .Push=1670, .Fade=1320, .Brake=1530, .Gather=1300, .CarryEase=.37,
        .ReachSpeed=550, .ReachDelay=.22, .FeedLead=.69, .FeedPace=430, .BallPace=.93, .Width=.925};
    const int Mode=Config.Get(Setting::Movement);
    return Mode==2 ? Balanced : Mode==1 ? Human : Sharp;
}

Conditions Conditions::From(const MatchSettings& Config)
{
    Conditions C;
    switch (Config.Get(Setting::Surface))
    {
        case 1: C.Friction=.39; C.Restitution=.69; C.Traction=.92; break;
        case 2: C.Friction=.78; C.Restitution=.81; C.Traction=1.06; break;
    }
    switch (Config.Get(Setting::Air))
    {
        case 1: C.Wind.Y=360; break;
        case 2: C.Wind.X=-420; break;
        case 3: C.Density=1.02; break;
    }
    return C;
}

void Ball::Fly(double Seconds)
{
    const FVector Air=V-Court.Wind;
    const FVector Mid=Air+Acceleration(Air,Spin,Court.Density)*(.5*Seconds);
    P+=(Mid+Court.Wind)*Seconds;
    V+=Acceleration(Mid,Spin,Court.Density)*Seconds;
    Spin*=1-.07*Seconds;
}

Ball Ball::Launch(FVector From,FVector To,double Speed,double Rotation,const Conditions& Surface,double Sidespin)
{
    Ball Shot;
    Shot.Court=Surface;
    Shot.P=From;
    const FVector Direction=(To-From).GetSafeNormal2D();
    Shot.V=Direction*Speed;
    Shot.Spin=(Up^Direction)*Rotation+Up*Sidespin;
    // Solve in calm air. Wind still moves a correctly aimed ball off target.
    double Lo=-1200, Hi=3000;
    const double Distance=FVector::Dist2D(From,To);
    for (int i=0;i<14;++i)
    {
        Shot.V.Z=(Lo+Hi)*.5;
        Ball Test=Shot;
        Test.Court.Wind=FVector::ZeroVector;
        for (int j=0;j<180;++j)
        {
            const double Left=Distance-FVector::Dist2D(Test.P,From);
            if (Left<.05) break;
            Test.Fly(FMath::Min(1./60,Left/FMath::Max(1.,(Test.V|Direction))));
        }
        if (Sidespin && i==13)
        {
            const FQuat Aim=FQuat::FindBetweenNormals((Test.P-From).GetSafeNormal2D(),Direction);
            Shot.V=Aim.RotateVector(Shot.V);
            Shot.Spin=Aim.RotateVector(Shot.Spin);
        }
        if (Test.P.Z<Radius) Lo=Shot.V.Z;
        else Hi=Shot.V.Z;
    }
    return Shot;
}

Event Ball::Advance(bool Boundaries)
{
    const FVector Start=P;
    if (P.Z<=Radius+.01 && FMath::Abs(V.Z)<32 && Bounces)
    {
        P.Z=Radius;
        V.Z=0;
        V=V.GetSafeNormal2D()*FMath::Max(0.,V.Size2D()-145.*Step);
        Spin=(Up^V)/Radius;
        P+=V*Step;
    }
    else
    {
        Fly(Step);
        if (Start.X*P.X<=0 && Start.X!=0)
        {
            const FVector Tape=FMath::Lerp(Start,P,Start.X/(Start.X-P.X));
            NetClearance=Tape.Z-Radius-91.4-15.6*FMath::Square(Tape.Y/640);
            if (Boundaries && FMath::Abs(Tape.Y)<640 && NetClearance<0)
            {
                P=FVector(FMath::Sign(Start.X)*Radius,Tape.Y,FMath::Max(Radius,Tape.Z));
                V=FVector(-V.X*.085,V.Y*.24,FMath::Min(0.,V.Z*.32));
                Spin*=.18;
                return Event::Net;
            }
        }
    }
    if (Boundaries)
    {
        auto Fence=[&](double& Position,double& Speed,double Limit)
        {
            if (FMath::Abs(Position)<=Limit-Radius || Position*Speed<=0) return false;
            Position=FMath::Sign(Position)*(Limit-Radius);
            Speed*=-.48;
            V*=.59;
            Spin*=.37;
            P.Z=FMath::Max(Radius,P.Z);
            return true;
        };
        if (Fence(P.X,V.X,BackFence) || Fence(P.Y,V.Y,SideFence)) return Event::Fence;
    }
    if (P.Z>Radius || V.Z>=0) return Event::None;
    const double Remaining=Step*FMath::Clamp((Radius-P.Z)/(Start.Z-P.Z),0.,1.);
    Bounce=P-V*Remaining;
    Bounce.Z=Radius;
    const double Normal=-V.Z*(1+FMath::Clamp(Court.Restitution-.00009*(-V.Z-600),.54,.86));
    const FVector Arm=-Up*Radius;
    const FVector Slip=FVector(V.X,V.Y,0)+(Spin^Arm);
    // Limit tangential impulse both by available grip and by the onset of rolling.
    const FVector Kick=(-Slip*(InertiaRatio/(1+InertiaRatio))).GetClampedToMaxSize(Court.Friction*Normal);
    V+=Kick+Up*Normal;
    Spin+=(Arm^Kick)/(InertiaRatio*Radius*Radius);
    P=Bounce+V*Remaining;
    ++Bounces;
    return Event::Bounce;
}
}
