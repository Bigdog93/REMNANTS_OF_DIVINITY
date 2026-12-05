#pragma once

#include "Components/ActorComponent.h"
#include "VitalsComponent.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FVitalsChanged, float, Current, float, Maximum);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FCombatantFell);

UCLASS(ClassGroup=(Combat), meta=(BlueprintSpawnableComponent))
class REMNANTS_API UVitalsComponent : public UActorComponent
{
    GENERATED_BODY()
public:
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Health", meta=(ClampMin="1"))
    float Maximum = 100.f;
    UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category="Health")
    float Current = 0.f;
    UPROPERTY(BlueprintAssignable) FVitalsChanged OnChanged;
    UPROPERTY(BlueprintAssignable) FCombatantFell OnFell;
    UFUNCTION(BlueprintPure) bool IsAlive() const { return Current > 0.f; }
    float ReceiveDamage(float Amount);
    void Restore(float Amount);
    void Grow(float Amount);
protected:
    virtual void BeginPlay() override;
};
