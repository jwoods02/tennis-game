#pragma once

#include "CoreMinimal.h"

class ACameraActor;
class UProceduralMeshComponent;

namespace Tennis
{
struct HumanPose;
struct Pose;
// Builds the athlete's pose from the 21 recorded points, in the order continuous_capture.py writes them.
HumanPose PoseFromJoints(const FVector* Joints, float ShoePitch);

class ContinuousCapture
{
public:
    bool Load(const FString& Path);
    // Plays every take once at 60 frames a second, saves each frame and quits.
    void StartFilm(const FString& Folder, int32 Angle);
    void Update(APlayerController& Controller, ACameraActor& Camera, UProceduralMeshComponent& Athlete, double Delta);
    FString Status() const;
    bool Ball(FVector& Position) const;
    int32 SampleCount() const { return Takes[Selected].Frames.Num(); }
    HumanPose BodyAt(double Seconds) const;
    double Seconds() const { return Time; }
    FRotator Angle() const;
    bool Compare=false;
    bool FeetView() const { return Compare && View==3; }
    int CheckFrame=-1;
    static constexpr int CheckLength=160;
    bool ShowControls = true;

private:
    struct Frame
    {
        int16 Markers[21][3];
    };

    struct RacketFrame
    {
        int16 Shaft[3], Face[3];
    };

    struct Take
    {
        int32 Player, Start;
        float ShoePitch;
        TArray<Frame> Frames;
        TArray<int16> Ball;
        TArray<RacketFrame> Racket;
        HumanPose Sample(double Seconds, Pose& Grip) const;
    };

    void Draw(ACameraActor& Camera, UProceduralMeshComponent& Athlete) const;
    TArray<Take> Takes;
    FString FilmFolder;
    int32 FilmTick = 0;
    int32 Selected = 0, View = 0;
    double Time = 0;
    bool Paused = false, Slow = false;
};
}
