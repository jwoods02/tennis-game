#include "CourtCameraManager.h"
#include "Court.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"

void ACourtCameraManager::UpdateViewTarget(FTViewTarget& OutVT, float DeltaTime)
{
    const APlayerController* Player = GetOwningPlayerController();
    const APawn* Pawn = Player ? Player->GetPawn() : nullptr;
    if (!Pawn) return Super::UpdateViewTarget(OutVT, DeltaTime);

    FVector Feet = Pawn->GetActorLocation();
    Feet.Z = 0;
    FMinimalViewInfo& View = OutVT.POV;
    View.ProjectionMode = ECameraProjectionMode::Perspective;
    View.FOV = 60;
    View.bConstrainAspectRatio = true;
    View.AspectRatio = 16. / 9;
    View.PostProcessBlendWeight = 1;
    View.PostProcessSettings.bOverride_AutoExposureBias = true;
    View.PostProcessSettings.AutoExposureBias = -.85f;
    View.PostProcessSettings.bOverride_MotionBlurAmount = true;
    View.PostProcessSettings.MotionBlurAmount = .12f;

    if (bClose)
    {
        View.Location = Feet + FVector(-445, 135, 180);
        View.Rotation = (Feet + FVector(0, 0, 85) - View.Location).Rotation();
        View.PerspectiveNearClipPlane = -1;
        bFollowing = false;
        return;
    }

    // A critically damped follow keeps a hard first step from shaking the whole court.
    constexpr double Stiffness = 9;
    const double Target = Feet.Y * .38;
    const double Offset = bFollowing ? Lateral - Target : 0.;
    const double Carry = (LateralSpeed + Stiffness * Offset) * DeltaTime;
    const double Decay = FMath::Exp(-Stiffness * DeltaTime);
    LateralSpeed = bFollowing ? (LateralSpeed - Stiffness * Carry) * Decay : 0.;
    Lateral = Target + (Offset + Carry) * Decay;
    bFollowing = true;

    const double Retreat = FMath::Clamp(-Feet.X - 1240., 0., Court::BackLimit - 1240.);
    Back += (Retreat - Back) * (1. - FMath::Exp(-DeltaTime * 8));
    View.Location = FVector(-2420 - Back, Lateral, 825);
    View.Rotation = FRotator(-24.2, 0, 0);
    // The camera sits behind the back windscreen, so start drawing just inside it.
    const FVector Windscreen(-Court::BackFence, View.Location.Y, 0);
    View.PerspectiveNearClipPlane = ((Windscreen - View.Location) | View.Rotation.Vector()) + 10.;
}
