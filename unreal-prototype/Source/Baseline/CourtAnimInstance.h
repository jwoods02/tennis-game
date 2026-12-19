#pragma once

#include "Animation/AnimInstance.h"
#include "CourtAnimInstance.generated.h"

UCLASS(Transient)
class UCourtAnimInstance : public UAnimInstance
{
    GENERATED_BODY()
public:
    void Sample(const TArray<FTransform>& Local);
private:
    virtual FAnimInstanceProxy* CreateAnimInstanceProxy() override;
};
