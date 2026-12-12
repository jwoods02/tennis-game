#include "Athlete.h"

namespace Tennis
{
namespace
{
bool CheckBackhandGrip()
{
    for (int Hold : {12,78,185})
    {
        Practice G;
        G.Settings={{2,0,0,0,0,0,0,0}};
        G.Feed();
        bool Joined=false,Released=false;
        double LastGrip=0;
        for (int i=0;i<700;++i)
        {
            if (G.Frame==G.HitFrame-37-Hold && G.State==Phase::Incoming) G.Press();
            if (G.Holding && G.ReleaseIn<=0) G.Release();
            G.Tick(FVector::ZeroVector);
            const Pose P(G);
            const double Gap=FVector::Dist(P.Hands[0],P.Hands[1]+P.Axis*8);
            if (G.Side!=-1 || (i==0 && Gap<20) || FMath::Abs(P.SupportGrip-LastGrip)>.1)
            {
                UE_LOG(LogTemp,Error,TEXT("Grip transition at %d: %.3f to %.3f gap %.2f"),i,LastGrip,P.SupportGrip,Gap);
                return false;
            }
            if ((P.SupportGrip==1 || (i+1==G.HitFrame && G.State==Phase::Outgoing)) && Gap>.01)
            {
                UE_LOG(LogTemp,Error,TEXT("Grip separation at %d: %.2f"),i,Gap);
                return false;
            }
            Joined|=P.SupportGrip==1 && G.Frame<G.HitFrame;
            Released|=Joined && G.State!=Phase::Incoming && Gap>20;
            LastGrip=P.SupportGrip;
            for (int Arm=0;Arm<2;++Arm)
                if (FVector::Dist(P.Shoulders[Arm],P.Hands[Arm])>70.01)
                {
                    UE_LOG(LogTemp,Error,TEXT("Grip reach at %d arm %d: %.2f"),i,Arm,FVector::Dist(P.Shoulders[Arm],P.Hands[Arm]));
                    return false;
                }
        }
        UE_LOG(LogTemp,Display,TEXT("Grip hold %d pace %.1f joined %d released %d"),Hold,G.Pace,Joined,Released);
        if (!G.Pace || !Joined || !Released) return false;
    }
    return true;
}

bool CheckFinish()
{
    for (int Wing : {-1,1})
    {
        Practice G;
        G.Side=Wing;
        G.Load=G.Charge=1;
        G.Swing=G.Duration+.29;
        const Pose Drive(G);
        if (Drive.Hands[1].Z<=Drive.Chest.Z || (Drive.Hands[1].Y-Drive.Chest.Y)*Wing>=0) return false;
        G.Return=Stroke::Slice;
        const Pose Slice(G);
        if (Slice.Hands[1].Z>=Slice.Chest.Z || Slice.SupportGrip!=0) return false;
    }
    return true;
}

bool CheckPreparation()
{
    Practice G;
    G.Settings={{2,0,0,0,0,0,0,0}};
    G.Feed();
    const int ContactFrame=G.HitFrame;
    while (G.Frame<ContactFrame-111) G.Tick(FVector::ZeroVector);
    const Pose Before(G);
    UE_LOG(LogTemp,Display,TEXT("Preparation: turn %.1f racket X %.1f"),Before.Turn,Before.Racket.X-G.Player.X);
    if (G.Charge!=0 || Before.Turn>-55 || Before.Racket.X>G.Player.X) return false;
    G.Press();
    while (G.ReleaseIn>0) G.Tick(FVector::ZeroVector);
    const Pose Loaded(G);
    G.Release();
    const double Jump=FVector::Dist(Loaded.Racket,Pose(G).Racket);
    if (Jump>1)
    {
        UE_LOG(LogTemp,Error,TEXT("Racket jump at release %.2f cm"),Jump);
        return false;
    }
    while (G.Frame<ContactFrame && G.State==Phase::Incoming) G.Tick(FVector::ZeroVector);
    const Pose Impact(G);
    for (int i=0;i<36;++i) G.Tick(FVector::ZeroVector);
    UE_LOG(LogTemp,Display,TEXT("Backhand shoulders: before input %.1f, contact %.1f, follow %.1f"),
        Before.Turn,Impact.Turn,Pose(G).Turn);
    return G.State==Phase::Outgoing && FMath::Abs(Impact.Hips)<FMath::Abs(Impact.Turn)
        && Impact.Turn<-35 && Pose(G).Turn>0;
}

bool CheckFlight()
{
    Ball Flat=Ball::Launch({1100,0,125},{-760,0,0},2200,0,{});
    Ball Top=Flat, Under=Flat, Wind=Flat;
    Top.Spin.Y=-215;
    Under.Spin.Y=122;
    Wind.Court.Wind.Y=400;
    for (int i=0;i<95;++i)
        for (auto* BallPtr : {&Flat,&Top,&Under,&Wind}) BallPtr->Advance();
    if (!(Top.P.Z<Flat.P.Z && Flat.P.Z<Under.P.Z && Wind.P.Y>0 && Top.Spin.Size()<215)) return false;
    Machine Config;
    Config.Change(Setting::Surface,1);
    Ball Fast,Grippy;
    Fast.P={-810,0,4};
    Fast.V={-1930,0,-702};
    Fast.Court=Conditions::From(Config);
    Grippy=Fast;
    Config.Change(Setting::Surface,1);
    Grippy.Court=Conditions::From(Config);
    if (Fast.Advance()!=Event::Bounce || Grippy.Advance()!=Event::Bounce) return false;
    return Fast.V.Size2D()>Grippy.V.Size2D() && Fast.V.Z<Grippy.V.Z &&
        Grippy.V.Size()<1930 && Grippy.Spin.Y<0;
}

bool CheckRunningContact()
{
    for (int Wing : {1,-1})
    {
        bool Running=false;
        const int Press=Wing>0 ? 72 : 76;
        Practice G;
        G.Settings={{Wing==1 ? 4 : 5,0,0,2,0,0,0,0}};
        G.Toggle();
        for (int Frame=0;Frame<700 && !G.Attempts;++Frame)
        {
            if (Frame==Press) G.Press();
            if (G.Holding && G.ReleaseIn<=0) G.Release();
            const auto E=G.Tick(Frame<Press ? FVector(0,Wing,0) : FVector::ZeroVector);
            if (E!=Event::Hit) continue;
            const double Position=G.Player.Y;
            const double Gap=FVector::Dist(Pose(G).Racket,G.B.P);
            for (int i=0;i<24;++i) G.Tick(FVector::ZeroVector);
            const double Follow=Wing*(G.Player.Y-Position);
            UE_LOG(LogTemp,Display,TEXT("Running contact: wing %d press %d speed %.0f follow %.0f gap %.1f"),
                Wing,Press,G.SpeedAtHit,Follow,Gap);
            Running=G.Side==Wing && G.SpeedAtHit>140 && Follow>13 && G.ImpactBalance<.95 && Gap<5;
            break;
        }
        if (!Running) return false;
    }
    return true;
}

bool CheckMachine()
{
    int Failures=0,Count=0;
    double Lowest=1000,Highest=0;
    Practice G;
    for (int Pace=0;Pace<3;++Pace)
    for (int Spin=0;Spin<3;++Spin)
    for (int Depth=0;Depth<3;++Depth)
    for (int Arc=0;Arc<2;++Arc)
    for (int Surface=0;Surface<3;++Surface)
    for (int Air=0;Air<4;++Air)
    for (int Placement : {1,2,3,4,5})
    {
        G.Settings={{Placement,Depth,Spin,Pace,Arc,Surface,Air,0}};
        G.Feed();
        ++Count;
        if (!G.FirstBounce || G.HitFrame<=G.FirstBounce || G.Contact.Z>162 || G.Contact.Z<28)
        {
            if (Failures<8)
                UE_LOG(LogTemp,Display,TEXT("Bad feed pace %d spin %d depth %d arc %d surface %d air %d: bounce %d hit %d height %.0f"),
                    Pace,Spin,Depth,Arc,Surface,Air,G.FirstBounce,G.HitFrame,G.Contact.Z);
            ++Failures;
        }
        Lowest=FMath::Min(Lowest,G.Contact.Z);
        Highest=FMath::Max(Highest,G.Contact.Z);
    }
    UE_LOG(LogTemp,Display,TEXT("Machine: %d feeds, %d unreachable, heights %.1f to %.1f"),Count,Failures,Lowest,Highest);
    return !Failures;
}

bool CheckReturns()
{
    int Errors=0;
    for (int Wing=1;Wing<=2;++Wing)
    for (int Incoming=0;Incoming<3;++Incoming)
    for (int Shot=0;Shot<3;++Shot)
    {
        Practice G;
        G.Settings={{Wing,0,Incoming,0,0,0,0,Shot}};
        G.Toggle();
        G.Press();
        double Gap=1000;
        for (int i=0;i<1000 && !G.Attempts;++i)
        {
            if (G.Holding && G.ReleaseIn<=0) G.Release();
            if (G.Tick(FVector::ZeroVector)==Event::Hit)
                Gap=FVector::Dist(Pose(G).Racket,G.B.P);
        }
        if (G.In!=1 || Gap>5 || G.Side!=(Wing==1 ? 1 : -1)) ++Errors;
        UE_LOG(LogTemp,Display,TEXT("Return %d/%d/%d: %s, height %.1f, gap %.1f, clearance %.1f, pace %.0f"),
            Wing,Incoming,Shot,*G.Feedback,G.ContactHeight,Gap,G.B.NetClearance,G.Pace);
    }
    return !Errors;
}

bool CheckRun()
{
    Practice G;
    G.Player.Y=-300;
    for (auto& F : G.Feet) F.At.Y-=300;
    G.Toggle();
    bool Carried=false;
    for (int Frame=0;Frame<960 && !G.Attempts;++Frame)
    {
        if (Frame==72) G.Press();
        if (G.Holding && G.ReleaseIn<=0) G.Release();
        G.Tick(Frame<120 ? FVector(0,1,0) : FVector::ZeroVector);
        if (Frame==100) Carried=G.Velocity.Y>180 && G.Load>0 && G.Aim.IsNearlyZero();
    }
    UE_LOG(LogTemp,Display,TEXT("Run: %s, carried %d, position %.0f, target %.0f, hit speed %.0f"),
        *G.Feedback,Carried,G.Player.Y,G.Setup.Y,G.SpeedAtHit);
    return Carried && G.In==1;
}
}

bool CheckPractice()
{
    const bool GripOK=CheckBackhandGrip() && CheckPreparation() && CheckFinish();
    UE_LOG(LogTemp,Display,TEXT("Backhand grip: %d"),GripOK);
    const bool FlightOK=CheckFlight() && GripOK;
    const bool MovingOK=CheckRunningContact();
    UE_LOG(LogTemp,Display,TEXT("Ball forces %d running contact %d"),FlightOK,MovingOK);
    const bool MachineOK=CheckMachine();
    const bool ReturnsOK=CheckReturns();
    const bool RunOK=CheckRun();
    struct Case
    {
        double ReleaseIn, StartY, Direction;
        bool Hit;
    };
    const Case Shots[] = {
        {0,0,0,true}, {.067,-64,-1,true}, {-.062,72,1,true},
        {.24,0,0,false}, {-.14,0,0,false}, {0,300,0,false}
    };
    for (const auto& Shot : Shots)
    {
        Practice G;
        G.Player.Y=Shot.StartY;
        for (Foot& F : G.Feet) F.At.Y+=Shot.StartY;
        G.Toggle();
        G.Press();
        bool Hit=false;
        for (int Frame=0;Frame<960 && !G.Attempts;++Frame)
        {
            if (G.Holding && G.ReleaseIn<=Shot.ReleaseIn) G.Release();
            if (G.Tick({0,Shot.Direction,0})==Event::Hit)
            {
                Hit=true;
                const Pose Body(G);
                if (FVector::Dist(G.B.P,Body.Racket)>5 || G.B.V.X<=0) return false;
            }
        }
        UE_LOG(LogTemp,Display,TEXT("Practice case: %.0f ms, start %.0f, hit %d, %s"),
            Shot.ReleaseIn*1000,Shot.StartY,Hit,*G.Feedback);
        if (Hit!=Shot.Hit || G.Attempts!=1 || G.In!=int(Shot.Hit)) return false;
        if (Hit && Shot.Direction*G.B.P.Y<0) return false;
    }

    Practice G;
    G.Press();
    for (int i=0;i<16;++i) G.Tick(FVector::ZeroVector);
    const Pose Tap(G);
    for (int i=0;i<154;++i) G.Tick(FVector::ZeroVector);
    const Pose Full(G);
    UE_LOG(LogTemp,Display,TEXT("Wind-up: %.1f to %.1f degrees, racket travel %.1f cm"),
        Tap.Turn, Full.Turn, Tap.Racket.X-Full.Racket.X);
    if (Tap.Turn>15 || Full.Turn<85 || Tap.Racket.X-Full.Racket.X<90) return false;
    G.Release();
    for (int i=0;i<240;++i) G.Tick(FVector::ZeroVector);
    if (G.Attempts || FMath::Abs(Pose(G).Turn)>1) return false;
    return MachineOK && ReturnsOK && RunOK && FlightOK && MovingOK;
}
}
