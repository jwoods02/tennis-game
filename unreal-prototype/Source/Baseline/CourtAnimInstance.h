#pragma once

#include "Animation/AnimInstance.h"
#include "CourtFootwork.h"
#include "CourtAnimInstance.generated.h"

class UAnimSequence;

struct FCourtPassage
{
    double Time=0, End=.8, Rate=1, Turn=0;
};

UCLASS(Transient)
class UCourtAnimInstance : public UAnimInstance
{
    GENERATED_BODY()
public:
    void Sample(UAnimSequence* Library,FCourtPassage Previous,FCourtPassage Current,float Weight,const FCourtStance& Stance);
private:
    virtual FAnimInstanceProxy* CreateAnimInstanceProxy() override;
};
