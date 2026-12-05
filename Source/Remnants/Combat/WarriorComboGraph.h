#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "WarriorComboGraph.generated.h"

class UAnimSequenceBase;

UENUM(BlueprintType)
enum class EWarriorComboInput : uint8 { Basic, Heavy, Evade, Parry, Technique };

UENUM(BlueprintType)
enum class EWarriorComboMovement : uint8 { Locked, Limited, Free, AuthoredDisplacement };

USTRUCT(BlueprintType)
struct FWarriorComboWindow
{
    GENERATED_BODY()

    // Source animation time, before applying the node's playback rate. Unauthored by default.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, meta=(Units="s")) float Open = -1.f;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, meta=(Units="s")) float Close = -1.f;

    bool IsWithinClip(float ClipLength) const;
    bool Contains(float ClipTime) const { return ClipTime >= Open && ClipTime < Close; }
};

USTRUCT(BlueprintType)
struct FWarriorComboTransition
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadOnly) EWarriorComboInput Input = EWarriorComboInput::Basic;
    // Evade may leave the graph and use the existing dodge action (None target).
    UPROPERTY(EditAnywhere, BlueprintReadOnly) FName Target;
};

USTRUCT(BlueprintType)
struct FWarriorComboNode
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadOnly) TObjectPtr<UAnimSequenceBase> Animation = nullptr;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, meta=(ClampMin="0")) float DamageMultiplier = 1.f;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, meta=(ClampMin="0")) float StaggerPower = 0.f;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, meta=(ClampMin="0.01")) float AttackSpeed = 1.f;
    UPROPERTY(EditAnywhere, BlueprintReadOnly) FWarriorComboWindow HitWindow;
    UPROPERTY(EditAnywhere, BlueprintReadOnly) FWarriorComboWindow ComboInputWindow;
    UPROPERTY(EditAnywhere, BlueprintReadOnly) FWarriorComboWindow CancelWindow;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, meta=(ClampMin="0", Units="s")) float RecoveryDuration = 0.f;
    UPROPERTY(EditAnywhere, BlueprintReadOnly) TArray<FWarriorComboTransition> AllowedTransitions;
    UPROPERTY(EditAnywhere, BlueprintReadOnly) FName RequiredWeaponPose;
    UPROPERTY(EditAnywhere, BlueprintReadOnly) FName ExitWeaponPose;
    UPROPERTY(EditAnywhere, BlueprintReadOnly) EWarriorComboMovement MovementPolicy = EWarriorComboMovement::Limited;
};

UCLASS(BlueprintType)
class REMNANTS_API UWarriorComboGraph : public UDataAsset
{
    GENERATED_BODY()

public:
    UPROPERTY(EditAnywhere, BlueprintReadOnly) FName EntryNode;
    UPROPERTY(EditAnywhere, BlueprintReadOnly) TMap<FName, FWarriorComboNode> Nodes;

    const FWarriorComboNode* FindNode(FName Node) const { return Nodes.Find(Node); }
    const FWarriorComboNode* FindTransition(FName From, EWarriorComboInput Input, FName& OutTarget) const;
    bool ValidateGraph(TArray<FString>& OutErrors) const;
    bool CanExitToEvade(FName From, float ClipTime) const;
};
