#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"

// Centimetres. The net is at X = 0 and the near player defends negative X.
namespace Court
{
constexpr double Baseline = 1188.5;
constexpr double Sideline = 411.5;
constexpr double BackFence = 1900;
constexpr double SideFence = 1000;
constexpr double BackLimit = BackFence - 125;
const FVector Ready(-1250, 0, 100);

// X is towards the net and Y towards the right sideline, from the left stick or WASD.
inline FVector2D Stick(const APlayerController& Player)
{
    float Right = 0, Forward = 0;
    Player.GetInputAnalogStickState(EControllerAnalogStick::CAS_LeftStick, Right, Forward);
    Forward += Player.IsInputKeyDown(EKeys::W) - Player.IsInputKeyDown(EKeys::S);
    Right += Player.IsInputKeyDown(EKeys::D) - Player.IsInputKeyDown(EKeys::A);
    const FVector2D Input(Forward, Right);
    return Input.SizeSquared() > 1. ? Input.GetSafeNormal() : Input;
}
}
