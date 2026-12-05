#pragma once

#include "CoreMinimal.h"
#include "Engine/EngineTypes.h"

class AActor;
class UWorld;

// Attack lifetime is owned by the caller, not by individual notify windows.
class FWarriorBladeSweep
{
public:
    void BeginAttack();
    void CloseWindow() { Previous.Reset(); }
    void Sample(UWorld& World, const AActor& Owner, const FVector& BladeBase, const FVector& BladeTip,
        float Radius, TArray<FHitResult>& OutHits);
    bool ClaimTarget(AActor& Target);

private:
    struct FBladePose { FVector Base; FVector Tip; };
    TOptional<FBladePose> Previous;
    TSet<TWeakObjectPtr<AActor>> ClaimedTargets;
};
