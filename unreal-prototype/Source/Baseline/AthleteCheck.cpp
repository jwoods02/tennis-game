#include "Practice.h"
#include "ShotReview.h"
#include "Misc/FileHelper.h"

namespace Tennis
{
namespace
{
Practice Player(const AthleteBank& Bank)
{
    Practice P;
    P.Settings.Athletes=&Bank;
    P.Settings.Values[int(Setting::Movement)]=2;
    P.RunCap=AthleteLimits::For(2).Speed;
    P.Assist=true;
    return P;
}

bool CourtMovement(const AthleteBank& Bank)
{
    bool Passed=true;
    for (int Side : {-1,1})
    {
        Practice Run=Player(Bank);
        const FVector Right(0,Side,0);
        int FirstMeter=0;
        for (int I=1;I<=168;++I)
        {
            Run.Move(Right);
            if (!FirstMeter && FMath::Abs(Run.Player.Y)>100) FirstMeter=I;
        }
        const double Entry=Side*Run.Player.Y;
        Practice Stop=Run;
        double Outside=0;
        int Reverse=0;
        for (int I=1;I<=216;++I)
        {
            Run.Move(-Right);
            Stop.Move({});
            if (I==12 && (!Run.Motion.Reversing || Stop.Motion.Reversing || !Stop.TurnPlant.Active())) Passed=false;
            if (Run.Velocity.Y*Side<0 && !Reverse) Reverse=I;
            Outside=FMath::Max(Outside,Side*Run.Player.Y);
        }
        const double Overshoot=Outside-Entry;
        UE_LOG(LogTemp,Display,TEXT("Athlete move: side %d first metre %.3fs, turn %.3fs, outside %.1f, settle %.1f, recovery %.1f"),
            Side,FirstMeter*Step,Reverse*Step,Overshoot,Side*Stop.Player.Y,Side*Run.Player.Y);
        Passed&=Reverse>0 && Reverse*Step<.53 && FirstMeter*Step>.27 && FirstMeter*Step<.58 &&
            Stop.Velocity.Size2D()<.01 && Run.Velocity.Y*Side< -430;
    }
    return Passed;
}

bool Points(const AthleteBank& Bank,int Count,int Level,FString& Rows)
{
    Practice Near=Player(Bank);
    Rally Game;
    Game.Level=Level;
    Game.Random.Initialize(380119);
    Game.Start(Near);
    int Running=0, Hits=0, Forehands=0, Touch=0, Splits=0, Late=0;
    double Speed=0;
    int Shapes[4]{};
    int Styles[6]{};
    for (int I=0;Game.Played<Count && I<Count*240*180;++I)
    {
        const bool Far=Game.FarReceiving;
        auto& P=Far ? Game.Opponent : Near;
        const Event E=Game.Tick(Near,{},true);
        if (Near.Motion.Action==Footwork::Split && Near.Motion.StepTime==0.) ++Splits;
        if (E!=Event::Hit && E!=Event::Miss) continue;
        if (E==Event::Hit)
        {
            ++Hits;
            ++Shapes[int(P.Return)];
            ++Styles[int(P.Motion.Plan.Form)];
            Forehands+=int(P.Side>0);
            Running+=int(P.SpeedAtHit>214.);
            Speed+=P.SpeedAtHit;
            Touch+=int(P.Controlled);
            if (P.Racket.Normal.ContainsNaN() || P.B.V.ContainsNaN() || !P.Motion.Plan.Valid() ||
                P.SpeedAtHit>P.RunCap+1. || FVector::Dist(P.Contact,P.B.P)>.01) return false;
        }
        else ++Late;
        if (!Rows.IsEmpty())
        {
            const auto& M=P.Motion;
            ShotReview Report;
            Report.Measure(P);
            const FVector Gap=P.Contact-P.Player;
            Rows+=FString::Printf(TEXT("%d,%d,%d,%d,%d,%d,%s,%s,%.2f,%.2f,%.1f,%.1f,%.1f,%.1f,%.1f,%.1f,%.1f,%.1f,%.2f,%.1f,%.1f,%.1f,%.1f,%.1f,%.2f,%.1f,%.1f,%.1f,%s,%s\n"),
                Level,Near.FeedNumber,Game.Hits,int(Far),int(P.Return),P.Side,Name(M.Plan.Form),*Game.Decision,
                M.Plan.Demand,M.Plan.TravelWeight,P.Player.X,P.Player.Y,P.Velocity.X,P.Velocity.Y,Gap.X,Gap.Y,
                Gap.Z,P.Pace,P.Quality,Report.Landing.X,Report.Landing.Y,Report.Net,Report.Spin,Report.Raw,
                P.Charge,M.Plan.Carry.Size2D(),FVector::Dist2D(P.Setup,P.Player),P.Racket.Offset,*Report.Outcome,
                E==Event::Hit ? *P.Feedback : *P.MissReason);
        }
    }
    UE_LOG(LogTemp,Display,TEXT("Athlete rallies %s: %d points, %d contacts (%.2f per point), longest %d, %.1f cm/s mean, %d running, %d touch, %d misses, %d splits"),
        Game.LevelName(),Game.Played,Hits,(double)Hits/Count,Game.Longest,Speed/FMath::Max(1,Hits),Running,Touch,Late,Splits);
    UE_LOG(LogTemp,Display,TEXT("Athlete strokes: %d FH / %d BH | %d topspin %d flat %d slice %d lob | %d blocks %d rally %d drives %d running %d stretch %d jammed"),
        Forehands,Hits-Forehands,Shapes[0],Shapes[1],Shapes[2],Shapes[3],Styles[0],Styles[1],Styles[2],Styles[3],Styles[4],Styles[5]);
    return Game.Played==Count && Game.Longest>=4 && Forehands>0 && Hits>Forehands && Splits>0;
}
}

bool CheckAthletes()
{
    AthleteBank Bank;
    if (!Bank.Load()) { UE_LOG(LogTemp,Error,TEXT("Athlete pack could not be read")); return false; }
    int Count=20;
    FParse::Value(FCommandLine::Get(),TEXT("AthletePoints="),Count);
    Count=FMath::Clamp(Count,1,1000);
    bool Good=CourtMovement(Bank);
    FString Rows;
    if (FParse::Param(FCommandLine::Get(),TEXT("AthleteTrace")))
        Rows=TEXT("level,point,hit,far,type,side,form,decision,demand,stride,x,y,vx,vy,rx,ry,z,pace,quality,depth,width,net,spin,ms,charge,carry,gap,offset,outcome,feedback\n");
    for (int Level : {0,1}) Good&=Points(Bank,Count,Level,Rows);
    if (!Rows.IsEmpty()) FFileHelper::SaveStringToFile(Rows,*(FPaths::ProjectSavedDir()/TEXT("Athlete/points.csv")));
    if (Good) { UE_LOG(LogTemp,Display,TEXT("Athlete simulation passed")); }
    else { UE_LOG(LogTemp,Error,TEXT("Athlete simulation failed")); }
    return Good;
}
}
