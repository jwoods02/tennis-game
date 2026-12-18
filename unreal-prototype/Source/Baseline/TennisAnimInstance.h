#pragma once

#include "Animation/AnimInstance.h"
#include "RecordedRally.h"
#include "TennisAnimInstance.generated.h"

class UChooserTable;

UCLASS(Transient, Blueprintable)
class UTennisAnimInstance : public UAnimInstance
{
    GENERATED_BODY()
public:
    UPROPERTY(BlueprintReadOnly,Category="Tennis") float ActionTime=0;
    UPROPERTY(BlueprintReadOnly,Category="Tennis") float ActionWeight=0;
    UPROPERTY(BlueprintReadOnly,Category="Tennis") bool Stationary=true;
    UPROPERTY(BlueprintReadOnly,Category="Tennis") bool Sprinting=false;
    UPROPERTY(Transient) TObjectPtr<UChooserTable> Chooser;
    void Drive(const Tennis::Practice& Game,const Tennis::RecordedRally& Animation,double Delta);
    bool Inspect(FString& Database,int& Entries,float& Time);
private:
    virtual void NativeInitializeAnimation() override;
    virtual FAnimInstanceProxy* CreateAnimInstanceProxy() override;
};
