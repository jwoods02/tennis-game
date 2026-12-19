#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/HUD.h"
#include "ContinuousCapture.h"
#include "MovementStudy.h"
#include "MovementLab.h"
#include "RecordedRally.h"
#include "ShotReview.h"
#include "AthleteClock.h"
#include "BaselineGameMode.generated.h"

struct FFootstep
{
    bool Raised[2]{};
    int LastPoint=INDEX_NONE;
    double Until=0;
};

struct FPointSnapshot
{
    Tennis::Practice Player;
    Tennis::Rally Rally;
    TOptional<Tennis::RecordedRally> Clips[2];
    FQuat BallTurn=FQuat::Identity;
    double CameraY=0, CameraSpeed=0, CameraBack=0;
};

struct FReturnTake
{
    FPointSnapshot Start;
    TArray<Tennis::ShotInput> Inputs;
    Tennis::ShotReview Result;
    bool Available() const { return Start.Rally.Started; }
};

UCLASS()
class ABaselineGameMode : public AGameModeBase
{
    GENERATED_BODY()
public:
    ABaselineGameMode();
    virtual void BeginPlay() override;
    virtual void CalcCamera(float DeltaTime, FMinimalViewInfo& OutResult) override;
    virtual void Tick(float DeltaSeconds) override;
    Tennis::AthleteBank Athletes;
    Tennis::Practice Game;
    Tennis::Rally Match;
    TOptional<Tennis::ContinuousCapture> Capture;
    TOptional<Tennis::MovementStudy> Study;
    UPROPERTY() FMovementLab Lab;
    UPROPERTY() FMovementLab OpponentLab;
    bool bLab=false;
    bool bDrills=false;
    const TCHAR* DrillName() const;
    double MarkUntil=-1;
    bool bCourt = false;
    bool bFrozen = false;
    bool bGuides = false, bHideHUD=false;
    bool Demonstration() const { return bDemo; }
    int Selection=0, Page=0, Slot=1;
    bool bTrial=false, bWatching=false, bReview=false, bSlow=false;
    FString MenuNotice;
    Tennis::ShotReview Result, PriorResult;
    FReturnTake LastTake, CurrentTake;
    int MenuRows() const;
    Tennis::Stroke PageStroke() const;
    bool CanRetry() const { return LastTake.Available() || CurrentTake.Available(); }
    double Accumulator = 0;
    TArray<FVector,TInlineAllocator<6>> BallTrail;
private:
    UPROPERTY() TObjectPtr<class UProceduralMeshComponent> BallMesh;
    FQuat BallTurn=FQuat::Identity;
    void DisplayBall(FVector Position);
    UPROPERTY() TObjectPtr<class UProceduralMeshComponent> AthleteMesh;
    UPROPERTY() TObjectPtr<class UProceduralMeshComponent> FarMesh;
    FPointSnapshot Live;
    Tennis::ShotReview LiveResult;
    Tennis::ShotInput Input;
    Tennis::ShotBuffer QueuedShot;
    Tennis::AthleteClock Clock;
    TArray<Tennis::ShotInput> TrialInputs;
    int PlaybackIndex=0;
    void Snapshot(FPointSnapshot& State) const;
    void Restore(const FPointSnapshot& State);
    void BeginTake();
    void Retry(bool Watch);
    void LeaveTrial();
    void FinishTake(Tennis::Event E);
    void MenuInput(APlayerController& PC);
    void Resume();
    bool bPracticeCheck=false;
    int CheckFrame=0, CheckStage=0;
    bool PracticeCheck();
    bool bDemo=false;
    bool bContinuous=false;
    Tennis::RecordedRally::Library Recordings;
    Tennis::RecordedRally Recorded[2]{Tennis::RecordedRally(Recordings),Tennis::RecordedRally(Recordings)};
    void AdvanceRecordings();
    FString FilmFolder;
    bool bFilm=false;
    double ReviewSeconds=18;
    int DrillFrame=0;
    FVector DrillInput();
    void AdvanceDrill();
    bool bCourtLevel=false;
    bool PreparePlayers();
    void StartRally(const TCHAR* Flags);
    void PlayerStep(FVector Stick);
    void AdvanceSimulation(FVector Stick);
    void FollowPlayer(double Elapsed);
    void ReviewRally(int Steps,double DeltaSeconds);
    void Film(int Frame) const;
    FString PlaytestFile;
    int LoggedFeed=0;
    double NextSample=0;
    void Record(const TCHAR* Kind,bool Far,FVector Stick);
    Tennis::Event PlayStep(FVector Stick);
    int Evaluations[2]{};
    UPROPERTY() TObjectPtr<class UAudioComponent> ImpactSound;
    UPROPERTY() TArray<TObjectPtr<class UAudioComponent>> Shoes;
    FFootstep Feet[2];
    TArray<int16> Soundtrack;
    void PlaySamples(UAudioComponent& Channel,const TArray<int16>& Samples);
    void PlayTennisSound(Tennis::Event Event,double Power);
    void Footstep(bool Far,double Elapsed);
    void WriteCourtAudio();
    UPROPERTY() TObjectPtr<class ACameraActor> CourtCamera;
    double SoundUntil = 0;
    double CameraY = 0, CameraSpeed = 0;
    bool bCameraSet = false;
    double CameraBack=0;
    int FenceViewPoint=0;
    double FenceViewSide=0;
    bool bFixedFrames = false;
    int StepsPerFrame[9]{};
    TArray<double> FrameMs;
    void PlayImpact(Tennis::Event Event);
};

UCLASS()
class ABaselineHUD : public AHUD
{
    GENERATED_BODY()
public:
    virtual void DrawHUD() override;
private:
    void DrawShadow(FVector Position);
    void DrawTrail(const ABaselineGameMode& Mode,FVector Position,double Spin);
    void DrawSettings(const ABaselineGameMode& Mode);
    void DrawAthlete(const ABaselineGameMode& Mode);
    void DrawReview(const ABaselineGameMode& Mode);
    UPROPERTY() TObjectPtr<class UTexture2D> BallShadow;
    UPROPERTY() TObjectPtr<class UTexture2D> FeltGlow;
};
