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
    FVector Hip{}, Chest{}, Head{}, Hands[2]{}, Knees[2]{}, Elbows[2]{}, Shoulders[2]{}, Ankles[2]{};
    FVector Racket{}, Axis{}, Face{};
    double Turn=0, Hips=0, Look=0, LookPitch=0, SupportGrip=0;
    double FootYaw[2]{}, Heel[2]{};
    FVector FreePalm{};
    double GripRoll=67.5, GripDiagonal=-14;
    bool Solved[2]{};
    double Capture=0;
    double HitWeight=0;
    FVector StringPath{};
    double TopRoll=106, TopDiagonal=9;
    FVector ArmPlane[2]{};
    FVector CapturedUpper[2]{};
    double CapturedBend[2]{};
};

struct Surface;
void DrawRacket(Surface& Mesh,const Pose& Body);
}
