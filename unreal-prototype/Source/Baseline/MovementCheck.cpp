#include "Practice.h"

namespace Tennis
{
namespace
{
Practice Runner(FVector Start=FVector(-1045,0,0))
{
    Practice G;
    G.Assist=true;
    G.State=Phase::Outgoing;
    G.Swing=5;
    G.Player=Start;
    return G;
}

bool InsideCourt(FVector P)
{
    return P.X>-1389.9 && P.X<-700.1 && FMath::Abs(P.Y)<489.9;
}

// Nothing may move the body except its own velocity.
bool CheckMomentum()
{
    FRandomStream Random(73);
    Practice G=Runner();
    FVector Stick{};
    for (int i=0;i<240*60;++i)
    {
        if (i%47==0)
        {
            const double Angle=Random.FRandRange(0.f,2*PI);
            Stick=FVector(FMath::Cos(Angle),FMath::Sin(Angle),0)*(Random.RandRange(0,3)/3.);
        }
        const FVector Body=G.Player;
        G.Tick(Stick);
        if (InsideCourt(G.Player) && !G.Player.Equals(Body+G.Velocity*Step,1.e-6)) return false;
    }
    return true;
}

struct Sprint { double Half,Full,TopSpeedAt,StopDistance,StopTime,Reversal; };

Sprint Measure(int Mode=0)
{
    Sprint S{};
    Practice G=Runner(FVector(-1045,-480,0));
    G.Settings.Values[int(Setting::Movement)]=Mode;
    const double Top=G.RunCap=Athletics::For(G.Settings).Top;
    const double Start=G.Player.Y;
    for (int i=1;i<=360;++i)
    {
        G.Tick({0,1,0});
        if (i==120) S.Half=G.Player.Y-Start;
        if (i==240) S.Full=G.Player.Y-Start;
        if (!S.TopSpeedAt && G.Velocity.Y>=.98*Top) S.TopSpeedAt=i*Step;
    }
    Practice Turn=G;
    const double From=G.Player.Y;
    for (int i=1;G.Velocity.Y>0 && i<480;++i)
    {
        G.Tick({});
        S.StopTime=i*Step;
    }
    S.StopDistance=G.Player.Y-From;
    for (int i=1;Turn.Velocity.Y>-.98*Top && i<960;++i)
    {
        Turn.Tick({0,-1,0});
        S.Reversal=i*Step;
    }
    return S;
}

// Locks the ground a player can cover. Change these on purpose, with a playtest, not by accident.
bool CheckCoverage()
{
    const Sprint Rally=Measure();
    UE_LOG(LogTemp,Display,TEXT("Movement rally: %.0f cm in 0.5 s, %.0f cm in 1 s, top speed at %.2f s, stop in %.0f cm and %.2f s, reversal %.2f s"),
        Rally.Half,Rally.Full,Rally.TopSpeedAt,Rally.StopDistance,Rally.StopTime,Rally.Reversal);
    const Sprint Human=Measure(1);
    UE_LOG(LogTemp,Display,TEXT("Movement human: %.0f cm in 0.5 s, %.0f cm in 1 s, top speed at %.2f s, stop in %.0f cm and %.2f s, reversal %.2f s"),
        Human.Half,Human.Full,Human.TopSpeedAt,Human.StopDistance,Human.StopTime,Human.Reversal);
    const Sprint Balanced=Measure(2);
    UE_LOG(LogTemp,Display,TEXT("Movement balanced: %.0f cm in 0.5 s, %.0f cm in 1 s, top speed at %.2f s, stop in %.0f cm and %.2f s, reversal %.2f s"),
        Balanced.Half,Balanced.Full,Balanced.TopSpeedAt,Balanced.StopDistance,Balanced.StopTime,Balanced.Reversal);
    return FMath::IsWithin(Balanced.Half,Human.Half,Rally.Half) && FMath::IsWithin(Balanced.Full,Human.Full,Rally.Full) &&
        FMath::IsWithin(Balanced.StopDistance,Rally.StopDistance,Human.StopDistance) &&
        FMath::IsWithin(Balanced.Reversal,Rally.Reversal,Human.Reversal) && FMath::IsWithin(Rally.Half,186.,200.) && FMath::IsWithin(Rally.Full,505.,521.) &&
        FMath::IsWithin(Rally.TopSpeedAt,.42,.54) && FMath::IsWithin(Rally.StopDistance,86.,96.) &&
        FMath::IsWithin(Rally.Reversal,.7,.84);
}

Practice Approach(double Speed,double Distance,int Frames)
{
    Practice G;
    G.Assist=true;
    G.State=Phase::Incoming;
    G.Velocity={0,-Speed,0};
    G.PreviousStick={0,-1,0};
    G.Setup=G.Player+FVector(0,-Distance,0);
    G.Side=-1;
    G.HitFrame=Frames;
    G.Contact=G.Setup+FVector(50,-81,60);
    G.Press();
    return G;
}

// With time in hand the run eases into the setup. A late arrival still brakes as hard as before.
bool CheckArrival()
{
    struct Case { double Speed,Distance; int Frames; double HardestAllowed,SetBy; };
    for (const Case& C : {Case{415,80,163,1250,.25},Case{300,120,200,1000,.25},Case{490,169,134,2251,.05},Case{640,300,150,2251,0}})
    {
        Practice G=Approach(C.Speed,C.Distance,C.Frames);
        double Hardest=0,SetFor=0;
        for (;G.Frame<G.HitFrame;++G.Frame)
        {
            G.ReleaseIn=(G.HitFrame-G.Frame)*Step-Windup;
            if (G.Holding && G.ReleaseIn<=0) G.Release();
            const double Before=G.Velocity.Size2D();
            G.Move({0,-1,0});
            G.Swing+=Step;
            if (Before>100) Hardest=FMath::Max(Hardest,(Before-G.Velocity.Size2D())/Step);
            SetFor=G.Velocity.Size2D()<12 ? SetFor+Step : 0;
        }
        const double Gap=FVector::Dist2D(G.Player,G.Setup);
        UE_LOG(LogTemp,Display,TEXT("Movement arrival: %.0f cm/s over %.0f cm in %.2f s: hardest braking %.0f cm/s2, set %.2f s early, gap %.1f cm"),
            C.Speed,C.Distance,C.Frames*Step,Hardest,SetFor,Gap);
        if (Hardest>C.HardestAllowed || Gap>2 || SetFor<C.SetBy) return false;
    }
    return true;
}

// The first steps out of a shot are weaker than a free start, then full push returns.
bool CheckPushOff()
{
    Practice Free=Runner(), After=Runner();
    After.Swing=After.Duration;
    for (int i=0;i<int(PlantTime/Step)+1;++i) After.Tick({});
    const FVector Start=After.Player;
    for (int i=0;i<72;++i)
    {
        Free.Tick({0,1,0});
        After.Tick({0,1,0});
    }
    const double Ratio=FVector::Dist2D(After.Player,Start)/FVector::Dist2D(Free.Player,FVector(-1045,0,0));
    for (int i=0;i<120;++i) After.Tick({0,1,0});
    UE_LOG(LogTemp,Display,TEXT("Movement push-off: %.0f%% of a free start over 300 ms, %.0f cm/s after 800 ms"),
        Ratio*100,After.Velocity.Y);
    return Ratio>.74 && Ratio<.93 && After.Velocity.Y>630;
}

}

bool CheckMovement()
{
    const bool Momentum=CheckMomentum(), Coverage=CheckCoverage(), Arrival=CheckArrival(), PushOff=CheckPushOff();
    UE_LOG(LogTemp,Display,TEXT("Movement checks: momentum %d coverage %d arrival %d push-off %d"),Momentum,Coverage,Arrival,PushOff);
    return Momentum && Coverage && Arrival && PushOff;
}
}
