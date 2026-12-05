#pragma once

#include "Components/ActorComponent.h"
#include "Combat/BladeMotion.h"
#include "TrialMelee.generated.h"

UENUM(BlueprintType)
enum class EStrikePhase : uint8 { Ready, Windup, Recovery };

enum class EAscension : uint8 { None, Berserker, Guardian, SwordSaint, Assassin, ShadowWeaver, Duelist };

struct FAscensionChoice
{
    EAscension Path;
    const TCHAR* Title;
    const TCHAR* Detail;
    float ReadyAngle;
};

UCLASS(Blueprintable, ClassGroup=(Combat), meta=(BlueprintSpawnableComponent))
class REMNANTS_API UTrialMelee : public UActorComponent
{
    GENERATED_BODY()
public:
    UPROPERTY(EditDefaultsOnly, Category="Strike") float Damage = 34.f;
    UPROPERTY(EditDefaultsOnly, Category="Strike") float Reach = 175.f;
    UPROPERTY(EditDefaultsOnly, Category="Strike") float Windup = .16f;
    UPROPERTY(EditDefaultsOnly, Category="Strike") float Recovery = .32f;
    UPROPERTY(BlueprintReadOnly) EStrikePhase Phase = EStrikePhase::Ready;
    virtual void Equip() {}
    virtual void UpdatePresentation(float DeltaTime) {}
    virtual void PresentDamage() {}
    virtual void AttackPressed();
    virtual void AttackReleased() {}
    virtual void AlternatePressed() {}
    virtual void AlternateReleased() {}
    virtual void Technique() {}
    virtual void Evade();
    virtual float Defend(float Amount, AActor* Source);
    virtual FString Status() const;
    virtual float MovementScale() const { return 1.f; }
    virtual void Cancel();
    bool IsEvading() const;
    TConstArrayView<FAscensionChoice> Ascensions() const { return Paths; }
    const FAscensionChoice* CurrentPath() const;
    bool Ascend(int32 Index);
protected:
    TArray<FAscensionChoice> Paths;
    EAscension Path = EAscension::None;
    void RestBlade();
    bool BeginSwing(float Power,float Delay,float Rest,float Range,EBladeMove Motion=EBladeMove::Cleave,bool bManualImpact=false);
    void Ready();
    virtual void PresentStrike(EBladeMove Motion) {}
    virtual void PresentImpact() {}
    virtual void PresentCancel() {}
    virtual void PresentEvade(const FVector& Direction) {}
    virtual float StrikeDamage(class ASanctumFighter* Target) const { return Damage; }
    virtual void OnStrikeHit(class ASanctumFighter* Target) {}

    void BufferAttack() { bBuffered = true; }
    class AInheritor* Wielder() const;
    float Now() const;
    void Dash(const FVector& Direction,float Speed,float Immunity,bool bRoll);
    float EvadeUntil = -1.f;
    float NextEvade = 0.f;
private:
    FTimerHandle StrikeTimer;
    bool bBuffered = false;
    void Impact();
};
