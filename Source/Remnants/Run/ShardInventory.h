#pragma once

#include "Components/ActorComponent.h"
#include "ShardInventory.generated.h"

class UTrialMelee;

UENUM()
enum class EShardGift : uint8 { Vitality, Harvest, WoundedPower, LongEdge, Reprisal, SkyStep };

USTRUCT()
struct FShardDefinition
{
    GENERATED_BODY()
    UPROPERTY() FName Id;
    UPROPERTY() FString Title;
    UPROPERTY() FString Detail;
    UPROPERTY() EShardGift Gift = EShardGift::Vitality;
    UPROPERTY() float Value = 0.f;
    UPROPERTY() int32 Weight = 1;
    UPROPERTY() int32 Limit = 1;
    UPROPERTY() TSubclassOf<UTrialMelee> RequiredDiscipline;
};

UCLASS(Config=Game)
class REMNANTS_API UShardInventory : public UActorComponent
{
    GENERATED_BODY()
public:
    TArray<FShardDefinition> Draw(const UTrialMelee* Style, FRandomStream& Stream) const;
    bool Absorb(const FShardDefinition& Choice, const UTrialMelee* Style);
    float Power(EShardGift Gift) const;
    int32 Count() const;
    FString Latest;
private:
    bool Eligible(const FShardDefinition& Entry, const UTrialMelee* Style) const;
    UPROPERTY(Config) TArray<FShardDefinition> Library;
    TMap<FName,int32> Stacks;
};
