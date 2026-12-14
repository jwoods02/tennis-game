#pragma once

#include "Athlete.h"
#include "Skin.h"

class UProceduralMeshComponent;

namespace Tennis
{
class RecordedRally
{
public:
    bool Load();
    void Advance(const Practice& Game);
    void Draw(UProceduralMeshComponent& Athlete) const;
    Pose Grip;

private:
    static constexpr int32 Points = 21, Rate = 200;
    struct Frame
    {
        int16 Markers[Points][3], Shaft[3], Face[3], Pace[2];
        FVector Joint(int Index) const;
        FVector Velocity() const { return FVector(Pace[0], Pace[1], 0); }
        FQuat Racket() const;
    };
    struct Swing
    {
        int32 Center, Side;
        FVector Palm;
    };
    struct StepClip { int32 Start, End; };
    struct Passage
    {
        double Cursor = 0, Speed = 0, Age = 0, Blend = .18;
        int32 End = 0, Shot = INDEX_NONE;
        FQuat Turn = FQuat::Identity, Fit = FQuat::Identity;
        FVector Shift{};
    };

    double Distance(const Frame& Sample, const FQuat& Turn) const;
    Passage Run(FVector Velocity) const;
    Passage Prepare(const Practice& Game, double PhaseTime) const;
    void Sample(const Practice& Game);

    TArray<Frame> Frames;
    TArray<Swing> Swings;
    TArray<StepClip> Steps;
    TArray<Passage> Active;
    Passage Idle;
    float ShoePitch = 0;
    double SearchIn = 0;
    int32 Feed = -1;
    FVector Joints[Points]{};
    HumanPose Body;
};
}
