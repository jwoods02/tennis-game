#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/HUD.h"
#include "DriveMotion.h"
#include "CourtLibrary.h"
#include "OpticalMotion.h"
#include "BaselineGameMode.generated.h"

namespace Tennis { struct Pose; }

struct FMotionFrame
{
    double Weight=0;
    FVector Joints[13];
    bool Valid=false;
};

struct FStrokeHistory
{
    FVector LastFace{}, LastAxis{};
    FQuat LastWrist[2]{};
    FQuat ArmRotation[2][2]{};
    FVector ArmLine[2]{}, ArmPole[2]{};
    double PoseTime=0;
    double LastPelvisHeight=0;
    bool Valid=false;
    int Clip=0;
};

UCLASS()
class ABaselineGameMode : public AGameModeBase
{
    GENERATED_BODY()
public:
    ABaselineGameMode();
    virtual void BeginPlay() override;
    virtual void Tick(float DeltaSeconds) override;
    Tennis::Practice Game;
    Tennis::Rally Match;
    bool bRally=false;
    bool IsFootworkStudy() const { return !StudyFolder.IsEmpty() || !DriveFolder.IsEmpty(); }
    double MarkUntil=-1;
    bool bDrill = false;
    bool bFrozen = false;
    bool bGuides = false;
    int Selection = 0;
    double Accumulator = 0;
private:
    UPROPERTY() TObjectPtr<class UProceduralMeshComponent> AthleteMesh;
    UPROPERTY() TObjectPtr<class USkeletalMeshComponent> Rig;
    UPROPERTY() TObjectPtr<class USkeletalMeshComponent> FarRig;
    UPROPERTY() TObjectPtr<class UProceduralMeshComponent> FarMesh;
    bool bDemo=false;
    bool bContinuous=false;
    Tennis::DriveMotion Motion[2];
    Tennis::CourtLibrary Footage;
    Tennis::StrokeLibrary Strokes;
    Tennis::OpticalMotion Performance[2];
    bool bLiveMotion=false;
    bool bAllowStep=true, bPreviousMotion=false;
    bool bLibrary=false;
    bool bHuman=false;
    TUniquePtr<FArchive> PoseStream;
    FString DriveFolder;
    FString FilmFolder;
    double ReviewSeconds=18;
    int DriveFrame=0;
    FVector ReviewInput();
    void ReviewDrive();
    FString StudyFolder;
    bool bCourtLevel=false;
    bool bGripCamera=false;
    TArray<FString> StudyTrack;
    void StudyPose(Tennis::Pose& Body);
    FString PlaytestFile;
    int LoggedFeed=0;
    double NextSample=0;
    void Record(const TCHAR* Kind,bool Far,FVector Stick);
    Tennis::Event PlayStep(FVector Stick);
    TArray<FMotionFrame> Tracks[4];
    FStrokeHistory History[2];
    void DrawRallyPlayer(bool Far);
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
    void InitRig();
    void DrawAthlete(const Tennis::Pose& Body,bool Far=false);
    void SetHuman(bool Show);
    void DressPlayer(const Tennis::Pose& P,bool Far,TConstArrayView<FTransform> Bones,FVector Hip,FQuat Upper);
    UPROPERTY() TObjectPtr<class UAudioComponent> ImpactSound;
    UPROPERTY() TObjectPtr<class ACameraActor> CourtCamera;
    double SoundUntil = 0;
    double CameraY = 0, CameraSpeed = 0;
    bool bCameraSet = false;
    bool LoadTrack(int Stroke,TArray<FMotionFrame>& Frames) const;
    bool bCheck = false;
    bool bFixedFrames = false;
    int StepsPerFrame[9]{};
    int ReviewFrame=-1;
    bool bHybrid=false;
    TArray<FMotionFrame> MotionFrames;
    void ApplyMotion(Tennis::Pose& Body,int Frame,bool Far=false,double Blend=1);
    void CaptureTechnique();
    int CheckStage = 0;
    TArray<double> SimulationMs, PoseMs, FrameMs;
    void PlayImpact(Tennis::Event Event);
    void CheckFrame();
};

UCLASS()
class AControllerCheckHUD : public AHUD
{
    GENERATED_BODY()
public:
    virtual void DrawHUD() override;
private:
    void DrawPractice(const ABaselineGameMode& Mode);
    void DrawBall(FVector Position);
    UPROPERTY() TObjectPtr<class UTexture2D> Felt;
    UPROPERTY() TObjectPtr<class UTexture2D> BallShadow;
    bool bSawStick = false;
    int32 Releases = 0;
};
