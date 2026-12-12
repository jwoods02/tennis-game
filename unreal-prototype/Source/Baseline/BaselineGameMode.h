#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/HUD.h"
#include "BaselineGameMode.generated.h"

UCLASS()
class ABaselineGameMode : public AGameModeBase
{
    GENERATED_BODY()
public:
    ABaselineGameMode();
};

UCLASS()
class AControllerCheckHUD : public AHUD
{
    GENERATED_BODY()
public:
    virtual void DrawHUD() override;
private:
    bool bSawStick = false;
    int32 Releases = 0;
};
