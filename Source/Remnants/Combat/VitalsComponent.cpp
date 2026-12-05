#include "Combat/VitalsComponent.h"

void UVitalsComponent::BeginPlay()
{
    Super::BeginPlay();
    Maximum = FMath::Max(1.f, Maximum);
    Current = Maximum;
}

void UVitalsComponent::Restore(float Amount)
{
    if (!IsAlive() || !FMath::IsFinite(Amount) || Amount <= 0.f || Current >= Maximum) return;
    Current = FMath::Min(Current + Amount, Maximum);
    OnChanged.Broadcast(Current, Maximum);
}

void UVitalsComponent::Grow(float Amount)
{
    if (!IsAlive() || !FMath::IsFinite(Amount) || Amount <= 0.f) return;
    Maximum += Amount;
    Restore(Amount);
}

float UVitalsComponent::ReceiveDamage(float Amount)
{
    if (!IsAlive() || !FMath::IsFinite(Amount) || Amount <= 0.f) return 0.f;
    const float Loss = FMath::Min(Current, Amount);
    Current -= Loss;
    OnChanged.Broadcast(Current, Maximum);
    if (!IsAlive()) OnFell.Broadcast();
    return Loss;
}
