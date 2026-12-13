#pragma once

#include "CoreMinimal.h"

namespace Tennis
{
struct StepSample
{
    float Progress, Sway, Lift, Roll, Facing, Knee;
    float Height, Hips, Turn, LeanX, LeanY;
};

struct StepTake
{
    static constexpr int Frames=17;
    int32 Player, Drill, Foot, Start;
    float Duration, Loading, Support;
    FVector2f Stride, Entry, Exit;
    float From, To;
    FVector2f Takeoff, Landing;
    float Open, Close;
    StepSample Curve[Frames];
};

struct StepMatch
{
    static constexpr int Count=3;
    const StepTake* Takes[Count]{};
    float Weights[Count]{};
    float Seconds=0, Support=0;
    int Mirror=1;
    explicit operator bool() const { return Takes[0]!=nullptr; }
    StepSample Sample(double Time) const;
};

struct StepRequest
{
    FVector Start, End, Root, Arrival, Entry, Exit;
    double From, To, Open, Close, Swing, Loading;
    int Foot;
};

struct CourtLibrary
{
    bool Load();
    StepMatch Match(const StepRequest& Request) const;

private:
    struct Features
    {
        float Values[16];
        explicit Features(const StepTake& Take);
    };
    TArray<StepTake> Steps;
    TArray<Features> Index;
};
}
