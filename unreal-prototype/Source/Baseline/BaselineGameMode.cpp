#include "BaselineGameMode.h"
#include "Engine/Canvas.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"
#include "Modules/ModuleManager.h"

IMPLEMENT_PRIMARY_GAME_MODULE(FDefaultGameModuleImpl, Baseline, "Baseline");

ABaselineGameMode::ABaselineGameMode()
{
    HUDClass = AControllerCheckHUD::StaticClass();
    DefaultPawnClass = nullptr;
}

void AControllerCheckHUD::DrawHUD()
{
    Super::DrawHUD();
    if (!Canvas || !PlayerOwner || !GetWorld()->GetMapName().EndsWith(TEXT("Entry"))) return;

    const float X = PlayerOwner->GetInputAnalogKeyState(EKeys::Gamepad_LeftX);
    const float Y = PlayerOwner->GetInputAnalogKeyState(EKeys::Gamepad_LeftY);
    const FKey Button = EKeys::Gamepad_FaceButton_Bottom;
    const bool bHolding = PlayerOwner->IsInputKeyDown(Button);
    if (!bSawStick && X*X + Y*Y > 0.09f)
    {
        bSawStick = true;
        UE_LOG(LogTemp, Display, TEXT("Baseline: left stick detected"));
    }
    if (PlayerOwner->WasInputKeyJustReleased(Button))
    {
        ++Releases;
        UE_LOG(LogTemp, Display, TEXT("Baseline: A released %d"), Releases);
    }

    const float W = Canvas->ClipX, H = Canvas->ClipY;
    const float S = FMath::Min(W / 720.f, H / 540.f);
    const float L = W/2 - 240*S, T = H/2 - 120*S;
    const FLinearColor Lime(0.79f, 1.f, 0.08f);
    DrawRect(FLinearColor(0.006f, 0.035f, 0.045f), 0, 0, W, H);
    DrawText(TEXT("BASELINE   /   CONTROLLER CHECK"), Lime, L, T-80*S, nullptr, 1.8f*S);
    DrawText(TEXT("Move the left stick. Hold A, then release."), FLinearColor::White, L, T-42*S, nullptr, 1.4f*S);
    DrawRect(FLinearColor(0.02f, 0.17f, 0.31f), L, T, 480*S, 240*S);
    for (float Offset : {0.f, 120.f, 240.f})
        DrawLine(L, T+Offset*S, L+480*S, T+Offset*S, FLinearColor::White, 2*S);
    for (float Offset : {0.f, 240.f, 480.f})
        DrawLine(L+Offset*S, T, L+Offset*S, T+240*S, FLinearColor::White, 2*S);
    const float Radius = (bHolding ? 15.f : 9.f)*S;
    DrawRect(bHolding ? Lime : FLinearColor::White, L+(240+220*X)*S-Radius,
        T+(120-100*Y)*S-Radius, 2*Radius, 2*Radius);
    DrawText(FString::Printf(TEXT("Stick: %s     A: %s     Releases: %d"),
        bSawStick ? TEXT("OK") : TEXT("waiting"), bHolding ? TEXT("held") : TEXT("up"), Releases),
        FLinearColor::White, L, T+265*S, nullptr, 1.5f*S);
    if (bSawStick && Releases > 0)
        DrawText(TEXT("Both inputs received"), Lime, L, T+302*S, nullptr, 1.5f*S);
}
