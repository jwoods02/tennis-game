#include "StrokeStudioLibrary.h"
#include "Animation/AnimData/IAnimationDataController.h"
#include "Animation/AnimSequence.h"
#include "Components/StaticMeshComponent.h"
#include "GameFramework/Actor.h"
#include "Rally/Racket.h"

void UStrokeStudioLibrary::CompleteImport(UAnimSequence* Clip)
{
    // Synchronize compression with the model's sample rate before closing the import bracket.
    if (Clip) Clip->GetController().NotifyPopulated();
}

bool UStrokeStudioLibrary::FitRacket(AActor* Player)
{
    if (!Player || !Player->HasAnyFlags(RF_Transient)) return false;
    static const FName Tag(TEXT("StudioRacket"));
    if (Player->FindComponentByTag<UStaticMeshComponent>(Tag)) return true;
    auto* Racket = Racket::Hold(*Player);
    if (Racket) Racket->ComponentTags.Add(Tag);
    return Racket != nullptr;
}
