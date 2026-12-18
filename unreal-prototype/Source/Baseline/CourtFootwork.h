#pragma once

#include "Practice.h"

struct FCourtStance
{
    FTransform Ankle[2];
    FVector Lean{};
    double Load=0, Facing=0, Run=0, Bounce=0;
};

struct FCourtFootwork
{
    void Reset(const Tennis::Practice& Body);
    void Advance(const Tennis::Practice& Body,FVector Input);
    FCourtStance Stance(const Tennis::Practice& Body) const;

private:
    FTransform Foot[2], Start, Landing;
    int Swing=INDEX_NONE, Last=INDEX_NONE;
    double Phase=0, Duration=0, Load=0, Facing=0;
};
