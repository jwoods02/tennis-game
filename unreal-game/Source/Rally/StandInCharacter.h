#pragma once

#include "GameFramework/Character.h"
#include "StandInCharacter.generated.h"

// The engine template's mannequin, used until Epic's sample character is installed.
UCLASS()
class AStandInCharacter : public ACharacter
{
    GENERATED_BODY()

public:
    AStandInCharacter();
    virtual void BeginPlay() override;
    virtual void Tick(float DeltaSeconds) override;
};
