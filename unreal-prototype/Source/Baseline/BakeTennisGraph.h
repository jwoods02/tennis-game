#pragma once

#if WITH_EDITOR
#include "RecordedRally.h"

bool BakeTennisGraph(USkeleton& Skeleton,UAnimSequence& Steps,UAnimSequence& Ready,UAnimSequence& Actions,
    const Tennis::RecordedRally::Library& Library,TFunctionRef<bool(UObject*)> Save);
struct FAthletePassage
{
    FFloatInterval Range;
    bool Sprint;
};
bool BakeAthleteGraph(USkeleton& Skeleton,UAnimSequence& Steps,UAnimSequence& Ready,
    const TArray<FAthletePassage>& Ranges,TFunctionRef<bool(UObject*)> Save);
#endif
