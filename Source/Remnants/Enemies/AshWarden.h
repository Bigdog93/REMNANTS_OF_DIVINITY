#pragma once

#include "Combat/SanctumFighter.h"
#include "AshWarden.generated.h"

UENUM(BlueprintType)
enum class EWardenState : uint8 { Hunt, Tell, Recover, Fallen, Broken, Airborne };

UCLASS()
class REMNANTS_API AAshWarden : public ASanctumFighter
{
    GENERATED_BODY()
public:
    AAshWarden();
    virtual void Tick(float DeltaSeconds) override;
    virtual void DamagePosture(float Amount) override;
    virtual bool IsPostureBroken() const override { return State == EWardenState::Broken; }
    virtual bool LiftForCombo(float Speed) override;
    virtual const TCHAR* TellLabel() const { return TEXT("STRIKE"); }
    UPROPERTY(BlueprintReadOnly) float Posture = 100.f;
    UPROPERTY(BlueprintReadOnly) EWardenState State = EWardenState::Hunt;
    UPROPERTY(EditAnywhere, Category="Attack") float TellSeconds = .78f;
    UPROPERTY(EditAnywhere, Category="Attack") float Damage = 18.f;
    UPROPERTY(EditAnywhere, Category="Attack") float AttackRange = 150.f;
protected:
    virtual void Fall() override;
    virtual void PrepareStrike();
    float FacingThreshold = .55f;
    float StrikeRadius = 0.f;
    float StrikePower = 0.f;
    float StrikeRecovery = 1.f;
    EBladeMove Motion = EBladeMove::Cleave;
    float WindupDuration = 0.f;
private:
    float Remaining = 0;
};

UCLASS()
class REMNANTS_API ABellKeeper : public AAshWarden
{
    GENERATED_BODY()
public:
    ABellKeeper();
    bool bBellSlam = false;
    virtual const TCHAR* TellLabel() const override { return bBellSlam ? TEXT("BELLFALL") : TEXT("REAP"); }
    float TellRadius() const { return StrikeRadius; }
    virtual bool LiftForCombo(float Speed) override { return false; }
    virtual void DamagePosture(float Amount) override;
protected:
    virtual void PrepareStrike() override;
};
