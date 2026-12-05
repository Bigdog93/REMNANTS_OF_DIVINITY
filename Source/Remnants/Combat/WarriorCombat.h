#pragma once

#include "Combat/TrialMelee.h"
#include "Combat/WarriorBladeSweep.h"
#include "Combat/WarriorComboBuffer.h"
#include "WarriorCombat.generated.h"

UCLASS(Blueprintable,Config=Game)
class REMNANTS_API UWarriorCombat : public UTrialMelee
{
    GENERATED_BODY()
public:
    UWarriorCombat();
    virtual void Equip() override;
    virtual void UpdatePresentation(float DeltaTime) override;
    virtual void PresentDamage() override;
    float GetChargeProgress() const;
    float GetGuardProgress() const;
    virtual void AttackPressed() override;
    virtual void AttackReleased() override;
    virtual void AlternatePressed() override;
    virtual void AlternateReleased() override;
    virtual void Technique() override;
    virtual void Evade() override;
    virtual void Cancel() override;
    virtual float Defend(float Amount, AActor* Source) override;
    virtual FString Status() const override;
    virtual float MovementScale() const override;
    virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* TickFunction) override;
    UPROPERTY(BlueprintReadOnly) float Stamina = 100.f;
    UPROPERTY(BlueprintReadOnly) float Resolve = 0.f;
    UPROPERTY(BlueprintReadOnly) bool bGuarding = false;
    UPROPERTY(BlueprintReadOnly) bool bCharging = false;
    UPROPERTY(EditDefaultsOnly, Category="Warrior") float ChargeSeconds = .55f;
protected:
    virtual void OnStrikeHit(ASanctumFighter* Target) override;
    virtual void PresentStrike(EBladeMove Motion) override;
    virtual void PresentImpact() override;
    virtual void PresentCancel() override;
    virtual void PresentEvade(const FVector& Direction) override;
private:
    UPROPERTY(Config) bool bUseDarkFantasyWarrior = false;
    UPROPERTY() TObjectPtr<class UWarriorPresentation> Presentation;
    UPROPERTY() TObjectPtr<class UStaticMesh> Greatsword;
    void TickSweepPreview();
    void StartPreviewNode(FName Name);
    FWarriorBladeSweep PreviewBlade;
    FWarriorComboBuffer ComboBuffer;
    FName ActivePreviewNode;
    FName QueuedPreviewNode;
    float PreviousClipTime = 0.f;
    float PreviewStarted = -1.f;
    bool bPreviewWindowStarted = false;
    bool Pay(float Cost);
    bool bBloodSwing = false;
    bool bWard = false;
    float HoldStart = 0.f;
    float GuardStart = 0.f;
    float RegenAfter = 0.f;
    float PostureImpact = 0.f;
    float CounterUntil = -1.f;
};
