#pragma once

#include "GameFramework/PlayerController.h"
#include "CourtController.generated.h"

class ACourtBall;
class UInputAction;
class UInputMappingContext;
class UStrokeComponent;
class UAnimSingleNodeInstance;

// Faces the net, so a character that moves relative to its controller moves relative to the court.
UCLASS()
class ACourtController : public APlayerController
{
    GENERATED_BODY()

public:
    ACourtController();
    virtual void BeginPlay() override;
    virtual void PlayerTick(float DeltaTime) override;
    virtual void EndPlay(const EEndPlayReason::Type Reason) override;

private:
    struct FStickHold
    {
        double Until;
        float Forward, Right;
        TArray<FKey> Held;
    };

    UPROPERTY()
    TObjectPtr<UInputMappingContext> LaptopKeys;

    UPROPERTY()
    TObjectPtr<UInputAction> SwingKey;

    UPROPERTY()
    TObjectPtr<ACourtBall> Ball;

    UPROPERTY()
    TObjectPtr<UStrokeComponent> Strokes;

    TWeakObjectPtr<APawn> Holder;
    TWeakObjectPtr<UAnimSingleNodeInstance> Preview;
    TArray<FStickHold> Stick;
    TArray<FKey> Held;
    TArray<FString> Trace;
    FString Folder;
    double Clock = 0, Duration = 0;
    int32 Settle = 0, Frame = 0;
    bool bFilm = false, bTrace = false;

    void Swing();
    void Replay();
    void Record();
    void CheckPreview();
};
