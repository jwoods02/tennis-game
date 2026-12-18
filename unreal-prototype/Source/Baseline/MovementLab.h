#pragma once

#include "CourtAnimInstance.h"
#include "MovementLab.generated.h"

class ACameraActor;
class UProceduralMeshComponent;
class UPoseSearchDatabase;

USTRUCT()
struct FMovementLab
{
    GENERATED_BODY()

    bool Start(AActor& Owner,UMaterialInterface* Kit);
    void Update(APlayerController& Controller,ACameraActor& Camera,double Delta);
    FString Status() const;
    bool ShowControls=true;

private:
    UPROPERTY() TObjectPtr<USkeletalMeshComponent> Player;
    UPROPERTY() TObjectPtr<UProceduralMeshComponent> Racket;
    UPROPERTY() TObjectPtr<UAnimSequence> Sequence;
    UPROPERTY() TObjectPtr<UPoseSearchDatabase> Database;
    FCourtPassage Current, Previous;
    Tennis::Practice Body;
    FCourtFootwork Feet;
    FVector Stick{};
    double Remainder=0;
    bool Close=false, Moving=false;
    double Age=0, SearchIn=0, Blend=1, Mark=-10;
    int Changes=0, CheckFrame=-1;
    FVector LastToe[2]{}, Brace{}, LastHip{};
    double LastYaw=0, TurnStart=0, GripError=0, Slip=0, PlantSlip=0;
    double HipStep=0, YawStep=0, Lift[2]{};
    int Unsupported=0;
    bool TraceSteps=false;
    bool CheckValid=true;
    void Select();
    void Reset();
    void Check();
};
