#include "Combat/RogueCombat.h"
#include "Combat/VitalsComponent.h"
#include "Player/Inheritor.h"
#include "Run/ShardInventory.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "EngineUtils.h"

URogueCombat::URogueCombat()
{
    PrimaryComponentTick.bCanEverTick = true;
    Paths = {
        {EAscension::Assassin, TEXT("Assassin"), TEXT("Rush marks the target. Cut the marked foe to consume the mark for +28 damage."), 18.f},
        {EAscension::ShadowWeaver, TEXT("Shadow Weaver"), TEXT("Land a rush to unlock one immediate echo rush before its cooldown."), -42.f},
        {EAscension::Duelist, TEXT("Duelist"), TEXT("A perfect evade primes your next landed cut for +36 damage."), -57.f}
    };
}

void URogueCombat::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* TickFunction)
{
    Super::TickComponent(DeltaTime, TickType, TickFunction);
    if (!Wielder()->CanAct()) return;
    if (RushElapsed >= 0.f)
    {
        RushElapsed += DeltaTime;
        const float Alpha = FMath::Clamp(RushElapsed / .075f, 0.f, 1.f);
        FVector Next = FMath::Lerp(RushOrigin,RushDestination,FMath::InterpEaseOut(0.f,1.f,Alpha,2.f));
        Next.Z = Wielder()->GetActorLocation().Z;
        FHitResult Block;
        Wielder()->SetActorLocation(Next,true,&Block);
        if (Block.bBlockingHit || Alpha >= 1.f) RushElapsed = -1.f;
    }
    if (Now()>ChainUntil) ChainStep = 0;
    if (Now() <= ComboUntil) return;
    Combo = 0;
    LastScored = ERogueMove::None;
    Style = FMath::Max(0.f, Style - 12.f * DeltaTime);
}

void URogueCombat::Credit(ERogueMove Move)
{
    ComboUntil = Now() + 2.f;
    ++Combo;
    Style = FMath::Min(120.f, Style + (LastScored == Move ? 2.f : 15.f));
    LastScored = Move;
}

void URogueCombat::AttackPressed()
{
    if (Phase == EStrikePhase::Recovery) { BufferAttack(); return; }
    const bool bAir = Wielder()->GetCharacterMovement()->IsFalling();
    const bool bFinisher = ChainStep == 2;
    const float RankBonus = FMath::FloorToFloat(Style / 20.f);
    static constexpr EBladeMove Chain[] = {EBladeMove::QuickCut,EBladeMove::BackCut,EBladeMove::CrossFinish};
    const EBladeMove Motion = bAir ? EBladeMove::AirCut : Chain[ChainStep];
    if (!BeginSwing((bFinisher ? 23.f : 16.f)+RankBonus,.055f,bFinisher ? .19f : .12f,175.f,Motion)) return;
    ActiveMove = bAir ? ERogueMove::AirCut : ERogueMove::Cut;
    ChainStep = (ChainStep + 1) % 3;
    ChainUntil = Now()+.85f;
}

void URogueCombat::AlternatePressed()
{
    const bool bUseEcho = Now() < RushReady;
    if ((bUseEcho && !bEchoAvailable) || IsEvading()) return;
    auto* Player = Wielder();
    const FVector Origin = Player->GetActorLocation();
    const FVector Forward = Player->GetActorForwardVector();
    ASanctumFighter* Best = nullptr;
    float BestDistance = 510.f;
    for (TActorIterator<ASanctumFighter> It(GetWorld()); It; ++It)
    {
        if (It->Faction == Player->Faction || !It->Vitals->IsAlive()) continue;
        const FVector Delta = It->GetActorLocation() - Origin;
        if (FMath::Abs(Delta.Z) > 160.f || FVector::DotProduct(Forward, Delta.GetSafeNormal2D()) < .35f) continue;
        const float Distance = Delta.Size2D();
        if (Distance < BestDistance) { Best = *It; BestDistance = Distance; }
    }
    const FVector Direction = Best ? (Best->GetActorLocation()-Origin).GetSafeNormal2D() : Forward;
    const float Travel = Best ? FMath::Max(0.f, BestDistance-95.f) : 275.f;
    Cancel();
    Player->SetActorRotation(Direction.Rotation());
    RushOrigin = Origin;
    RushDestination = Origin + Direction * Travel;
    RushElapsed = 0.f;

    ActiveMove = ERogueMove::Rush;
    bEchoRush = bUseEcho;
    bEchoAvailable = false;
    RushReady = Now() + .80f;
    BeginSwing(18.f,.085f,.14f,175.f,EBladeMove::Lunge);
}

void URogueCombat::Cancel()
{
    RushElapsed = -1.f;
    Super::Cancel();
}

void URogueCombat::Technique()
{
    if (Now() < LiftReady || IsEvading() || Wielder()->GetCharacterMovement()->IsFalling()) return;
    Cancel();
    ActiveMove = ERogueMove::Lift;
    LiftReady = Now() + 1.25f;
    BeginSwing(19.f,.09f,.14f,180.f,EBladeMove::RisingCut);
}

float URogueCombat::StrikeDamage(ASanctumFighter* Target) const
{
    if (ActiveMove != ERogueMove::Cut && ActiveMove != ERogueMove::AirCut) return Damage;
    if (Marked.Get() == Target) return Damage + 28.f;
    return bRiposte ? Damage + 36.f : Damage;
}

void URogueCombat::OnStrikeHit(ASanctumFighter* Target)
{
    Credit(ActiveMove);
    if (ActiveMove == ERogueMove::Rush)
    {
        if (Path == EAscension::Assassin && Target->Vitals->IsAlive()) Marked = Target;
        if (Path == EAscension::ShadowWeaver && !bEchoRush) bEchoAvailable = true;
    }
    if (ActiveMove == ERogueMove::Cut || ActiveMove == ERogueMove::AirCut)
    {
        if (Marked.Get() == Target) Marked.Reset();
        bRiposte = false;
    }
    if (ActiveMove == ERogueMove::AirCut && Wielder()->Shards->Power(EShardGift::SkyStep) > 0.f)
        RushReady = Now();
    if (ActiveMove == ERogueMove::Lift && Target->LiftForCombo(595.f))
        Wielder()->LaunchCharacter(FVector::UpVector * 595.f, false, true);
    if (ActiveMove == ERogueMove::AirCut && Target->LiftForCombo(175.f))
        Wielder()->LaunchCharacter(FVector::UpVector * 175.f, false, true);
}

void URogueCombat::Evade()
{
    if (Now() < NextEvade) return;
    Cancel();
    auto* Player = Wielder();
    FVector Direction = Player->MovementIntent();
    if (Direction.IsNearlyZero()) Direction = Player->GetActorForwardVector();
    Player->SetActorRotation(Direction.Rotation());
    Dash(Direction,920.f,.20f,false);
    NextEvade = Now() + .48f;
    PerfectUntil = Now() + .12f;
}

float URogueCombat::Defend(float Amount, AActor* Source)
{
    if (IsEvading())
    {
        if (Now() < PerfectUntil)
        {
            Credit(ERogueMove::Evade);
            if (Path == EAscension::Duelist) bRiposte = true;
            PerfectUntil = -1.f;
            RushReady = 0.f;
        }
        return 0.f;
    }
    Style = FMath::Max(0.f, Style - 25.f);
    Combo = 0;
    ChainStep = 0;
    LastScored = ERogueMove::None;
    return Amount;
}

FString URogueCombat::Status() const
{
    static const TCHAR* Ranks[] = { TEXT("D"), TEXT("C"), TEXT("B"), TEXT("A"), TEXT("S"), TEXT("SS"), TEXT("SSS") };
    const int32 Rank = FMath::Clamp(FMath::FloorToInt(Style / 20.f), 0, 6);
    const TCHAR* Bonus = bRiposte ? TEXT("Riposte") : bEchoAvailable && Now() < RushReady ? TEXT("Echo ready") :
        Marked.IsValid() && Marked->Vitals->IsAlive() ? TEXT("Marked") : TEXT("");
    return FString::Printf(TEXT("Style  %s      %d hits      %s   %s"), Ranks[Rank], Combo,
        Wielder()->GetCharacterMovement()->IsFalling() ? TEXT("Air") : TEXT("Ground"), Bonus);
}
