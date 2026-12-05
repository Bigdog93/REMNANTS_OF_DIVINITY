#pragma once

#include "GameFramework/SpringArmComponent.h"
#include "SanctumCameraArm.generated.h"

UCLASS()
class USanctumCameraArm : public USpringArmComponent
{
    GENERATED_BODY()
protected:
    virtual FVector BlendLocations(const FVector& Desired, const FVector& Hit, bool bHit, float DeltaTime) override;
private:
    float AvailableDistance = -1.f;
};
