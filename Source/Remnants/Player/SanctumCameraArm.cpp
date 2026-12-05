#include "Player/SanctumCameraArm.h"

FVector USanctumCameraArm::BlendLocations(const FVector& Desired, const FVector& Hit, bool bHit, float DeltaTime)
{
    const FVector Pivot = GetComponentLocation() + TargetOffset;
    const FVector Ray = Desired-Pivot;
    const float Limit = bHit ? FVector::Distance(Pivot,Hit) : Ray.Size();
    if (AvailableDistance < 0.f || Limit <= AvailableDistance) AvailableDistance = Limit;
    else AvailableDistance = FMath::Lerp(AvailableDistance,Limit,1.f-FMath::Exp(-9.f*DeltaTime));
    return Pivot + Ray.GetSafeNormal()*AvailableDistance;
}
