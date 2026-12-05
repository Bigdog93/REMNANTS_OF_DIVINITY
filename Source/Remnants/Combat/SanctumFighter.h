#pragma once

#include "GameFramework/Character.h"
#include "Combat/BladeMotion.h"
#include "SanctumFighter.generated.h"

class UVitalsComponent;
class UStaticMeshComponent;

UENUM(BlueprintType)
enum class ESanctumFaction : uint8 { Inheritors, Corrupted };

USTRUCT()
struct FArmourLimb
{
    GENERATED_BODY()
    UPROPERTY() TObjectPtr<UStaticMeshComponent> Upper;
    UPROPERTY() TObjectPtr<UStaticMeshComponent> Lower;
    UPROPERTY() TObjectPtr<UStaticMeshComponent> End;
};

UCLASS(Abstract)
class REMNANTS_API ASanctumFighter : public ACharacter
{
    GENERATED_BODY()
public:
    ASanctumFighter();
    virtual void Tick(float DeltaSeconds) override;
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Combat") ESanctumFaction Faction = ESanctumFaction::Inheritors;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly) TObjectPtr<UVitalsComponent> Vitals;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly) TObjectPtr<UStaticMeshComponent> Armor;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly) TObjectPtr<UStaticMeshComponent> Blade;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly) TObjectPtr<UStaticMeshComponent> Helm;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly) TObjectPtr<UStaticMeshComponent> Mantle;
    virtual float TakeDamage(float Amount, const FDamageEvent& Event, AController* InstigatorController, AActor* Causer) override;
    UFUNCTION(BlueprintImplementableEvent) void OnHitFeedback(AActor* Source, float Loss);
    void PoseBlade(float Angle);
    void PlayStrike(EBladeMove Move, float Windup, float Recovery);
    void SetCarryPose(const FBladePose& Pose) { Carry = Pose; }
    void EvadePose(const FVector& Direction, bool bRoll);
    void UseSkeletalPresentation();
    void SampleBladeWake(float Time, bool bCutting, FLinearColor Tint);
    void ClearBladeWake();
    virtual void DamagePosture(float Amount) {}
    virtual bool IsPostureBroken() const { return false; }
    virtual bool LiftForCombo(float Speed) { return false; }
protected:
    UFUNCTION() virtual void Fall();
    virtual void BeginPlay() override;
private:
    UPROPERTY() TObjectPtr<USceneComponent> Hip;
    UPROPERTY() TObjectPtr<USceneComponent> Chest;
    UPROPERTY() FArmourLimb SwordArmChain;
    UPROPERTY() FArmourLimb OffArmChain;
    UPROPERTY() FArmourLimb RightLegChain;
    UPROPERTY() FArmourLimb LeftLegChain;
    UPROPERTY() TObjectPtr<class UBladeWake> Wake;
    const FBladePhrase* Phrase = nullptr;
    FBladePose Carry, LastPose, DrawFrom;
    float StrikeStart=0.f, WindupTime=0.f, RecoveryTime=0.f;
    FBladePose SampleStrike(float Elapsed,const FBladePose& Ready) const;
    float EvadeStart = -10.f;
    FVector EvadeAxis = FVector::RightVector;
    bool bRolling = false;
    float LandWeight = 0.f;
    bool bWasAir = false;
    float LastFacing = 0.f;
    FRotator MantleSwing = FRotator::ZeroRotator;
    float BladeTarget = -20.f;
    float BladeAngle = -20.f;
    float GaitPhase = 0.f;
    float ImpactPulse = 0.f;
    float ImpactSide = 0.f;
    bool bLegacyPresentation = true;

};
