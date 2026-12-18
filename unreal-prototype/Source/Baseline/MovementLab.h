#pragma once

#include "RecordedRally.h"
#include "MovementLab.generated.h"

class UTennisAnimInstance;

USTRUCT()
struct FMovementLab
{
    GENERATED_BODY()

    bool Start(AActor& Owner,UMaterialInterface* Kit,Tennis::RecordedRally::Library& Library,bool Opponent=false);
    bool Warmup(FVector& Stick) const;
    double SoleHeight(int Side) const;
    void Draw(Tennis::RecordedRally& Animation,const Tennis::Practice& Game,double Delta);
    void Report(const Tennis::RecordedRally& Animation) const;
    bool Close=false, Native=false;
    UTennisAnimInstance* GraphInstance() const;
    bool GraphPassed(const Tennis::RecordedRally& Animation) const;

private:
    UPROPERTY() TObjectPtr<USkeletalMeshComponent> Player;
    UPROPERTY() TObjectPtr<UProceduralMeshComponent> Racket;
    TArray<FTransform> Local;
    bool Checking=false, Far=false;
    int Ready=0, Chase=0, Recovery=0, Actions=0, History=0, Invalid=0, Contacts=0;
    double MaxStep=0;
    FVector PreviousHip{};
    int PreviousPoint=INDEX_NONE;
    bool IndexBaseline(Tennis::RecordedRally::Library& Library);
    bool SetupGraph(bool Athlete);
    void CheckGraph(const Tennis::RecordedRally& Animation,const Tennis::Practice& Game);
    int Frames=0, Turns=0, Loaded=0;
    FVector LastBrace{};
    double Drift=0, HighestPlant=0, Narrowest=BIG_NUMBER;
    double BodyError=0, GripError=0, PathError=0;
};
