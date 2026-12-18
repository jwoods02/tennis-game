#pragma once

#if WITH_EDITOR
#include "RecordedRally.h"

bool BakeTennisGraph(USkeleton& Skeleton,UAnimSequence& Steps,UAnimSequence& Ready,UAnimSequence& Actions,
    const Tennis::RecordedRally::Library& Library,TFunctionRef<bool(UObject*)> Save);
#endif
