#include "Athlete.h"

namespace Tennis
{
bool CheckPractice()
{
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
    double LastTurnY=0;
    for (int i=0;i<1200;++i)
    {
        if (i==960) LastTurnY=G.Player.Y;
        const FVector A=G.Feet[0].At, B=G.Feet[1].At;
        const FVector Directions[] = {{0,1,0},{0,-1,0},{.7,.7,0},{-1,0,0},{0,-1,0}};
        G.Tick(Directions[i/240]);
        if (!G.Feet[0].At.Equals(A) && !G.Feet[1].At.Equals(B)) return false;
        const Pose Body(G);
        for (int Leg=0;Leg<2;++Leg)
        {
            const FVector Socket=Body.Hip+FRotator(0,Body.Hips+90,0).Vector()*(Leg ? 10 : -10);
            if (FMath::Abs(FVector::Dist(Socket,Body.Knees[Leg])-46)>.01 ||
                FMath::Abs(FVector::Dist(Body.Knees[Leg],Body.Ankles[Leg])-45)>.01) return false;
        }
    }
    UE_LOG(LogTemp,Display,TEXT("Movement: last run from %.1f to %.1f cm"),LastTurnY,G.Player.Y);
    return LastTurnY-G.Player.Y > 200;
}
}
