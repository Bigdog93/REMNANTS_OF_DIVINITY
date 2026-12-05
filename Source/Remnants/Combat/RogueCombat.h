#pragma once

#include "Combat/TrialMelee.h"
#include "RogueCombat.generated.h"

UENUM()
enum class ERogueMove : uint8 { None, Cut, Rush, Lift, AirCut, Evade };

UCLASS(Blueprintable)
class REMNANTS_API URogueCombat : public UTrialMelee
{
    GENERATED_BODY()
public:
    URogueCombat();
    virtual void AttackPressed() override;
    virtual void AlternatePressed() override;
    virtual void Technique() override;
    virtual void Evade() override;
    virtual void Cancel() override;
    virtual float Defend(float Amount, AActor* Source) override;
    virtual FString Status() const override;
    virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* TickFunction) override;
    UPROPERTY(BlueprintReadOnly) float Style = 0.f;
    UPROPERTY(BlueprintReadOnly) int32 Combo = 0;
protected:
    virtual float StrikeDamage(ASanctumFighter* Target) const override;
    virtual void OnStrikeHit(ASanctumFighter* Target) override;
private:
    void Credit(ERogueMove Move);
    TWeakObjectPtr<ASanctumFighter> Marked;
    bool bEchoAvailable = false;
    bool bEchoRush = false;
    bool bRiposte = false;
    ERogueMove ActiveMove = ERogueMove::None;
    ERogueMove LastScored = ERogueMove::None;
    float ComboUntil = -1.f;
    float RushReady = 0.f;
    float RushElapsed = -1.f;
    FVector RushOrigin = FVector::ZeroVector;
    FVector RushDestination = FVector::ZeroVector;
    float LiftReady = 0.f;
    float PerfectUntil = -1.f;
    int32 ChainStep = 0;
    float ChainUntil = -1.f;
};
