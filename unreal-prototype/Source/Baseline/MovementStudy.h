#pragma once

#include "CoreMinimal.h"

class USceneCaptureComponent2D;
class USkeletalMeshComponent;
class UProceduralMeshComponent;
class UTexture;

namespace Tennis
{
class ContinuousCapture;

struct MovementStudy
{
    bool Start(UProceduralMeshComponent& Athlete,ContinuousCapture& Clip);
    void Update(ContinuousCapture& Clip);
    UTexture* Panel(int Index) const;
    double Progress=0;
    double Mark=-1;

private:
    USkeletalMeshComponent* Native[2]{};
    USceneCaptureComponent2D* Cameras[3]{};
    double MaxError=0,MaxDifference=0;
    double WorstPenetration[2]{};
};
}
