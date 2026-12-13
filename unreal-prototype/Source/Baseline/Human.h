#pragma once

#include "CoreMinimal.h"

namespace Tennis
{
struct Surface;

struct HumanPose
{
    FVector Hip, Chest, Head, Shoulder[2], Elbow[2], Wrist[2], Knuckle[2][5][3], Tip[2][5], Thigh[2], Knee[2], Ankle[2];
    FQuat Pelvis, Torso, Look, Foot[2];
};

void DrawHuman(Surface& M,const HumanPose& P,bool Far);
}
