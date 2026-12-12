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
    for (int i=0;i<120;++i) G.Tick(FVector::ZeroVector);
    if (Pose(G).Turn<60) return false;
    G.Release();
    for (int i=0;i<240;++i) G.Tick(FVector::ZeroVector);
    if (G.Attempts || FMath::Abs(Pose(G).Turn)>1) return false;
    for (int i=0;i<360;++i)
    {
        const FVector A=G.Feet[0].At, B=G.Feet[1].At;
        G.Tick(FVector(0,i<180 ? 1 : -1,0));
        if (!G.Feet[0].At.Equals(A) && !G.Feet[1].At.Equals(B)) return false;
    }
    return G.Velocity.Y<0;
}
}
