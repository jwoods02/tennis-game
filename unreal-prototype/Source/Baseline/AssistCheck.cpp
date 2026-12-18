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
    Ball Clean=Feed, Edge=Feed, Throat=Feed, Twist=Feed, Heavy=Feed, Off=Feed, Away=Feed;
    Edge.P.Y=11;
    Throat.P.Y=-11;
    Twist.P.Z=11;
    Off.P.Z=14;
    Away.V.X=1650;
    Heavy.Spin.Y=-160;
    if (!R.Apply(Clean) || !R.Apply(Edge) || !R.Apply(Heavy) || R.Apply(Off) || R.Apply(Away)) return false;
    if (!R.Apply(Throat) || !R.Apply(Twist)) return false;
    return !Clean.Bounces && Throat.V.X>Clean.V.X && Clean.V.X>Edge.V.X && Edge.V.X>Twist.V.X && Twist.V.X>0 && Clean.Spin.Y>0 &&
        Clean.V.Z!=Heavy.V.Z && Clean.Spin.Y!=Heavy.Spin.Y && Off.V==Feed.V;
}

ShotReview PlayDrive(Practice G,double Charge,double Error)
{
    G.Charge=Charge;
    G.Error=Error;
    ShotReview Review;
    if (G.Strike()==Event::Hit) Review.Measure(G);
    return Review;
}

bool CheckStretchedReturns()
{
    int Attempts=0, RallyBalls=0, Short=0;
    double MinPace=200, MaxPace=0;
    for (int Wing : {-1,1})
    for (auto Type : {Stroke::Flat,Stroke::Topspin})
    for (double Incoming : {1200.,1400.,1650.})
    for (double Error : {-.10,-.05,0.,.05,.10})
    for (double Height : {46.,90.,128.})
    for (double Gap : {26.,44.})
    for (double Charge : {.10,.25})
    {
        Practice G;
        G.Assist=true;
        G.Settings.Help=ShotAssists::Profile(2);
        G.Side=Wing;
        G.Return=Type;
        G.Balance=.55;
        G.Player={-1250,160.*Wing,0};
        G.Velocity={0,320.*Wing,0};
        G.Aim={0,-1.*Wing,0};
        G.B.Bounces=1;
        G.B.P=G.Player+FVector(50,Wing*((Wing>0 ? 99. : 81.)+Gap),Height);
        G.B.V={-Incoming,190.*Wing,110};
        G.B.Spin={-40.*Wing,-275,0};
        const auto R=PlayDrive(G,Charge,Error);
        ++Attempts;
        if (R.Outcome!=TEXT("In")) continue;
        RallyBalls+=R.Landing.X>640 && FMath::Abs(R.Landing.Y)<210;
        Short+=R.Landing.X<350;
        MinPace=FMath::Min(MinPace,R.Pace);
        MaxPace=FMath::Max(MaxPace,R.Pace);
    }
    UE_LOG(LogTemp,Display,TEXT("Stretch blocks: %d/%d deep middle, %d short, pace %.0f to %.0f km/h"),
        RallyBalls,Attempts,Short,MinPace,MaxPace);
    return RallyBalls>.66*Attempts && Short<.05*Attempts && MaxPace-MinPace>8.;
}

bool CheckBlocks()
{
    Practice Feed;
    Feed.Assist=true;
    Feed.Settings.Help=ShotAssists::Profile(2);
    Feed.B.Bounces=1;
    Feed.Side=-1;
    Feed.Player={-1237,-178,0};
    Feed.Velocity={-29,-302,0};
    Feed.Balance=.473;
    Feed.Aim={-.25,.97,0};
    Feed.B.P={-1189,-276,45};
    Feed.B.V={-1630,-300,131};
    Feed.B.Spin={57,-262,2};
    const auto Running=PlayDrive(Feed,.35,-.041);
    UE_LOG(LogTemp,Display,TEXT("Running block: %.0f km/h depth %.0f width %.0f cm"),Running.Pace,Running.Landing.X,Running.Landing.Y);
    bool Valid=Running.Outcome==TEXT("In") && Running.Landing.X>750 && FMath::Abs(Running.Landing.Y)<210;

    Feed.Velocity={};
    Feed.Balance=1;
    Feed.Aim={0,1,0};
    Feed.B.P={-1200,-200,95};
    Feed.B.Spin={0,-270,0};
    for (auto Type : {Stroke::Topspin,Stroke::Flat})
    {
        Feed.Return=Type;
        Feed.Player={-1250,-119,0};
        Feed.B.V={-1000,0,0};
        const auto Slow=PlayDrive(Feed,.20,-.065);
        Feed.B.V.X=-1600;
        const auto Fast=PlayDrive(Feed,.20,-.065), Timed=PlayDrive(Feed,.20,0), Late=PlayDrive(Feed,.20,.065);
        Feed.Player.Y-=46;
        const auto Jammed=PlayDrive(Feed,.20,.065);
        UE_LOG(LogTemp,Display,TEXT("Block %s: pace %.0f to %.0f km/h, depth %.0f cm, width %.0f timed %.0f cm, late %s crowded %s %.0f cm"),
            Type==Stroke::Topspin ? TEXT("topspin") : TEXT("flat"),Slow.Pace,Fast.Pace,Fast.Landing.X,
            Fast.Landing.Y,Timed.Landing.Y,*Late.Outcome,*Jammed.Outcome,Jammed.Landing.X);
        Valid&=Slow.Hit && Fast.Outcome==TEXT("In") && Fast.Pace>Slow.Pace+10 && Fast.Landing.X>780 &&
            FMath::Abs(Fast.Landing.Y)<180 && Timed.Outcome==TEXT("In") && Timed.Landing.Y>300 &&
            Late.Outcome==TEXT("In") && Jammed.Outcome==TEXT("Long");
    }
    return Valid;
}

bool CheckSingleTap()
{
    for (double Lane : {-81.,99.})
    {
        Practice G;
        G.Assist=true;
        G.Settings.Help=ShotAssists::Profile(2);
        G.Receive({.Depth=895,.Width=Lane,.Pace=3120,.Spin=230,.From=Lane});
        while (G.Frame<G.HitFrame-30 && G.State==Phase::Incoming) G.Tick({});
        ShotInput{{},int(Stroke::Topspin),0}.Apply(G);
        while (G.Frame<G.HitFrame && G.State==Phase::Incoming) G.Tick({});
        ShotReview Tap;
        Tap.Measure(G);
        UE_LOG(LogTemp,Display,TEXT("Single tap wing %d: in %.0f out %.0f km/h depth %.0f width %.0f cm"),
            G.Side,G.Racket.IncomingPace,Tap.Pace,Tap.Landing.X,Tap.Landing.Y);
        if (Tap.Outcome!=TEXT("In") || Tap.Charge!=0 || Tap.Landing.X<750 || FMath::Abs(Tap.Landing.Y)>140) return false;
    }
    return true;
}

bool CheckRushedDrives()
{
    Practice Feed;
    Feed.Assist=true;
    Feed.Settings.Help=ShotAssists::Profile(2);
    Feed.Player={-1246,352,0};
    Feed.Balance=.95;
    Feed.Aim={0,-1,0};
    Feed.B.P={-1196,451,83};
    Feed.B.V={-1036,310,-49};
    Feed.B.Spin={-92,-293,-6};
    Feed.B.Bounces=1;
    const auto Rushed=PlayDrive(Feed,.295,-.0825), Timed=PlayDrive(Feed,.295,0), Prepared=PlayDrive(Feed,.80,-.0825);
    Feed.Settings.Help.Shots[int(Stroke::Topspin)].Technique=40;
    const auto Assisted=PlayDrive(Feed,.295,-.0825);

    Feed.Side=-1;
    Feed.Return=Stroke::Flat;
    Feed.Player={-1251,3,0};
    Feed.Balance=.98;
    Feed.Aim={-.06,.95,0};
    Feed.B.P={-1201,-78,99};
    Feed.B.V={-898,39,-135};
    Feed.B.Spin={-12,-281,0};
    const auto Flat=PlayDrive(Feed,.19,-.174), FlatTimed=PlayDrive(Feed,.19,0);
    UE_LOG(LogTemp,Display,TEXT("Drive clearance cm: topspin rushed %.0f timed %.0f prepared %.0f assisted %.0f, flat rushed %.0f timed %.0f"),
        Rushed.Net,Timed.Net,Prepared.Net,Assisted.Net,Flat.Net,FlatTimed.Net);
    return Rushed.Outcome==TEXT("Net") && Timed.Outcome==TEXT("In") && Timed.Landing.X<640 &&
        Prepared.Net>0 && Assisted.Net>0 && Flat.Outcome==TEXT("Net") && FlatTimed.Outcome==TEXT("In");
}

Practice TestSwing(Practice G,Stroke Type,int ReleaseFrames)
{
    const int Key=int(Type);
    for (int Frame=0; Frame<960 && G.State==Phase::Incoming; ++Frame)
    {
        const bool Hold=ReleaseFrames==0 || G.HitFrame-G.Frame>ReleaseFrames;
        ShotInput Command{{0,Frame>2 ? .6 : 0.,0},Frame==2 ? Key : -1,Hold ? 1<<Key : 0};
        Command.Apply(G);
        if (G.Tick(Command.Stick)==Event::Miss) break;
    }
    return G;
}

bool CheckContactWindow()
{
    Practice Feed;
    Feed.Assist=true;
    Feed.Settings.Help=ShotAssists::Profile(2);
    Feed.Receive({.Width=99,.From=99});
    const Practice Late=TestSwing(Feed,Stroke::Topspin,-4);
    const Practice Miss=TestSwing(Feed,Stroke::Topspin,-30);
    const bool Window=Late.State==Phase::Outgoing && Late.Error>Windup && !Late.InGreen() &&
        Late.Frame==Late.HitFrame && Late.Contact==Feed.Path[Late.Frame] &&
        !Late.OutsideStrikeZone(Late.Contact-Late.Player) && Miss.State!=Phase::Outgoing && !Miss.Holding;
    Practice Deep=Feed;
    Deep.Player.X=Deep.Setup.X-150.;
    Deep.Player.Y=Deep.Setup.Y-10.;
    Deep.Velocity={0,360,0};
    const FVector Start=Deep.Player;
    const bool StepIn=Deep.Press(Stroke::Flat,{0,-1,0}) && Deep.Player==Start && !Deep.OutsideStrikeZone(Deep.ProjectReach());

    const auto WingAtLoad=[](double Width,double Travel,int Preference)
    {
        Practice G;
        G.Assist=true;
        G.Settings.Help=ShotAssists::Profile(2);
        G.Settings.Help.Forehand=Preference;
        G.Receive({.Width=Width,.From=Width});
        G.Side=-1;
        G.Setup.Y=G.Contact.Y+81;
        G.Velocity.Y=Travel;
        G.Press(Stroke::Topspin,{0,1,0});
        return G.Side;
    };
    const bool Wings=WingAtLoad(25,-170,50)==1 && WingAtLoad(-180,-170,50)==-1 &&
        WingAtLoad(-260,0,100)==-1;
    UE_LOG(LogTemp,Display,TEXT("Contact: late release %d forward approach %d wing choice %d"),Window,StepIn,Wings);
    return Window && StepIn && Wings;
}
}

bool CheckAssists()
{
    const bool Stretch=CheckStretchedReturns(), Window=CheckContactWindow();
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
    return Profiles && Contact && Controls && Feet && Blocks==8 && CheckRushedDrives() && CheckBlocks() && CheckSingleTap() &&
        Stretch && Window;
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
        if (!bFilm) return;
        const auto Folder=FPaths::ProjectSavedDir()/(Game.Settings.Athletes ? TEXT("Athlete/Inputs") : TEXT("Practice"));
        IFileManager::Get().MakeDirectory(*Folder,true);
        FScreenshotRequest::RequestScreenshot(FPaths::ConvertRelativePathToFull(Folder/Name),false,false);
    };
    if (++CheckFrame>1200) return Exit(false);
    if (CheckFrame==1)
    {
        Match.Start(Game);
        if (!Game.Settings.Athletes)
        {
            Game.Receive({.Width=99,.From=99});
            BeginTake();
        }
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
    if (Game.Settings.Athletes && bFilm)
    {
        if (CheckFrame==37) Screen(TEXT("Load.png"));
        if (CheckFrame==84) Screen(TEXT("Release.png"));
        if (CheckFrame==109) Screen(TEXT("Swing.png"));
        if (CheckFrame==128) Screen(TEXT("Replay.png"));
    }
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
