#pragma once
#include "CoreMinimal.h"

namespace Tennis
{
struct AthleteClock
{
    double Interval=1./60, Deferred=0;

    double Advance(double Seconds)
    {
        // A hitch should not spend the entire release window in one displayed pose.
        const double Frame=FMath::Clamp(Seconds,0.,.1);
        const double Limit=FMath::Max(.025,1.4*Interval);
        const double Elapsed=FMath::Min(Limit,Frame+FMath::Min(Deferred,.25*Frame));
        Interval+=.07*(Frame-Interval);
        Deferred=FMath::Clamp(Deferred+Frame-Elapsed,0.,.1);
        return Elapsed;
    }
};
}
