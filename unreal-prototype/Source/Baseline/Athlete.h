#pragma once

#include "Practice.h"

namespace Tennis
{
namespace Racquet
{
constexpr double Length=68.5, ButtToPalm=5., BeamRadius=.88;
constexpr double InnerLong=16., InnerShort=645./(PI*InnerLong);
constexpr double PalmToCenter=Length-ButtToPalm-InnerLong-2*BeamRadius;
}
struct Pose
{
    FVector Hand{}, Racket{}, Axis{}, Face{};
    double SupportGrip=0;
};

struct Surface;
void DrawRacket(Surface& Mesh,const Pose& Body);
}
