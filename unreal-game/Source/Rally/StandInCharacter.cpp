#include "StandInCharacter.h"
#include "Court.h"
#include "Animation/AnimInstance.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Misc/PackageName.h"

AStandInCharacter::AStandInCharacter()
{
    PrimaryActorTick.bCanEverTick = true;
    bUseControllerRotationYaw = false;
    auto* Movement = GetCharacterMovement();
    Movement->bOrientRotationToMovement = true;
    Movement->RotationRate = FRotator(0, 500, 0);
    Movement->MaxWalkSpeed = 500;
    Movement->MinAnalogWalkSpeed = 20;
    Movement->BrakingDecelerationWalking = 2000;
    GetMesh()->SetRelativeLocationAndRotation(
        FVector(0, 0, -GetCapsuleComponent()->GetUnscaledCapsuleHalfHeight()), FRotator(0, -90, 0));
}

void AStandInCharacter::BeginPlay()
{
    Super::BeginPlay();
    const TCHAR* Body = TEXT("/Game/Characters/Mannequins/Meshes/SKM_Manny_Simple");
    const TCHAR* Graph = TEXT("/Game/Characters/Mannequins/Anims/Unarmed/ABP_Unarmed.ABP_Unarmed_C");
    if (!FPackageName::DoesPackageExist(Body)) return;
    GetMesh()->SetSkeletalMeshAsset(LoadObject<USkeletalMesh>(nullptr, Body));
    if (UClass* Anim = LoadClass<UAnimInstance>(nullptr, Graph)) GetMesh()->SetAnimInstanceClass(Anim);
}

void AStandInCharacter::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    const auto* Player = Cast<APlayerController>(GetController());
    if (!Player) return;
    AddMovementInput(FVector(Court::Stick(*Player), 0));
}
