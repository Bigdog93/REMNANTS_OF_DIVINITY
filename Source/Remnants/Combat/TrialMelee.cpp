#include "Combat/TrialMelee.h"
#include "Combat/SanctumFighter.h"
#include "Combat/VitalsComponent.h"
#include "Run/ShardInventory.h"
#include "Player/Inheritor.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Engine/World.h"
#include "Engine/OverlapResult.h"
#include "Kismet/GameplayStatics.h"
#include "TimerManager.h"

AInheritor* UTrialMelee::Wielder() const { return CastChecked<AInheritor>(GetOwner()); }
float UTrialMelee::Now() const { return GetWorld()->GetTimeSeconds(); }
bool UTrialMelee::IsEvading() const { return Now() < EvadeUntil; }
float UTrialMelee::Defend(float Amount, AActor* Source) { return IsEvading() ? 0.f : Amount; }
FString UTrialMelee::Status() const { return FString(); }

const FAscensionChoice* UTrialMelee::CurrentPath() const
{
    return Paths.FindByPredicate([this](const FAscensionChoice& Choice) { return Choice.Path == Path; });
}

bool UTrialMelee::Ascend(int32 Index)
{
    if (Path != EAscension::None || !Paths.IsValidIndex(Index)) return false;
    Cancel();
    Path = Paths[Index].Path;
    RestBlade();
    return true;
}

void UTrialMelee::Dash(const FVector& Direction,float Speed,float Immunity,bool bRoll)
{
    EvadeUntil = Now() + Immunity;
    Wielder()->EvadePose(Direction,bRoll);
    PresentEvade(Direction);
    Wielder()->LaunchCharacter(Direction * Speed + FVector::UpVector * 90.f, true, false);
}

void UTrialMelee::Evade()
{
    if (Now() < NextEvade || Wielder()->GetCharacterMovement()->IsFalling()) return;
    Cancel();
    FVector Direction = Wielder()->GetLastMovementInputVector().GetSafeNormal2D();
    if (Direction.IsNearlyZero()) Direction = Wielder()->GetActorForwardVector();
    Dash(Direction,780.f,.22f,true);
    NextEvade = Now() + .65f;
}

void UTrialMelee::AttackPressed()
{
    if (Phase == EStrikePhase::Recovery) { BufferAttack(); return; }
    BeginSwing(Damage, Windup, Recovery, Reach);
}

bool UTrialMelee::BeginSwing(float Power,float Delay,float Rest,float Range,EBladeMove Motion,bool bManualImpact)
{
    auto* Fighter = Wielder();
    if (!Fighter->Vitals->IsAlive() || IsEvading() || Phase != EStrikePhase::Ready) return false;
    const float MissingHP = 1.f - Fighter->Vitals->Current / Fighter->Vitals->Maximum;
    Damage = Power * (1.f + Fighter->Shards->Power(EShardGift::WoundedPower) * MissingHP);
    Windup = Delay;
    Recovery = Rest;
    Reach = Range + Fighter->Shards->Power(EShardGift::LongEdge);
    Phase = EStrikePhase::Windup;
    Fighter->PlayStrike(Motion,Windup,Recovery);
    PresentStrike(Motion);
    if (!bManualImpact) GetWorld()->GetTimerManager().SetTimer(StrikeTimer, this, &UTrialMelee::Impact, FMath::Max(.01f, Windup));
    return true;
}

void UTrialMelee::Impact()
{
    auto* Fighter = CastChecked<ASanctumFighter>(GetOwner());
    const FVector Origin = Fighter->GetActorLocation();
    const FVector Forward = Fighter->GetActorForwardVector();
    TArray<FOverlapResult> Hits;
    FCollisionQueryParams Query(SCENE_QUERY_STAT(TrialMelee), false, Fighter);
    GetWorld()->OverlapMultiByObjectType(Hits, Origin, FQuat::Identity, FCollisionObjectQueryParams(ECC_Pawn),
        FCollisionShape::MakeSphere(FMath::Max(1.f, Reach)), Query);
    TSet<AActor*> Damaged;
    for (const FOverlapResult& Hit : Hits)
    {
        ASanctumFighter* Enemy = Cast<ASanctumFighter>(Hit.GetActor());
        if (!Enemy || Enemy->Faction == Fighter->Faction || !Enemy->Vitals->IsAlive() || Damaged.Contains(Enemy)) continue;
        const FVector Direction = (Enemy->GetActorLocation() - Origin).GetSafeNormal2D();
        if (FVector::DotProduct(Forward, Direction) < .30f) continue;
        Damaged.Add(Enemy);
        if (UGameplayStatics::ApplyDamage(Enemy, StrikeDamage(Enemy), Fighter->GetController(), Fighter, nullptr) > 0.f)
            OnStrikeHit(Enemy);
    }
    if (!Wielder()->CanAct()) { Cancel(); return; }

    Phase = EStrikePhase::Recovery;
    PresentImpact();
    GetWorld()->GetTimerManager().SetTimer(StrikeTimer, this, &UTrialMelee::Ready, FMath::Max(.01f, Recovery));
}

void UTrialMelee::Ready()
{
    const bool bStrikeAgain = bBuffered;
    UTrialMelee::Cancel();

    if (bStrikeAgain) { AttackPressed(); AttackReleased(); }
}

void UTrialMelee::RestBlade()
{
    const FAscensionChoice* Choice = CurrentPath();
    Wielder()->PoseBlade(Choice ? Choice->ReadyAngle : -20.f);
}

void UTrialMelee::Cancel()
{
    GetWorld()->GetTimerManager().ClearTimer(StrikeTimer);
    Phase = EStrikePhase::Ready;
    RestBlade();
    bBuffered = false;
    PresentCancel();
}
