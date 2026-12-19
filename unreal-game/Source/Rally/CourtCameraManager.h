#pragma once

#include "Camera/PlayerCameraManager.h"
#include "CourtCameraManager.generated.h"

// Owns the view outright so a character's own camera can never take it.
UCLASS()
class ACourtCameraManager : public APlayerCameraManager
{
    GENERATED_BODY()

public:
    bool bClose = false;

protected:
    virtual void UpdateViewTarget(FTViewTarget& OutVT, float DeltaTime) override;

private:
    double Lateral = 0, LateralSpeed = 0, Back = 0;
    bool bFollowing = false;
};
