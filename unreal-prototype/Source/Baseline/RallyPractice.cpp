#include "BaselineGameMode.h"
#include "TennisAnimInstance.h"
#include "Components/AudioComponent.h"
#include "GameFramework/PlayerController.h"

void ABaselineGameMode::Snapshot(FPointSnapshot& State) const
{
    State.Player=Game;
    State.Rally=Match;
    State.BallTurn=BallTurn;
    State.CameraY=CameraY;
    State.CameraSpeed=CameraSpeed;
    State.CameraBack=CameraBack;
    for (int I=0;I<2;++I) State.Clips[I]=Recorded[I];
}

void ABaselineGameMode::Restore(const FPointSnapshot& State)
{
    const auto Options=Game.Settings;
    const int Level=Match.Level;
    Game=State.Player;
    Match=State.Rally;
    Game.Settings=Options;
    Match.Level=Level;
    BallTurn=State.BallTurn;
    BallTrail.Reset();
    CameraY=State.CameraY;
    CameraSpeed=State.CameraSpeed;
    CameraBack=State.CameraBack;
    for (int I=0;I<2;++I) Recorded[I]=State.Clips[I].GetValue();
    if (auto* Instance=Lab.GraphInstance()) Instance->InitializeAnimation();
    if (auto* Instance=OpponentLab.GraphInstance()) Instance->InitializeAnimation();
    Accumulator=SoundUntil=0;
    Clock={};
    ImpactSound->Stop();
    for (int I=0;I<Shoes.Num();++I)
    {
        Shoes[I]->Stop();
        Feet[I]={};
    }
    MarkUntil=-1;
    NextSample=Game.Time;
    LoggedFeed=Game.FeedNumber;
    Input={};
    QueuedShot={};
}

void ABaselineGameMode::BeginTake()
{
    if (bDemo || bTrial || Game.State!=Tennis::Phase::Incoming) return;
    Snapshot(CurrentTake.Start);
    CurrentTake.Inputs.Reset();
}

void ABaselineGameMode::Retry(bool Watch)
{
    if (bDemo || !CanRetry() || (Watch && LastTake.Inputs.IsEmpty())) return;
    if (!bTrial)
    {
        Snapshot(Live);
        LiveResult=Result;
        if (!LastTake.Available()) LastTake.Start=CurrentTake.Start;
        PriorResult=LastTake.Result;
    }
    else if (!Result.Outcome.IsEmpty()) PriorResult=Result;
    Restore(LastTake.Start);
    bTrial=true;
    bWatching=Watch;
    bReview=false;
    PlaybackIndex=0;
    Result={};
    TrialInputs.Reset();
    Resume();
    Record(Watch ? TEXT("replayInputs") : TEXT("retry"),false,{});
}

void ABaselineGameMode::LeaveTrial()
{
    if (!bTrial) return;
    Restore(Live);
    bTrial=bReview=bWatching=false;
    Result=LiveResult;
    Resume();
    Record(TEXT("returnToRally"),false,{});
}

void ABaselineGameMode::FinishTake(Tennis::Event E)
{
    using namespace Tennis;
    if (bDemo) return;
    const bool Returned=E==Event::Hit && Match.FarReceiving;
    const bool Missed=E==Event::Miss && !Match.FarReceiving;
    if (Returned || Missed)
    {
        Result.Measure(Game);
        if (!bTrial)
        {
            CurrentTake.Result=Result;
            LastTake=MoveTemp(CurrentTake);
            CurrentTake=FReturnTake{};
        }
        else if (!bWatching)
        {
            LastTake.Inputs=MoveTemp(TrialInputs);
            LastTake.Result=Result;
        }
    }
    if (!bTrial) return;
    if (Missed || Match.Restart>0 || (Match.FarReceiving && E==Event::Bounce))
    {
        bReview=true;
        Accumulator=0;
        if (Result.Outcome.IsEmpty())
        {
            Result.Feedback=Game.Feedback;
            Result.Outcome=TEXT("No return");
        }
    }
}

int ABaselineGameMode::MenuRows() const
{
    return Page==0 ? 8 : Page==1 ? Tennis::MovementRows : Page==6 ? 4 : Tennis::ShotRows;
}

Tennis::Stroke ABaselineGameMode::PageStroke() const
{
    using Tennis::Stroke;
    constexpr Stroke Types[]={Stroke::Flat,Stroke::Topspin,Stroke::Slice,Stroke::Lob};
    return Types[FMath::Clamp(Page-2,0,3)];
}

void ABaselineGameMode::Resume()
{
    if (bFrozen && !bDemo && !bPracticeCheck)
        Game.Settings.Help.Save(Game.Settings.Athletes ? Tennis::AthleteDefaults : 0);
    bFrozen=false;
    MenuNotice.Reset();
}

void ABaselineGameMode::MenuInput(APlayerController& PC)
{
    using namespace Tennis;
    auto Pressed=[&](FKey A,FKey B) { return PC.WasInputKeyJustPressed(A) || PC.WasInputKeyJustPressed(B); };
    const int Turn=int(Pressed(EKeys::Gamepad_RightShoulder,EKeys::E))-int(Pressed(EKeys::Gamepad_LeftShoulder,EKeys::Q));
    if (Turn)
    {
        Page=(Page+Turn+7)%7;
        Selection=0;
        MenuNotice.Reset();
    }
    const int Rows=MenuRows();
    const int Move=int(Pressed(EKeys::Gamepad_DPad_Down,EKeys::Down))-int(Pressed(EKeys::Gamepad_DPad_Up,EKeys::Up));
    if (Move)
    {
        Selection=(Selection+Move+Rows)%Rows;
        MenuNotice.Reset();
    }
    const int Delta=int(Pressed(EKeys::Gamepad_DPad_Right,EKeys::Right))-int(Pressed(EKeys::Gamepad_DPad_Left,EKeys::Left));
    const bool Confirm=Pressed(EKeys::Gamepad_FaceButton_Bottom,EKeys::Enter);
    if (!Delta && !Confirm) return;
    auto& Config=Game.Settings.Help;
    if (Page==6)
    {
        if (Selection==2) bSlow=!bSlow;
        else if (Confirm && Selection==3) LeaveTrial();
        else if (Confirm) Retry(Selection==1);
    }
    else if (Page==0)
    {
        const int Direction=Delta ? Delta : 1;
        if (Selection==0) Config=ShotAssists::Profile(Config.Preset==3 ? 0 : (Config.Preset+Direction+3)%3);
        else if (Selection==1) Match.Level=1-Match.Level;
        else if (Selection<=4) Game.Settings.Change(Setting(Selection-2),Direction);
        else if (Selection==5) Slot=3-Slot;
        else if (Confirm && Selection==6) MenuNotice=Config.Save(Slot) ? TEXT("Saved") : TEXT("Save failed");
        else if (Confirm) MenuNotice=Config.Load(Slot) ? TEXT("Loaded") : TEXT("No saved settings in this slot");
    }
    else
    {
        const auto A=Page==1 ? MovementOption(Config,Selection) : ShotOption(Config,PageStroke(),Selection);
        if (Delta || A.Max==1)
        {
            A.Change(Delta ? Delta : A.Value ? -1 : 1);
            Config.Preset=3;
        }
    }
}
