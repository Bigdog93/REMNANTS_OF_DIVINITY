#pragma once

#include "GameFramework/GameModeBase.h"
#include "Run/ShardInventory.h"
#include "SanctumMode.generated.h"

UENUM(BlueprintType)
enum class ETrialResult : uint8 { Active, Cleared, Defeated, Reward, Ascension };

USTRUCT()
struct FSanctumWave
{
    GENERATED_BODY()
    UPROPERTY() int32 Count = 3;
    UPROPERTY() float HealthScale = 1.f;
    UPROPERTY() float DamageScale = 1.f;
};

UCLASS(Config=Game)
class REMNANTS_API ASanctumMode : public AGameModeBase
{
    GENERATED_BODY()
public:
    ASanctumMode();
    virtual void StartPlay() override;
    UPROPERTY(BlueprintReadOnly) int32 Total = 0;
    UPROPERTY(BlueprintReadOnly) int32 Fallen = 0;
    UPROPERTY(BlueprintReadOnly) ETrialResult Result = ETrialResult::Active;
    int32 Wave = 1;
    int32 Seed = 0;
    int32 WaveCount() const { return Reinforcements.Num() + 1; }
    TArray<FShardDefinition> Offers;
    TWeakObjectPtr<class ABellKeeper> Keeper;
    void WardenFell(class AAshWarden* Warden);
    void SelectReward(int32 Index);
    void Defeat();
    void Retry();
private:
    UPROPERTY(Config) TArray<FSanctumWave> Reinforcements;
    UPROPERTY(Config) int32 BossBeforeWave = 3;
    void AdvanceAfterReward();
    void SortSpawnSites();
    TArray<FTransform> SpawnSites;
    FRandomStream RewardStream;
    void StartNextWave();
};
