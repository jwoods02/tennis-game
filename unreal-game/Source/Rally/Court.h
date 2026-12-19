#pragma once

#include "CoreMinimal.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInstanceDynamic.h"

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

// One of the engine's basic shapes in a flat colour, placed relative to Parent.
inline UStaticMeshComponent* Shape(USceneComponent& Parent, const TCHAR* Name, const FTransform& Placed, const FLinearColor& Color)
{
    auto* Mesh = NewObject<UStaticMeshComponent>(Parent.GetOwner());
    Mesh->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, *(FString(TEXT("/Engine/BasicShapes/")) + Name)));
    Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Mesh->SetupAttachment(&Parent);
    Mesh->SetRelativeTransform(Placed);
    Mesh->RegisterComponent();
    auto* Paint = UMaterialInstanceDynamic::Create(
        LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial")), Mesh);
    Paint->SetVectorParameterValue(TEXT("Color"), Color);
    Mesh->SetMaterial(0, Paint);
    return Mesh;
}
}
