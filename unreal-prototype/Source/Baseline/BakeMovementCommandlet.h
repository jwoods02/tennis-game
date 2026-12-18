#pragma once

#include "Commandlets/Commandlet.h"
#include "BakeMovementCommandlet.generated.h"

UCLASS()
class UBakeMovementCommandlet : public UCommandlet
{
    GENERATED_BODY()
public:
    virtual int32 Main(const FString& Params) override;
};
