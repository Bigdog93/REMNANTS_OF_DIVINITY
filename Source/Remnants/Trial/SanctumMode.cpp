#include "Trial/SanctumMode.h"
#include "Trial/SanctumHUD.h"
#include "Enemies/AshWarden.h"
#include "Player/Inheritor.h"
#include "Combat/VitalsComponent.h"
#include "Combat/TrialMelee.h"
#include "EngineUtils.h"
#include "Kismet/GameplayStatics.h"

ASanctumMode::ASanctumMode()
{
    DefaultPawnClass = AInheritor::StaticClass();
    HUDClass = ASanctumHUD::StaticClass();
}

void ASanctumMode::StartPlay()
{
    const FString Option = UGameplayStatics::ParseOption(OptionsString, TEXT("Seed"));
    Seed = Option.IsEmpty() ? int32(GetTypeHash(FGuid::NewGuid())) : FCString::Atoi(*Option);
    RewardStream.Initialize(Seed);
    for (TActorIterator<AAshWarden> It(GetWorld()); It; ++It) SpawnSites.Add(It->GetActorTransform());
    Total = SpawnSites.Num();
    Super::StartPlay();
    UE_LOG(LogTemp, Display, TEXT("FirstSanctum: seed %d, wave %d/%d, %d wardens"), Seed, Wave, WaveCount(), Total);
}

void ASanctumMode::WardenFell(AAshWarden* Warden)
{
    if (Result != ETrialResult::Active) return;
    auto* Player = Cast<AInheritor>(UGameplayStatics::GetPlayerPawn(this, 0));
    if (Player) Player->Vitals->Restore(Player->Shards->Power(EShardGift::Harvest));
    if (Keeper.Get() == Warden)
    {
        Keeper.Reset();
        if (Player && Player->Melee)
        {
            Player->Melee->Cancel();
            Result = ETrialResult::Ascension;
        }
        return;
    }
    if (++Fallen < Total) return;
    if (Wave == WaveCount()) { Result = ETrialResult::Cleared; return; }
    if (!ensure(Player && Player->Melee)) return;
    Offers = Player->Shards->Draw(Player->Melee, RewardStream);
    Player->Melee->Cancel();
    if (Offers.IsEmpty()) { AdvanceAfterReward(); return; }
    Result = ETrialResult::Reward;
}

void ASanctumMode::SelectReward(int32 Index)
{
    auto* Player = Cast<AInheritor>(UGameplayStatics::GetPlayerPawn(this, 0));
    if (Result == ETrialResult::Ascension)
    {
        if (Player && Player->Melee && Player->Melee->Ascend(Index)) StartNextWave();
        return;
    }
    if (Result != ETrialResult::Reward || !Offers.IsValidIndex(Index)) return;
    if (!Player || !Player->Shards->Absorb(Offers[Index], Player->Melee)) return;
    Offers.Reset();
    AdvanceAfterReward();
}

void ASanctumMode::AdvanceAfterReward()
{
    if (Wave+1 != FMath::Clamp(BossBeforeWave,2,WaveCount()))
    {
        StartNextWave();
        return;
    }
    SortSpawnSites();
    FTransform Site = SpawnSites[0];
    Site.AddToTranslation(FVector(0,0,18));
    Site.SetScale3D(FVector(1.18f));
    FActorSpawnParameters Params;
    Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;
    Keeper = GetWorld()->SpawnActor<ABellKeeper>(ABellKeeper::StaticClass(),Site,Params);
    if (!ensureMsgf(Keeper.IsValid(),TEXT("Could not spawn the Bell Keeper"))) { Result = ETrialResult::Defeated; return; }
    Result = ETrialResult::Active;
}

void ASanctumMode::SortSpawnSites()
{
    if (APawn* Player = UGameplayStatics::GetPlayerPawn(this,0))
    {
        const FVector From = Player->GetActorLocation();
        SpawnSites.Sort([From](const FTransform& A,const FTransform& B)
        {
            return FVector::DistSquared2D(From,A.GetLocation()) > FVector::DistSquared2D(From,B.GetLocation());
        });
    }
}

void ASanctumMode::StartNextWave()
{
    const FSanctumWave& Settings = Reinforcements[Wave-1];
    ++Wave;
    Fallen = Total = 0;
    Result = ETrialResult::Active;
    SortSpawnSites();
    for (int32 I=0; !SpawnSites.IsEmpty() && I<FMath::Clamp(Settings.Count,1,32); ++I)
    {
        const FTransform Site = SpawnSites[I % SpawnSites.Num()];
        auto* Warden = GetWorld()->SpawnActorDeferred<AAshWarden>(AAshWarden::StaticClass(), Site, nullptr, nullptr,
            ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn);
        if (!Warden) continue;
        Warden->Vitals->Maximum *= FMath::Clamp(Settings.HealthScale,.1f,10.f);
        Warden->Damage *= FMath::Clamp(Settings.DamageScale,.1f,10.f);
        Warden->FinishSpawning(Site);
        ++Total;
    }
    if (!ensureMsgf(Total > 0,TEXT("Wave has no available spawn sites"))) Result = ETrialResult::Cleared;
    UE_LOG(LogTemp, Display, TEXT("FirstSanctum: wave %d/%d, %d wardens"), Wave, WaveCount(), Total);
}
void ASanctumMode::Defeat() { if (Result == ETrialResult::Active) Result = ETrialResult::Defeated; }
void ASanctumMode::Retry()
{
    if (Result == ETrialResult::Cleared || Result == ETrialResult::Defeated)
        UGameplayStatics::OpenLevel(this, FName(*UGameplayStatics::GetCurrentLevelName(this)));
}
