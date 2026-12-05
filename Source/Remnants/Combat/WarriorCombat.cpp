#include "Combat/WarriorCombat.h"
#include "Combat/WarriorPresentation.h"
#include "Combat/WarriorComboGraph.h"
#include "Animation/AnimSequence.h"
#include "Player/Inheritor.h"
#include "Run/ShardInventory.h"
#include "Kismet/GameplayStatics.h"
#include "GameFramework/CharacterMovementComponent.h"

#include "Combat/VitalsComponent.h"
#include "Components/StaticMeshComponent.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
// Preview geometry only: +X sword axis, guard-side and tip endpoints in centimetres.
constexpr float PreviewBladeBase = 22.f;
constexpr float PreviewBladeTip = 147.398f;
constexpr float PreviewBladeRadius = 2.f;
const FBladePose ShoulderCarry{{19,12,30},{126,-16,65},{-5,1,-12},12,1};
const FBladePose LoadBlade{{8,19,58},{155,-18,62},{-14,7,-22},35,1};
const FBladePose FullCharge{{2,19,72},{144,-12,72},{-18,8,-24},38,1};
const FBladePose GuardCarry{{29,0,24},{72,12,12},{-7,-1,-19},-9,1};
}

UWarriorCombat::UWarriorCombat()
{
    PrimaryComponentTick.bCanEverTick = true;
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Steel(TEXT("/Game/CombatRig/SM_OathGreatsword.SM_OathGreatsword"));
    Greatsword = Steel.Object;
    Paths = {
        {EAscension::Berserker, TEXT("Berserker"), TEXT("Heavy attacks spend 5 health for +18 damage. A hit restores 9 health."), -48.f},
        {EAscension::Guardian, TEXT("Guardian Knight"), TEXT("A perfect guard banks a ward that absorbs the next unguarded hit."), -64.f},
        {EAscension::SwordSaint, TEXT("Sword Saint"), TEXT("Release a heavy attack within 0.25s of full charge to halve its cost and recovery."), 5.f}
    };
}

void UWarriorCombat::Equip()
{
    Wielder()->Blade->SetStaticMesh(Greatsword);
    Wielder()->SetCarryPose(ShoulderCarry);
    const bool bPreview = FParse::Param(FCommandLine::Get(),TEXT("DarkWarriorPreview"));
    if (bUseDarkFantasyWarrior || bPreview)
    {
        auto* Candidate = NewObject<UWarriorPresentation>(this);
        if (Candidate->Equip(*Wielder(),bPreview)) Presentation = Candidate;
        else UE_LOG(LogTemp,Warning,TEXT("Dark Fantasy warrior presentation failed to equip"));
    }
}

void UWarriorCombat::UpdatePresentation(float DeltaTime)
{
    if (!Presentation) return;
    if (PreviewStarted >= 0.f) TickSweepPreview();
    else Presentation->Update(*Wielder(),*this,DeltaTime);
}

void UWarriorCombat::PresentStrike(EBladeMove Motion)
{
    if (Presentation) Presentation->Strike(Motion,Now());
}
void UWarriorCombat::PresentImpact()
{
    if (Presentation) Presentation->Impact(Now());
}
void UWarriorCombat::PresentCancel()
{
    PreviewStarted = -1.f;
    bPreviewWindowStarted = false;
    PreviewBlade.CloseWindow();
    ComboBuffer.Clear();
    ActivePreviewNode = QueuedPreviewNode = NAME_None;
    if (Presentation) Presentation->Cancel(*Wielder());
}
void UWarriorCombat::PresentEvade(const FVector& Direction)
{
    if (Presentation) Presentation->Evade(Direction,Now());
}
void UWarriorCombat::PresentDamage()
{
    if (Presentation) Presentation->Hit(Now());
}
float UWarriorCombat::GetChargeProgress() const { return (Now()-HoldStart)/FMath::Max(.01f,ChargeSeconds); }
float UWarriorCombat::GetGuardProgress() const { return (Now()-GuardStart)/.36f; }

bool UWarriorCombat::Pay(float Cost)
{
    if (Stamina < Cost) return false;
    Stamina -= Cost;
    RegenAfter = Now() + .65f;
    return true;
}

void UWarriorCombat::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* TickFunction)
{
    Super::TickComponent(DeltaTime, TickType, TickFunction);
    if (bCharging)
    {
        const float T = FMath::Clamp((Now()-HoldStart)/ChargeSeconds,0.f,1.f);
        Wielder()->SetCarryPose(FBladePose::Blend(LoadBlade,FullCharge,T));
    }
    if (Wielder()->CanAct() && !bCharging && !bGuarding && Now() >= RegenAfter)
        Stamina = FMath::Min(100.f, Stamina + 28.f * DeltaTime);
}

void UWarriorCombat::AttackPressed()
{
    if (bGuarding || IsEvading() || bCharging) return;
    if (PreviewStarted >= 0.f)
    {
        const auto* Graph = Presentation->GetSweepGraph();
        const auto* Node = Graph->FindNode(ActivePreviewNode);
        if (QueuedPreviewNode.IsNone()) ComboBuffer.Queue(*Graph,ActivePreviewNode,EWarriorComboInput::Basic,(Now()-PreviewStarted)*Node->AttackSpeed);
        return;
    }
    if (Phase == EStrikePhase::Recovery) { BufferAttack(); return; }
    if (Phase != EStrikePhase::Ready || Stamina < 10.f) return;
    bCharging = true;
    HoldStart = Now();
    Wielder()->PoseBlade(-20.f);
    Wielder()->SetCarryPose(LoadBlade);
}

void UWarriorCombat::AttackReleased()
{
    if (!bCharging) return;
    bCharging = false;
    Wielder()->SetCarryPose(ShoulderCarry);
    const float Held = Now()-HoldStart;
    const bool bPrecise = Path == EAscension::SwordSaint && Held >= ChargeSeconds && Held <= ChargeSeconds+.25f;
    const bool bHeavy = Held >= ChargeSeconds && Stamina >= (bPrecise ? 13.f : 26.f);
    const bool bCounter = Now() < CounterUntil;
    const bool bBlood = bHeavy && Path == EAscension::Berserker && Wielder()->Vitals->Current > 5.f;
    const bool bSwiftHeavy = bHeavy && bPrecise;
    const float Power = (bCounter ? 60.f : (bHeavy ? 46.f : 30.f)) + (bBlood ? 18.f : 0.f);
    const EBladeMove Motion = bHeavy ? EBladeMove::Overhead : bCounter ? EBladeMove::Reversal : EBladeMove::GreatSweep;
    const FWarriorComboNode* PreviewNode = Motion==EBladeMove::GreatSweep && Presentation ? Presentation->GetSweepNode() : nullptr;
    if (BeginSwing(Power*(PreviewNode ? PreviewNode->DamageMultiplier : 1.f),
        PreviewNode ? PreviewNode->HitWindow.Open/PreviewNode->AttackSpeed : (bHeavy ? .30f : .16f),
        PreviewNode ? PreviewNode->RecoveryDuration : (bSwiftHeavy ? .28f : (bHeavy ? .56f : .32f)),
        bHeavy ? 215.f : 180.f,Motion,PreviewNode != nullptr))
    {
        if (PreviewNode)
        {
            StartPreviewNode(Presentation->GetSweepGraph()->EntryNode);
        }
        bBloodSwing = bBlood;
        if (bBlood) Wielder()->Vitals->ReceiveDamage(5.f);
        Pay(bSwiftHeavy ? 13.f : (bHeavy ? 26.f : 10.f));
        PostureImpact = PreviewNode ? PreviewNode->StaggerPower : (bHeavy ? 82.f : 22.f);
        CounterUntil = -1.f;
    }
}

void UWarriorCombat::StartPreviewNode(FName Name)
{
    ActivePreviewNode = Name;
    QueuedPreviewNode = NAME_None;
    ComboBuffer.Clear();
    PreviewStarted = Now();
    PreviousClipTime = 0.f;
    bPreviewWindowStarted = false;
    PreviewBlade.BeginAttack();
}

void UWarriorCombat::TickSweepPreview()
{
    AInheritor& Player = *Wielder();
    if (!Player.CanAct()) { Cancel(); return; }
    const auto* Graph = Presentation->GetSweepGraph();
    const FWarriorComboNode& Node = *Graph->FindNode(ActivePreviewNode);
    auto& Animation = *CastChecked<UAnimSequence>(Node.Animation.Get());
    const FWarriorComboWindow& PreviewHitWindow = Node.HitWindow;
    const float Elapsed = Now()-PreviewStarted;
    const float Time = Elapsed*Node.AttackSpeed;
    const auto SampleDamage = [this,&Player,&Animation](float ClipTime)
    {
        Presentation->SampleSweepPreview(Player,Animation,ClipTime,false);
        const FTransform Weapon = Player.Blade->GetComponentTransform();
        TArray<FHitResult> Hits;
        PreviewBlade.Sample(*GetWorld(),Player,Weapon.TransformPosition(FVector(PreviewBladeBase,0,0)),
            Weapon.TransformPosition(FVector(PreviewBladeTip,0,0)),PreviewBladeRadius,Hits);
        for (const FHitResult& Hit : Hits)
        {
            if (PreviewStarted < 0.f || !Player.CanAct()) return;
            auto* Enemy = Cast<ASanctumFighter>(Hit.GetActor());
            if (!Enemy || Enemy->Faction == Player.Faction || !Enemy->Vitals->IsAlive() || !PreviewBlade.ClaimTarget(*Enemy)) continue;
            if (UGameplayStatics::ApplyDamage(Enemy,StrikeDamage(Enemy),Player.GetController(),&Player,nullptr)>0.f)
                OnStrikeHit(Enemy);
        }
    };
    if (Phase == EStrikePhase::Windup && Time >= PreviewHitWindow.Open)
    {
        if (!bPreviewWindowStarted)
        {
            bPreviewWindowStarted = true;
            SampleDamage(PreviewHitWindow.Open);
        }
        if (PreviewStarted < 0.f || !Player.CanAct()) { Cancel(); return; }
        if (Time > PreviewHitWindow.Open) SampleDamage(FMath::Min(Time,PreviewHitWindow.Close));
        if (PreviewStarted < 0.f || !Player.CanAct()) { Cancel(); return; }
        if (Time >= PreviewHitWindow.Close)
        {
            PreviewBlade.CloseWindow();
            Phase = EStrikePhase::Recovery;
        }
    }
    if (QueuedPreviewNode.IsNone()) QueuedPreviewNode = ComboBuffer.Consume(*Graph,ActivePreviewNode,PreviousClipTime,Time);
    PreviousClipTime = Time;
    if (Time >= Animation.GetPlayLength() && Elapsed >= PreviewHitWindow.Close/Node.AttackSpeed + Node.RecoveryDuration)
    {
        const FName Next = QueuedPreviewNode;
        const auto* NodeNext = Graph->FindNode(Next);
        if (NodeNext && Node.ExitWeaponPose == NodeNext->RequiredWeaponPose && Stamina >= 10.f)
        {
            Ready();
            if (BeginSwing(30.f*NodeNext->DamageMultiplier,NodeNext->HitWindow.Open/NodeNext->AttackSpeed,
                NodeNext->RecoveryDuration,180.f,EBladeMove::GreatSweep,true))
            {
                StartPreviewNode(Next);
                PostureImpact = NodeNext->StaggerPower;
                Pay(10.f);
                Presentation->SampleSweepPreview(Player,*CastChecked<UAnimSequence>(NodeNext->Animation.Get()),0.f,false);
            }
        }
        else Ready();
        return;
    }
    Presentation->SampleSweepPreview(Player,Animation,Time,PreviewHitWindow.Contains(Time));
}

void UWarriorCombat::AlternatePressed()
{
    if (Phase != EStrikePhase::Ready || bGuarding || IsEvading() || Stamina < 12.f) return;
    bCharging = false;
    Wielder()->SetCarryPose(GuardCarry);
    bGuarding = true;
    GuardStart = Now();
    Wielder()->PoseBlade(-20.f);
}

void UWarriorCombat::AlternateReleased()
{
    if (!bGuarding) return;
    bGuarding = false;
    Wielder()->SetCarryPose(ShoulderCarry);
    RestBlade();
}

float UWarriorCombat::Defend(float Amount, AActor* Source)
{
    if (IsEvading()) return 0.f;
    if (!bGuarding && bWard)
    {
        bWard = false;
        return 0.f;
    }
    if (!bGuarding || !Source) return Amount;
    const FVector ToSource = (Source->GetActorLocation() - Wielder()->GetActorLocation()).GetSafeNormal2D();
    if (FVector::DotProduct(ToSource, Wielder()->GetActorForwardVector()) < .35f) return Amount;
    const bool bParry = Now() - GuardStart <= .2f;
    if (!Pay(bParry ? 4.f : 12.f)) { AlternateReleased(); return Amount; }
    Resolve = FMath::Min(100.f, Resolve + (bParry ? 30.f : 9.f));
    if (bParry)
    {
        CounterUntil = Now() + 1.4f;
        if (Path == EAscension::Guardian) bWard = true;
        if (auto* Enemy = Cast<ASanctumFighter>(Source))
        {
            Enemy->DamagePosture(100.f);
            const float Reprisal = Wielder()->Shards->Power(EShardGift::Reprisal);
            if (Reprisal > 0.f) UGameplayStatics::ApplyDamage(Enemy, Reprisal, Wielder()->GetController(), Wielder(), nullptr);
        }
    }
    return 0.f;
}

void UWarriorCombat::OnStrikeHit(ASanctumFighter* Target)
{
    if (bBloodSwing)
    {
        Wielder()->Vitals->Restore(9.f);
        bBloodSwing = false;
    }
    Target->DamagePosture(PostureImpact);
    Resolve = FMath::Min(100.f, Resolve + 7.f);
}

void UWarriorCombat::Technique()
{
    if (bCharging || Resolve < 25.f || Phase != EStrikePhase::Ready) return;
    AlternateReleased();
    if (BeginSwing(62.f,.23f,.65f,235.f,EBladeMove::Reversal))
    {
        bBloodSwing = false;
        Resolve -= 25.f;
        PostureImpact = 100.f;
    }
}

void UWarriorCombat::Evade()
{
    if (Now() < NextEvade || Stamina < 20.f || Wielder()->GetCharacterMovement()->IsFalling()) return;
    if (PreviewStarted >= 0.f)
    {
        const UWarriorComboGraph* Graph = Presentation->GetSweepGraph();
        const float ClipTime = (Now()-PreviewStarted)*Graph->FindNode(ActivePreviewNode)->AttackSpeed;
        if (!Graph->CanExitToEvade(ActivePreviewNode,ClipTime)) return;
        // Input can run before presentation in this frame. Resolve the last damage sample first.
        TickSweepPreview();
        if (PreviewStarted < 0.f || !Wielder()->CanAct()) return;
    }
    else if (Phase == EStrikePhase::Windup) return;
    Pay(20.f);
    Super::Evade();
}

void UWarriorCombat::Cancel()
{
    bGuarding = false;
    bCharging = false;
    Wielder()->SetCarryPose(ShoulderCarry);
    Super::Cancel();
}

float UWarriorCombat::MovementScale() const
{
    if (PreviewStarted >= 0.f)
    {
        const auto Policy = Presentation->GetSweepGraph()->FindNode(ActivePreviewNode)->MovementPolicy;
        if (Policy == EWarriorComboMovement::Locked) return 0.f;
        if (Policy == EWarriorComboMovement::Free) return 1.f;
    }
    if (Phase == EStrikePhase::Windup) return .12f;
    if (bCharging || bGuarding) return .38f;
    return Phase == EStrikePhase::Recovery ? .55f : 1.f;
}

FString UWarriorCombat::Status() const
{
    const TCHAR* State = bGuarding ? TEXT("Guard") : bCharging ?
        (Now()-HoldStart < ChargeSeconds ? TEXT("Drawing back") :
        Path == EAscension::SwordSaint && Now()-HoldStart <= ChargeSeconds+.25f ? TEXT("Release now") : TEXT("Heavy ready")) :
        Now() < CounterUntil ? TEXT("Counter ready") : bWard ? TEXT("Ward ready") : TEXT("");
    return FString::Printf(TEXT("Stamina %d    Resolve %d    %s"), FMath::RoundToInt(Stamina), FMath::RoundToInt(Resolve), State);
}
