#pragma once

#include "Kismet/BlueprintFunctionLibrary.h"
#include "StrokeStudioLibrary.generated.h"

class UAnimSequence;

UCLASS()
class UStrokeStudioLibrary : public UBlueprintFunctionLibrary
{
    GENERATED_BODY()

public:
    UFUNCTION(BlueprintCallable, Category = "Stroke Studio")
    static void CompleteImport(UAnimSequence* Clip);

    UFUNCTION(BlueprintCallable, Category = "Stroke Studio")
    static bool FitRacket(AActor* Player);
};
