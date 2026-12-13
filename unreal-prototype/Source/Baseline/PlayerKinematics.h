#pragma once

#include "CoreMinimal.h"
#include "TwoBoneIK.h"

namespace Tennis
{
inline TPair<FVector,FVector> BendPoint(FVector Start,FVector Target,FVector Pole,double L,double M)
{
    using V=FVector;
    const V Direction=(Target-Start).GetSafeNormal();
    const double D=FMath::Clamp((Target-Start).Size(),FMath::Abs(L-M)+.01,L+M-.01);
    V Joint,End;
    AnimationCore::SolveTwoBoneIK(Start,Start+Direction*L,Start+Direction*(L+M),Pole,Start+Direction*D,
        Joint,End,L,M,false,1.,1.);
    return TPair<V,V>(Joint,End);
}
}
