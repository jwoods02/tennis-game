#pragma once

#include "Ball.h"
#include "GameFramework/Actor.h"
#include "CourtBall.generated.h"

class UStaticMeshComponent;

// The live ball: flies it at a fixed step, shows it, and feeds the next one from the machine once it is dead.
UCLASS()
class ACourtBall : public AActor
{
    GENERATED_BODY()

public:
    ACourtBall();
    virtual void BeginPlay() override;
    virtual void Tick(float DeltaSeconds) override;

    const Tennis::Ball& Live() const { return Flight; }
    bool InPlay() const { return bInPlay; }
    bool FeedingSoon(double Seconds) const;
    int32 Bounces() const { return Flight.Bounces; }
    void Play(const Tennis::Ball& Shot);

private:
    UPROPERTY()
    TObjectPtr<UStaticMeshComponent> Sphere;

    Tennis::Ball Flight;
    double Clock = 0, Waiting = 0;
    int64 Steps = 0;
    int32 Next = 0;
    bool bInPlay = false, bFeeding = true, bForehandDrill = false;

    void Advance();
    void Feed();
    void Show();
};
