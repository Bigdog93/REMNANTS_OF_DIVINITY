#pragma once

#include "ProceduralMeshComponent.h"
#include "BladeWake.generated.h"

UCLASS()
class UBladeWake : public UProceduralMeshComponent
{
    GENERATED_BODY()
public:
    UBladeWake(const FObjectInitializer& Initializer);
    void Sample(float Time, const FTransform& Grip, bool bCutting, FLinearColor Tint);
    void ResetWake();
private:
    struct FSample { FVector Inner, Outer; float Time; };
    TArray<FSample> History;
};
