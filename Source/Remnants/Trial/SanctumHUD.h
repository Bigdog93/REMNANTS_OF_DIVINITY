#pragma once

#include "GameFramework/HUD.h"
#include "SanctumHUD.generated.h"

UCLASS()
class REMNANTS_API ASanctumHUD : public AHUD
{
    GENERATED_BODY()
public:
    virtual void DrawHUD() override;
};
