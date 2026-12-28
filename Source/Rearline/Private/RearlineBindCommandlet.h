#pragma once
#include "Commandlets/Commandlet.h"
#include "RearlineBindCommandlet.generated.h"

UCLASS()
class URearlineBindCommandlet : public UCommandlet
{
    GENERATED_BODY()
public:
    virtual int32 Main(const FString& Params) override;
};
