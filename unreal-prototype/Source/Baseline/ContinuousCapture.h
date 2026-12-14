#pragma once

#include "CoreMinimal.h"

class ACameraActor;
class UProceduralMeshComponent;

namespace Tennis
{
struct HumanPose;

class ContinuousCapture
{
public:
    bool Load();
    void Update(APlayerController& Controller, ACameraActor& Camera, UProceduralMeshComponent& Athlete, double Delta);
    FString Status() const;
    bool ShowControls = true;

private:
    struct Frame
    {
        int16 Markers[21][3];
    };

    struct Take
    {
        int32 Player, Start;
        float ShoePitch;
        TArray<Frame> Frames;
        HumanPose Sample(double Seconds) const;
    };

    TArray<Take> Takes;
    int32 Selected = 0, View = 0;
    double Time = 0;
    bool Paused = false, Slow = false;
};
}
