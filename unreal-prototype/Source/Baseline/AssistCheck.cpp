#include "BaselineGameMode.h"
#include "UnrealClient.h"

namespace Tennis
{
namespace
{
bool CheckProfiles()
{
    ShotAssists Restored;
    for (int I=0;I<4;++I)
    {
        ShotAssists Config=ShotAssists::Profile(I);
        if (I==3)
        {
            MovementOption(Config,3).Change(-1);
            ShotOption(Config,Stroke::Slice,1).Change(1);
            ShotOption(Config,Stroke::Lob,5).Change(1);
        }
        const FString Data=Config.Encode();
        if (!Restored.Decode(Data) || Restored.Encode()!=Data || Restored.Decode(Data+TEXT(" 13")) ||
            Restored.Decode(TEXT("v1 2 0")) || Restored.Encode()!=Data) return false;
    }
    return Restored.Shots[int(Stroke::Slice)].Timing==70 && Restored.Shots[int(Stroke::Flat)].Timing==35 &&
        Restored.Shots[int(Stroke::Lob)].Margin==5 && Restored.Depth==-10;
}

bool CheckStrings()
{
    RacketImpact R;
    R.Normal=FVector::ForwardVector;
    R.Axis=FVector::RightVector;
    R.Velocity={1350,0,810};
    Ball Feed;
    Feed.P={BallRadius,0,0};
    Feed.V={-1200,0,0};
    Feed.Bounces=1;
    Ball Clean=Feed, Edge=Feed, Heavy=Feed, Off=Feed, Away=Feed;
    Edge.P.Y=11;
    Off.P.Z=14;
    Away.V.X=1650;
    Heavy.Spin.Y=-160;
    if (!R.Apply(Clean) || !R.Apply(Edge) || !R.Apply(Heavy) || R.Apply(Off) || R.Apply(Away)) return false;
    return !Clean.Bounces && Clean.V.X>Edge.V.X && Edge.V.X>0 && Clean.Spin.Y>0 &&
        Clean.V.Z!=Heavy.V.Z && Clean.Spin.Y!=Heavy.Spin.Y && Off.V==Feed.V;
}

Practice TestSwing(Practice G,Stroke Type,int ReleaseFrames)
{
    const int Key=int(Type);
    for (int Frame=0; Frame<960 && G.State==Phase::Incoming; ++Frame)
    {
        ShotInput Command{{0,Frame>2 ? .6 : 0.,0},Frame==2 ? Key : -1,G.HitFrame-G.Frame>ReleaseFrames ? 1<<Key : 0};
        Command.Apply(G);
        if (G.Tick(Command.Stick)==Event::Miss) break;
    }
    return G;
}
}

bool CheckAssists()
{
    const bool Contact=CheckStrings(), Profiles=CheckProfiles();
    bool Controls=true;
    int Blocks=0;
    for (double Lane : {-81.,99.})
    for (auto Type : {Stroke::Flat,Stroke::Topspin,Stroke::Slice,Stroke::Lob})
    {
        Practice Feed;
        Feed.Assist=true;
        Feed.Settings.Help=ShotAssists::Profile(0);
        Feed.Receive({.Width=Lane,.From=Lane});
        const Practice Held=TestSwing(Feed,Type,0), Manual=TestSwing(Feed,Type,37);
        ShotReview Review;
        Review.Measure(Held);
        Blocks+=Review.Outcome==TEXT("In");
        Controls&=Held.Controlled && Held.State==Phase::Outgoing && !Manual.Controlled && Manual.Pace>Held.Pace &&
            Manual.State==Phase::Outgoing && Review.Flight.Num()>10 && Review.Plan.Num()>10;
        Feed.Settings.Help=ShotAssists::Profile(2);
        const Practice Strict=TestSwing(Feed,Type,0);
        Controls&=Strict.State!=Phase::Outgoing && !Strict.Holding && Strict.MissReason==TEXT("Release to swing");
        const Practice Late=TestSwing(Feed,Type,18);
        Feed.Settings.Help.Shots[int(Type)].Timing=70;
        const Practice Assisted=TestSwing(Feed,Type,18);
        UE_LOG(LogTemp,Log,TEXT("Test assists %d %d held %.1f attack %.1f strict %s residual %.1f -> %.1f"),
            int(Lane),int(Type),Held.Pace,Manual.Pace,*Strict.MissReason,Late.Racket.Residual*1000,Assisted.Racket.Residual*1000);
        Controls&=Late.Racket.Residual>Assisted.Racket.Residual && Assisted.B.V!=Late.B.V &&
            Assisted.GreenTime()>Late.GreenTime() && Late.Contact==Assisted.Contact;
    }
    Practice Wide;
    Wide.Assist=true;
    Wide.Receive({.Width=189,.From=189});
    const Practice Helped=TestSwing(Wide,Stroke::Flat,37);
    Wide.Settings.Help.Shots[int(Stroke::Flat)].Steps=0;
    const Practice Alone=TestSwing(Wide,Stroke::Flat,37);
    const bool Feet=Helped.AssistDistance>60 && Alone.AssistDistance==0 && Alone.State==Phase::Result;
    UE_LOG(LogTemp,Display,TEXT("Assists: presets %d strings %d controls %d footwork %d held returns in %d/8"),Profiles,Contact,Controls,Feet,Blocks);
    return Profiles && Contact && Controls && Feet && Blocks==8;
}
}

bool ABaselineGameMode::PracticeCheck()
{
    using namespace Tennis;
    auto Exit=[&](bool Passed)
    {
        UE_LOG(LogTemp,Display,TEXT("Practice playback: %s at stage %d, frame %d"),Passed ? TEXT("passed") : TEXT("failed"),CheckStage,CheckFrame);
        FPlatformMisc::RequestExit(false);
        return false;
    };
    auto Screen=[&](const TCHAR* Name)
    {
        if (bFilm) FScreenshotRequest::RequestScreenshot(FPaths::ConvertRelativePathToFull(
            FPaths::ProjectSavedDir()/TEXT("Practice")/Name),false,false);
    };
    if (++CheckFrame>1200) return Exit(false);
    if (CheckFrame==1)
    {
        Match.Start(Game);
        Game.Receive({.Width=99,.From=99});
        BeginTake();
    }
    if (CheckFrame==25)
    {
        bFrozen=true;
        Page=3;
        Selection=1;
        Screen(TEXT("Assists.png"));
        return false;
    }
    if (CheckFrame==28) Resume();
    if (CheckStage==0)
    {
        const bool Load=Game.Frame>=15 && !Game.Holding && !Game.Committed;
        Input.Pressed=Load ? int(Stroke::Topspin) : -1;
        Input.Held=Game.ReleaseIn>-.070 ? 1<<int(Stroke::Topspin) : 0;
        if (LastTake.Available())
        {
            if (!Result.Hit || LastTake.Inputs.IsEmpty()) return Exit(false);
            Retry(true);
            ++CheckStage;
        }
    }
    else if (bReview)
    {
        if (CheckStage==1)
        {
            if (Result.Flight!=LastTake.Result.Flight || Result.Spin!=LastTake.Result.Spin ||
                !Recorded[0].Grip.Face.IsNormalized()) return Exit(false);
            Screen(TEXT("Original.png"));
            ++CheckStage;
        }
        else if (CheckStage==2)
        {
            Game.Settings.Help.Shots[int(Stroke::Topspin)].Timing=0;
            Retry(true);
            ++CheckStage;
        }
        else if (CheckStage==3)
        {
            if (!Result.Hit || Result.Flight==LastTake.Result.Flight || Result.Contact!=LastTake.Result.Contact ||
                Result.Residual<=LastTake.Result.Residual) return Exit(false);
            Screen(TEXT("Review.png"));
            ++CheckStage;
        }
        else if (CheckStage==4)
        {
            Retry(false);
            ++CheckStage;
        }
        else if (CheckStage==5)
        {
            if (!Result.Hit || !Game.Controlled || Result.Pace>=LiveResult.Pace) return Exit(false);
            LeaveTrial();
            return Exit(!bTrial && Game.B.P==Live.Player.B.P && Game.B.V==Live.Player.B.V &&
                Recorded[0].Grip.Racket==Live.Clips[0]->Grip.Racket && Match.Score()==Live.Rally.Score() &&
                Match.Random.GetCurrentSeed()==Live.Rally.Random.GetCurrentSeed());
        }
        return false;
    }
    else if (CheckStage==5)
    {
        Input.Pressed=Game.Frame==0 ? int(Stroke::Slice) : -1;
        Input.Held=1<<int(Stroke::Slice);
    }
    return true;
}
