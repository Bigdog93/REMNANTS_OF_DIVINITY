#pragma once

#include "UObject/Object.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "Combat/BladeMotion.h"
#include "WarriorPresentation.generated.h"

class AInheritor;
class UAnimSequence;
class UWarriorCombat;
class UWarriorComboGraph;
struct FWarriorComboNode;

UENUM()
enum class EWarriorClip : uint8
{
    Ready, Walk, Heavy, Sweep, Reversal, Charge, Guard, Hit, Roll, Fall, Count
};

UCLASS()
class UWarriorPresentation : public UObject
{
    GENERATED_BODY()
public:
    bool Equip(AInheritor& Player,bool bPreview);
    void Update(AInheritor& Player,const UWarriorCombat& Combat,float DeltaTime);
    const UWarriorComboGraph* GetSweepGraph() const { return SweepGraph; }
    const FWarriorComboNode* GetSweepNode() const;
    void SampleSweepPreview(AInheritor& Player,UAnimSequence& Animation,float ClipTime,bool bTrail);
    void Strike(EBladeMove Motion,float Time);
    void Impact(float Time);
    void Cancel(AInheritor& Player);
    void Evade(const FVector& Direction,float Time);
    void Hit(float Time);
private:
    UPROPERTY() TArray<TObjectPtr<UAnimSequence>> Clips;
    UPROPERTY() TObjectPtr<UAnimSequence> CurrentClip;
    UPROPERTY() TObjectPtr<UWarriorComboGraph> SweepGraph;
    float WalkPhase = 0.f;
    float AttackTime = 0.f;
    float ContactTime = 0.f;
    float EvadeTime = -10.f;
    float HitTime = -10.f;
    float DeathTime = -1.f;
    EWarriorClip Attack = EWarriorClip::Heavy;
    FVector RollDirection = FVector::ForwardVector;
};

UCLASS()
class UWarriorRigAuthoringLibrary : public UBlueprintFunctionLibrary
{
    GENERATED_BODY()
public:
    UFUNCTION(BlueprintCallable, Category="Warrior Rig")
    static bool AuthorGreatswordSocket(USkeletalMesh* Mesh);
};
