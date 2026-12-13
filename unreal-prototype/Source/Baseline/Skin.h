#pragma once
#include "CoreMinimal.h"

namespace Tennis
{
struct HumanPose;
struct Surface;

bool DrawSkin(Surface& Target, const HumanPose& Pose, bool Far);
}
