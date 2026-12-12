#pragma once

#include "Animation/AnimInstance.h"
#include "AthleteAnimInstance.generated.h"

UCLASS(Transient)
class UAthleteAnimInstance : public UAnimInstance
{
    GENERATED_BODY()
public:
    void SubmitPose(TArray<FTransform>&& Local);
protected:
    virtual FAnimInstanceProxy* CreateAnimInstanceProxy() override;
    virtual void DestroyAnimInstanceProxy(FAnimInstanceProxy* Proxy) override;
};
