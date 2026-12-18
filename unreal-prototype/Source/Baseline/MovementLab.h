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
    FVector Position{-1250,0,0}, Velocity{}, Stick{};
    bool Quick=false, Close=false, Moving=false;
    double Age=0, SearchIn=0, Blend=1, Mark=-10;
    int Changes=0, CheckFrame=-1;
    double StartDistance=0, TurnStart=0, Carry=0, MaxLift=0, GripError=0;
    bool CheckValid=true;
    void Select();
    void Reset();
    void Check();
};
