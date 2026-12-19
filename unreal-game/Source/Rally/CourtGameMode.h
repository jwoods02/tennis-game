#pragma once

#include "GameFramework/GameModeBase.h"
#include "CourtGameMode.generated.h"

class ACourtBall;

UCLASS()
class ACourtGameMode : public AGameModeBase
{
    GENERATED_BODY()

public:
    UPROPERTY()
    TObjectPtr<ACourtBall> Ball;

    ACourtGameMode();
    virtual void InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage) override;
    virtual void RestartPlayer(AController* NewPlayer) override;
};
