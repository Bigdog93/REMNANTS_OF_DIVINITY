#pragma once

#include "Engine/DataAsset.h"
#include "Combat/TrialMelee.h"
#include "VocationDefinition.generated.h"

UCLASS(BlueprintType)
class REMNANTS_API UVocationDefinition : public UPrimaryDataAsset
{
    GENERATED_BODY()
public:
    UPROPERTY(EditAnywhere, BlueprintReadOnly) FText Title;
    UPROPERTY(EditAnywhere, BlueprintReadOnly) FText Summary;
    UPROPERTY(EditAnywhere, BlueprintReadOnly) FText Controls;
    UPROPERTY(EditAnywhere, BlueprintReadOnly) TSubclassOf<UTrialMelee> Discipline;
    UPROPERTY(EditAnywhere, BlueprintReadOnly) float WalkSpeed = 500.f;
    UPROPERTY(EditAnywhere, BlueprintReadOnly) float CameraDistance = 355.f;
    UPROPERTY(EditAnywhere, BlueprintReadOnly) float FieldOfView = 85.f;
    UPROPERTY(EditAnywhere, BlueprintReadOnly) float WeaponScale = 1.f;
};
