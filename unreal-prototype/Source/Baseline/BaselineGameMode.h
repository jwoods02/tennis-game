#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/HUD.h"
#include "DriveMotion.h"
#include "CourtLibrary.h"
#include "OpticalMotion.h"
#include "ContinuousCapture.h"
#include "RecordedRally.h"
#include "BaselineGameMode.generated.h"

namespace Tennis { struct Pose; }

struct FStrokeHistory
{
    FQuat LastWrist[2]{};
    FQuat ArmRotation[2][2]{};
    FVector ArmLine[2]{}, ArmPole[2]{};
    double PoseTime=0;
    bool Valid=false;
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
    Tennis::Practice Game;
    Tennis::Rally Match;
    TOptional<Tennis::ContinuousCapture> Capture;
    bool bRecorded=false;
    bool bDrills=false;
    const TCHAR* DrillName() const;
    double MarkUntil=-1;
    bool bCourt = false;
    bool bFrozen = false;
    bool bGuides = false;
    int Selection = 0;
    double Accumulator = 0;
private:
    UPROPERTY() TObjectPtr<class UProceduralMeshComponent> BallMesh;
    FQuat BallTurn=FQuat::Identity;
    void DisplayBall(FVector Position);
    UPROPERTY() TObjectPtr<class UProceduralMeshComponent> AthleteMesh;
    UPROPERTY() TObjectPtr<class USkeletalMeshComponent> Rig;
    UPROPERTY() TObjectPtr<class USkeletalMeshComponent> FarRig;
    UPROPERTY() TObjectPtr<class UProceduralMeshComponent> FarMesh;
    bool bDemo=false;
    bool bContinuous=false;
    Tennis::RecordedRally::Library Recordings;
    Tennis::RecordedRally Recorded[2]{Tennis::RecordedRally(Recordings),Tennis::RecordedRally(Recordings)};
    void AdvanceRecordings();
    Tennis::DriveMotion Motion[2];
    Tennis::CourtLibrary Footage;
    Tennis::StrokeLibrary Strokes;
    Tennis::OpticalMotion Performance[2];
    TUniquePtr<FArchive> PoseStream;
    FString FilmFolder;
    bool bFilm=false;
    double ReviewSeconds=18;
    int DrillFrame=0;
    FVector DrillInput();
    void AdvanceDrill();
    bool bCourtLevel=false;
    bool PreparePlayers();
    void StartRally(const TCHAR* Flags);
    void AdvanceSimulation(FVector Stick);
    void FollowPlayer(double Elapsed);
    void ReviewRally(int Steps,double DeltaSeconds);
    void Film(int Frame) const;
    FString PlaytestFile;
    int LoggedFeed=0;
    double NextSample=0;
    void Record(const TCHAR* Kind,bool Far,FVector Stick);
    Tennis::Event PlayStep(FVector Stick);
    FStrokeHistory History[2];
    TArray<FTransform> BindPose;
    struct FLimbBones
    {
        int Thigh,Calf,Foot,Clavicle,Upper,Lower,Hand,Thumb,ThumbMiddle,ThumbTip;
        int Fingers[4][3];
    };
    FLimbBones Limbs[2];
    int PelvisBone,SpineBones[3],HeadBones[2];
    TArray<FTransform> ExpectedPose[2];
    int Evaluations[2]{};
    USkeletalMeshComponent* CreateAthlete(class USkeletalMesh* Mesh,bool Far);
    bool InitRig();
    void DrawAthlete(const Tennis::Pose& Body,bool Far);
    void DressPlayer(const Tennis::Pose& P,bool Far,TConstArrayView<FTransform> Bones,FVector Hip,FQuat Upper);
    UPROPERTY() TObjectPtr<class UAudioComponent> ImpactSound;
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
    UPROPERTY() TObjectPtr<class UTexture2D> BallShadow;
};
