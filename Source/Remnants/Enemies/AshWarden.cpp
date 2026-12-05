#include "Enemies/AshWarden.h"
#include "Combat/VitalsComponent.h"
#include "Player/Inheritor.h"
#include "Components/StaticMeshComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Trial/SanctumMode.h"
#include "UObject/ConstructorHelpers.h"

AAshWarden::AAshWarden()
{
    Faction = ESanctumFaction::Corrupted;
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Crown(TEXT("/Game/CombatRig/SM_KeeperHelm.SM_KeeperHelm"));
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Cloak(TEXT("/Game/CombatRig/SM_KeeperMantle.SM_KeeperMantle"));
    Helm->SetStaticMesh(Crown.Object);
    Mantle->SetStaticMesh(Cloak.Object);
    PrimaryActorTick.bCanEverTick = true;
    AutoPossessAI = EAutoPossessAI::Disabled;
    GetCharacterMovement()->bRunPhysicsWithNoController = true;
    GetCharacterMovement()->MaxWalkSpeed = 200.f;
    Vitals->Maximum = 96.f;
}

void AAshWarden::PrepareStrike()
{
    StrikeRadius = AttackRange;
    StrikePower = Damage;
    WindupDuration = TellSeconds;
}

ABellKeeper::ABellKeeper()
{
    Vitals->Maximum = 270.f;
    AttackRange = 205.f;
    Damage = 23.f;
    GetCharacterMovement()->MaxWalkSpeed = 175.f;
    Blade->SetRelativeScale3D(FVector(1.65f,1.6f,1.45f));
    for (int32 Side : {-1, 1})
    {
        auto* Fin = CreateDefaultSubobject<UStaticMeshComponent>(Side < 0 ? TEXT("WestSpire") : TEXT("EastSpire"));
        Fin->SetupAttachment(Armor);
        Fin->SetStaticMesh(Blade->GetStaticMesh());
        Fin->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Fin->SetRelativeLocation(FVector(-18.f, Side*21.f, 148.f));
        Fin->SetRelativeRotation(FRotator(62.f, Side*113.f, 0.f));
    }
}

void ABellKeeper::PrepareStrike()
{
    bBellSlam = !bBellSlam;
    StrikeRadius = bBellSlam ? 245.f : AttackRange;
    StrikePower = bBellSlam ? 31.f : Damage;
    FacingThreshold = bBellSlam ? -1.01f : -.20f;
    WindupDuration = bBellSlam ? 1.35f : .76f;
    Motion = bBellSlam ? EBladeMove::Bellfall : EBladeMove::Reap;
    StrikeRecovery = bBellSlam ? 1.30f : .85f;
}

void ABellKeeper::DamagePosture(float Amount)
{
    Super::DamagePosture(Amount * .55f);
}

void AAshWarden::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    auto* Player = Cast<AInheritor>(UGameplayStatics::GetPlayerPawn(this, 0));
    if (!Player || !Player->Melee || !Player->Vitals->IsAlive() || State == EWardenState::Fallen) return;
    if (State == EWardenState::Airborne && GetCharacterMovement()->IsFalling()) return;
    const FVector Offset = Player->GetActorLocation() - GetActorLocation();
    const FVector Toward = Offset.GetSafeNormal2D();
    if (State == EWardenState::Hunt)
    {
        SetActorRotation(Toward.Rotation());
        if (Offset.Size2D() > AttackRange * .86f)
        {
            AddMovementInput(Toward, 1.f, true);
            return;
        }
        GetCharacterMovement()->StopMovementImmediately();
        PrepareStrike();
        PlayStrike(Motion,WindupDuration,StrikeRecovery);
        State = EWardenState::Tell;
        Remaining = WindupDuration;
        return;
    }
    Remaining -= DeltaSeconds;
    if (Remaining > 0.f) return;
    if (State == EWardenState::Tell)
    {
        if (Offset.Size2D() <= StrikeRadius && FMath::Abs(Offset.Z) < 100.f &&
            FVector::DotProduct(Toward, GetActorForwardVector()) > FacingThreshold)
        {
            UGameplayStatics::ApplyDamage(Player, StrikePower, nullptr, this, nullptr);
            if (State != EWardenState::Tell) return;
        }

        State = EWardenState::Recover;
        Remaining = StrikeRecovery;
    }
    else
    {
        if (State == EWardenState::Broken) Posture = 100.f;
        State = EWardenState::Hunt;
        PoseBlade(-20.f);
    }
}

void AAshWarden::DamagePosture(float Amount)
{
    if (!Vitals->IsAlive() || IsPostureBroken()) return;
    Posture = FMath::Max(0.f, Posture - Amount);
    if (Posture > 0.f) return;
    GetCharacterMovement()->StopMovementImmediately();
    State = EWardenState::Broken;
    Remaining = 2.2f;
    PoseBlade(105.f);
}

bool AAshWarden::LiftForCombo(float Speed)
{
    if (!Vitals->IsAlive()) return false;
    if (IsPostureBroken()) Posture = 100.f;
    PoseBlade(-20.f);
    State = EWardenState::Airborne;
    Remaining = .25f;
    LaunchCharacter(FVector::UpVector * Speed, false, true);
    return true;
}

void AAshWarden::Fall()
{
    Super::Fall();
    State = EWardenState::Fallen;

    if (auto* Trial = GetWorld()->GetAuthGameMode<ASanctumMode>()) Trial->WardenFell(this);
    SetLifeSpan(2.5f);
}
