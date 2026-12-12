#include "Athlete.h"

namespace Tennis
{
namespace
{
Practice Runner(bool Rally,FVector Start=FVector(-1045,0,0))
{
    Practice G;
    G.Rallying=G.Assist=Rally;
    G.State=Rally ? Phase::Outgoing : Phase::Free;
    G.Swing=5;
    for (Foot& F : G.Feet) F.At+=Start-G.Player;
    G.Player=Start;
    return G;
}

bool InsideCourt(FVector P)
{
    return P.X>-1389.9 && P.X<-700.1 && FMath::Abs(P.Y)<489.9;
}

// The feet are drawn from the body's motion. They must never hold the body back.
bool CheckBodyLeadsFeet()
{
    FRandomStream Random(73);
    double Farthest=0;
    for (bool Rally : {false,true})
    {
        Practice G=Runner(Rally);
        FVector Stick{};
        for (int i=0;i<240*60;++i)
        {
            if (i%47==0)
            {
                const double Angle=Random.FRandRange(0.f,2*PI);
                Stick=FVector(FMath::Cos(Angle),FMath::Sin(Angle),0)*(Random.RandRange(0,3)/3.);
            }
            const FVector Body=G.Player;
            const Foot Before[]={G.Feet[0],G.Feet[1]};
            G.Tick(Stick);
            const FVector Expected=Body+G.Velocity*Step;
            if (InsideCourt(G.Player) && !G.Player.Equals(Expected,1.e-6)) return false;
            const bool Airborne=G.Feet[0].Progress<1 && G.Feet[1].Progress<1;
            if (Airborne && G.Velocity.Size2D()<100 && G.Effort.Size2D()<600)
            {
                UE_LOG(LogTemp,Error,TEXT("Slow flight tick %d rally %d speed %.1f effort %.1f steps %.3f %.3f"),
                    i,Rally,G.Velocity.Size2D(),G.Effort.Size2D(),G.Feet[0].Progress,G.Feet[1].Progress);
                return false;
            }
            const Pose Body3D(G);
            for (int Leg=0;Leg<2;++Leg)
            {
                const Foot& F=G.Feet[Leg];
                if (Before[Leg].Progress>=1 && F.Progress>=1 && !F.At.Equals(Before[Leg].At,1.e-9)) return false;
                Farthest=FMath::Max(Farthest,FVector::Dist2D(F.At,G.Player));
                const FVector Socket=Body3D.Hip+FRotator(0,Body3D.Hips+90,0).Vector()*(Leg ? 10 : -10);
                if (FMath::Abs(FVector::Dist(Socket,Body3D.Knees[Leg])-46)>.01 ||
                    FMath::Abs(FVector::Dist(Body3D.Knees[Leg],Body3D.Ankles[Leg])-45)>.01) return false;
            }
        }
    }
    UE_LOG(LogTemp,Display,TEXT("Movement feet: farthest %.1f cm from the body"),Farthest);
    return Farthest<FootReach+640*Step+.01;
}

// The same push must cover the same ground whichever foot happens to step first.
bool CheckFirstStep()
{
    double Shortest=1.e9,Longest=0;
    for (FVector Direction : {FVector(0,1,0),FVector(0,-1,0),FVector(1,0,0),FVector(-1,0,0),FVector(.6,.8,0)})
    for (int First : {0,1})
    {
        Practice G=Runner(true);
        G.NextFoot=First;
        const FVector Start=G.Player;
        for (int i=0;i<96;++i) G.Tick(Direction);
        const double Travel=FVector::Dist2D(G.Player,Start);
        Shortest=FMath::Min(Shortest,Travel);
        Longest=FMath::Max(Longest,Travel);
    }
    UE_LOG(LogTemp,Display,TEXT("Movement first step: %.2f to %.2f cm in 400 ms"),Shortest,Longest);
    return Longest-Shortest<.01 && Shortest>120;
}

struct Sprint { double Half,Full,TopSpeedAt,StopDistance,StopTime,Reversal; };

Sprint Measure(bool Rally)
{
    Sprint S{};
    Practice G=Runner(Rally,FVector(-1045,-480,0));
    const double Top=Rally ? 640 : 545;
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
    const Sprint Rally=Measure(true), Drill=Measure(false);
    UE_LOG(LogTemp,Display,TEXT("Movement rally: %.0f cm in 0.5 s, %.0f cm in 1 s, top speed at %.2f s, stop in %.0f cm and %.2f s, reversal %.2f s"),
        Rally.Half,Rally.Full,Rally.TopSpeedAt,Rally.StopDistance,Rally.StopTime,Rally.Reversal);
    UE_LOG(LogTemp,Display,TEXT("Movement drill: %.0f cm in 0.5 s, %.0f cm in 1 s, top speed at %.2f s, stop in %.0f cm and %.2f s"),
        Drill.Half,Drill.Full,Drill.TopSpeedAt,Drill.StopDistance,Drill.StopTime);
    return FMath::IsWithin(Rally.Half,186.,200.) && FMath::IsWithin(Rally.Full,505.,521.) &&
        FMath::IsWithin(Rally.TopSpeedAt,.42,.54) && FMath::IsWithin(Rally.StopDistance,86.,96.) &&
        FMath::IsWithin(Rally.Reversal,.7,.84) &&
        FMath::IsWithin(Drill.Half,109.,119.) && FMath::IsWithin(Drill.Full,366.,388.) &&
        FMath::IsWithin(Drill.StopDistance,155.,172.);
}

bool CheckCadence()
{
    struct Pace { double Stick,Slowest,Fastest; bool Flight; };
    for (const Pace& P : {Pace{1,3.5,5.6,true},Pace{.5,3.2,5.6,false},Pace{.22,2.,6.2,false}})
    {
        Practice G=Runner(true,FVector(-1045,-480,0));
        int Steps=0,Flights=0;
        for (int i=0;i<300;++i)
        {
            if (i==72) Steps=Flights=0;
            const bool Up[]={G.Feet[0].Progress<1,G.Feet[1].Progress<1};
            G.Tick({0,P.Stick,0});
            for (int Leg=0;Leg<2;++Leg) Steps+=Up[Leg] && G.Feet[Leg].Progress>=1;
            Flights+=G.Feet[0].Progress<1 && G.Feet[1].Progress<1;
        }
        const double PerSecond=Steps/(228*Step);
        UE_LOG(LogTemp,Display,TEXT("Movement cadence: %.0f cm/s, %.1f steps/s, airborne %.0f%%"),
            G.Velocity.Y,PerSecond,Flights/2.28);
        if (PerSecond<P.Slowest || PerSecond>P.Fastest || (Flights>23)!=P.Flight) return false;
    }
    return true;
}

Practice Approach(double Speed,double Distance,int Frames)
{
    Practice G;
    G.Rallying=G.Assist=true;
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
            G.Footwork();
            G.Swing+=Step;
            if (G.Velocity.Size2D()>Before+1.e-6 && (G.HitFrame-G.Frame)*Step>AdjustmentWindow) return false;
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

bool CheckTransfer()
{
    for (int Wing : {-1,1})
    {
        Practice G=Runner(true);
        G.Side=Wing;
        G.State=Phase::Incoming;
        G.Load=G.Charge=1;
        G.Holding=true;
        G.Contact=G.Player+FVector(50,Wing*90.,100);
        for (int i=0;i<96;++i) G.Footwork();
        const auto Rear=G.Feet[int(Wing>0)].At;
        const auto Front=G.Feet[int(Wing<0)].At;
        const double Loaded=Wing*(Pose(G).Hip.Y-G.Player.Y);
        G.Holding=false;
        G.Committed=true;
        G.Swing=0;
        for (;G.Swing<G.Duration+.12;G.Swing+=Step)
        {
            G.Footwork();
            if (!Rear.Equals(G.Feet[int(Wing>0)].At) || !Front.Equals(G.Feet[int(Wing<0)].At)) return false;
        }
        const double Through=Wing*(Pose(G).Hip.Y-G.Player.Y);
        for (;G.Swing<G.Duration+.27;G.Swing+=Step) G.Footwork();
        const double Follow=G.Feet[int(Wing>0)].At.X-Rear.X;
        UE_LOG(LogTemp,Display,TEXT("Transfer wing %d: loaded %.1f through %.1f step %.1f cm"),Wing,Loaded,Through,Follow);
        if (Loaded<5 || Through>-4 || Follow<20 || !Front.Equals(G.Feet[int(Wing<0)].At)) return false;
    }
    return true;
}

bool CheckPreparation()
{
    Practice Waiting=Runner(true);
    Waiting.Feed();
    for (int i=0;i<Waiting.HitFrame-42;++i)
    {
        Waiting.Tick({});
        if (Waiting.Anticipation!=0 || FMath::Abs(Pose(Waiting).Turn)>.01) return false;
    }
    Waiting.Press();
    for (int i=0;i<24;++i) Waiting.Tick({});
    if (Pose(Waiting).Turn*Waiting.Side<10) return false;
    for (int Wing : {-1,1})
    {
        Practice G=Runner(true);
        G.Feed();
        G.Side=Wing;
        G.Setup=G.Player;
        G.Frame=G.HitFrame-94;
        G.ReleaseIn=94*Step-Windup;
        G.Velocity=FVector(0,220*Wing,0);
        for (int i=0;i<24;++i) G.Tick({0,double(Wing),0});
        if (G.Anticipation*Wing<.3 || Pose(G).Turn*Wing<10) return false;
    }
    return true;
}

// The first steps out of a shot are weaker than a free start, then full push returns.
bool CheckPushOff()
{
    Practice Free=Runner(true), After=Runner(true);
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

// The body leans into a push, sits back and sinks under braking, and rises in flight.
bool CheckWeight()
{
    Practice G=Runner(true,FVector(-1045,-480,0));
    const double Standing=Pose(G).Hip.Z;
    for (int i=0;i<40;++i) G.Tick({0,1,0});
    const Pose Driving(G);
    for (int i=0;i<200;++i) G.Tick({0,1,0});
    double Highest=0,Lowest=1000;
    for (int i=0;i<120;++i)
    {
        G.Tick({0,1,0});
        const double Height=Pose(G).Hip.Z;
        Highest=FMath::Max(Highest,Height);
        Lowest=FMath::Min(Lowest,Height);
    }
    const Pose Running(G);
    for (int i=0;i<36;++i) G.Tick({});
    const Pose Braking(G);
    const Pose Ahead(G,Step*.5);
    const double Lean[]={Driving.Chest.Y-Driving.Hip.Y,Running.Chest.Y-Running.Hip.Y,Braking.Chest.Y-Braking.Hip.Y};
    UE_LOG(LogTemp,Display,TEXT("Movement weight: lean %.1f driving, %.1f running, %.1f braking cm; hips %.1f standing, %.1f to %.1f running"),
        Lean[0],Lean[1],Lean[2],Standing,Lowest,Highest);
    return Lean[0]>Lean[1]+3 && Lean[1]>1 && Lean[2]<-1 && Highest-Lowest>3 && Highest<Standing &&
        Ahead.Hip.Equals(Braking.Hip+G.Velocity*Step*.5,1.e-6) && Ahead.Ankles[0].Equals(Braking.Ankles[0]) &&
        Ahead.Ankles[1].Equals(Braking.Ankles[1]);
}
}

bool CheckMovement()
{
    const bool Feet=CheckBodyLeadsFeet(), First=CheckFirstStep(), Coverage=CheckCoverage(), Cadence=CheckCadence();
    const bool Arrival=CheckArrival(), PushOff=CheckPushOff(), Weight=CheckWeight();
    UE_LOG(LogTemp,Display,TEXT("Movement checks: feet %d first step %d coverage %d cadence %d arrival %d push-off %d weight %d"),
        Feet,First,Coverage,Cadence,Arrival,PushOff,Weight);
    const bool Preparation=CheckPreparation();
    UE_LOG(LogTemp,Display,TEXT("Movement preparation: %d"),Preparation);
    return Feet && First && Coverage && Cadence && Arrival && PushOff && Weight && Preparation && CheckTransfer();
}
}
