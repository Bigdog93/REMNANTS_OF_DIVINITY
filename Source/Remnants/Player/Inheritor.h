#pragma once

#include "Combat/SanctumFighter.h"
#include "InputActionValue.h"
#include "Inheritor.generated.h"

class UInputAction;
class UInputMappingContext;
class UTrialMelee;
class UVocationDefinition;

USTRUCT()
struct FTrialBinding
{
    GENERATED_BODY()
    UPROPERTY() FName Action;
    UPROPERTY() FKey Key;
    UPROPERTY() bool bNegative = false;
};

UCLASS(Config=Input)
class REMNANTS_API AInheritor : public ASanctumFighter
{
    GENERATED_BODY()
public:
    AInheritor();
    virtual void Tick(float DeltaTime) override;
    UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly) TObjectPtr<UTrialMelee> Melee;
    UPROPERTY(BlueprintReadOnly) TObjectPtr<UVocationDefinition> Vocation;
    UPROPERTY(BlueprintReadOnly) TArray<TObjectPtr<UVocationDefinition>> Choices;
    UPROPERTY(VisibleAnywhere) TObjectPtr<class UShardInventory> Shards;
    bool CanAct() const;
    FVector MovementIntent() const;
    void Choose(int32 Index);
    virtual float TakeDamage(float Amount, const FDamageEvent& Event, AController* InstigatorController, AActor* Causer) override;
protected:
    virtual void BeginPlay() override;
    virtual void SetupPlayerInputComponent(UInputComponent* Input) override;
    virtual void EndPlay(const EEndPlayReason::Type Reason) override;
    virtual void Fall() override;
private:
    UPROPERTY(Config) TArray<FTrialBinding> Bindings;
    UPROPERTY(Config) TArray<TSoftObjectPtr<UVocationDefinition>> VocationAssets;
    UPROPERTY() TObjectPtr<class USpringArmComponent> Boom;
    UPROPERTY() TObjectPtr<class UCameraComponent> Camera;
    UPROPERTY(Transient) TObjectPtr<UInputMappingContext> Mapping;
    UPROPERTY(Transient) TObjectPtr<UInputAction> ForwardAction;
    UPROPERTY(Transient) TObjectPtr<UInputAction> StrafeAction;
    UPROPERTY(Transient) TObjectPtr<class UEnhancedInputLocalPlayerSubsystem> InputSubsystem;
    void Forward(const FInputActionValue& Value);
    void Strafe(const FInputActionValue& Value);
    void MouseYaw(const FInputActionValue& Value);
    void MousePitch(const FInputActionValue& Value);
    void StickYaw(const FInputActionValue& Value);
    void StickPitch(const FInputActionValue& Value);
    void Attack();
    void EndAttack();
    void Alternate();
    void EndAlternate();
    void Technique();
    void Evade();
    void FirstChoice() { Choose(0); }
    void SecondChoice() { Choose(1); }
    void ThirdChoice() { Choose(2); }
    void Retry();
};
