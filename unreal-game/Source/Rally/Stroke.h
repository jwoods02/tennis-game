#pragma once

#include "Components/ActorComponent.h"
#include "Stroke.generated.h"

class ACourtBall;
class UAnimMontage;
class UAnimSequence;

// Times a swing clip so its contact frame meets the incoming ball, and sends the ball back when the racket gets there.
// The pose is always the clip's. This only chooses the clip, its rate and start, and where Epic's motion warping puts the root.
UCLASS()
class UStrokeComponent : public UActorComponent
{
    GENERATED_BODY()

public:
    UStrokeComponent();
    virtual void BeginPlay() override;
    virtual void TickComponent(float DeltaTime, ELevelTick Type, FActorComponentTickFunction* Function) override;
    // Swing at the ball now in flight. The clip starts once its lead-in fits the ball's arrival.
    void Swing() { bWanted = true; }

private:
    struct FPlan
    {
        int32 Side = 0;
        double Time = 0;
        FVector Point = FVector::ZeroVector;
    };

    UPROPERTY()
    TObjectPtr<UAnimSequence> Clips[2];

    UPROPERTY()
    TObjectPtr<UAnimMontage> Playing;

    UPROPERTY()
    TObjectPtr<ACourtBall> Ball;

    enum EStep { Ready, Split, Left, Right, StepCount };

    UPROPERTY()
    TArray<TObjectPtr<UAnimSequence>> Steps;

    UPROPERTY()
    TObjectPtr<UAnimMontage> Footwork;

    EStep Step = Ready;
    void MoveFeet(bool bRecovering);

    // Seconds into each clip of its Contact sync marker.
    double Contact[2] = {};
    FPlan Plan;
    double Clock = 0, ContactAt = 0;
    bool bWanted = false, bResolved = false;

    FVector Head(int32 Side, double Time, FTransform& Root) const;
    // Where the racket head ends up at contact and how far the root travels on the way, from an actor starting the clip at From.
    void Reach(int32 Side, double From, FVector& Strings, FVector& Travel) const;
    double LeadIn(int32 Side) const;
    bool Find(FPlan& Found) const;
    void Begin(double DeltaTime);
    void Resolve();
};
