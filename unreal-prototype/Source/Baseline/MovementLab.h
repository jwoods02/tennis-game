#pragma once

#include "RecordedRally.h"
#include "MovementLab.generated.h"

USTRUCT()
struct FMovementLab
{
    GENERATED_BODY()

    bool Start(AActor& Owner,UMaterialInterface* Kit,Tennis::RecordedRally::Library& Library);
    bool Warmup(FVector& Stick) const;
    void Draw(const Tennis::RecordedRally& Animation,const Tennis::Practice& Game);
    void Report(const Tennis::RecordedRally& Animation) const;
    bool Close=false;

private:
    UPROPERTY() TObjectPtr<USkeletalMeshComponent> Player;
    UPROPERTY() TObjectPtr<UProceduralMeshComponent> Racket;
    TArray<FTransform> Local;
    bool Checking=false;
    int Frames=0, Turns=0, Loaded=0;
    FVector LastBrace{};
    double Drift=0, HighestPlant=0, Narrowest=BIG_NUMBER;
    double BodyError=0, GripError=0, PathError=0;
};
