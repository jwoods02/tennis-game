#pragma once

#include "Practice.h"

namespace Tennis
{
struct ShotInput
{
    FVector Stick{};
    int Pressed=-1;
    int Held=0;
    static FVector ReadStick(double Forward,double Right);
    bool Apply(Practice& Player) const;
};

struct ShotBuffer
{
    int Button=INDEX_NONE;
    double Left=0;
    void Advance(ShotInput& Input,Phase State);
};

struct ShotReview
{
    bool Hit=false;
    FString Feedback, Outcome;
    FVector Landing{}, Contact{}, Setup{};
    double Pace=0, Spin=0, Net=0, Offset=0, Gap=0, Raw=0, Residual=0, Charge=0, Balance=0;
    TArray<FVector> Plan, Flight;
    void Measure(const Practice& G);
    FString Summary() const;
};

bool CheckAssists();
}
