#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "Combat/TrialMelee.h"
#include "Combat/BladeWake.h"
#include "Animation/AnimSingleNodeInstance.h"
#include "Animation/AnimSequence.h"
#include "Components/SkeletalMeshComponent.h"
#include "Combat/WarriorCombat.h"
#include "Combat/RogueCombat.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "UnrealClient.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/BoxComponent.h"
#include "GameFramework/SpringArmComponent.h"
#include "Misc/Paths.h"
#include "Combat/VitalsComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Enemies/AshWarden.h"
#include "EnhancedPlayerInput.h"
#include "EnhancedActionKeyMapping.h"
#include "Engine/Engine.h"
#include "EngineUtils.h"
#include "InputKeyEventArgs.h"
#include "Kismet/GameplayStatics.h"
#include "Player/Inheritor.h"
#include "Trial/SanctumMode.h"

namespace
{
UWorld* GameWorld()
{
    for (const FWorldContext& Context : GEngine->GetWorldContexts())
        if (Context.WorldType == EWorldType::Game) return Context.World();
    return nullptr;
}

void SendKey(APlayerController* PC, FKey Key, EInputEvent Event)
{
    PC->InputKey(FInputKeyEventArgs(nullptr, FInputDeviceId::CreateFromInternalId(0),
        Key, Event, FPlatformTime::Cycles64()));
}

class FExerciseSanctum : public IAutomationLatentCommand
{
public:
    explicit FExerciseSanctum(FAutomationTestBase* InTest, bool bInRogue = false) : Test(InTest), bRogue(bInRogue) {}

    virtual bool Update() override
    {
        UWorld* World = GameWorld();
        if (FPlatformTime::Seconds() > Deadline)
        {
            Test->AddError(FString::Printf(TEXT("Timed out in trial step %d"), int32(Step)));
            return true;
        }
        if (!World) return false;
        auto* Trial = World->GetAuthGameMode<ASanctumMode>();
        auto* PC = World->GetFirstPlayerController();
        auto* Player = PC ? Cast<AInheritor>(PC->GetPawn()) : nullptr;
        if (!Trial || !Player) return false;
        switch (Step)
        {
        case EStep::Fresh:
            OldTrial = Trial;
            UGameplayStatics::OpenLevel(World, TEXT("/Game/Maps/FirstSanctum"));
            Step = EStep::Input;
            break;
        case EStep::Input:
        {
            if (OldTrial.Get() == Trial || World->GetTimeSeconds() < .4f) break;
            Test->TestEqual(TEXT("Three placed wardens"), Trial->Total, 3);
            Test->TestTrue(TEXT("Player stands on the authored floor after spawn"),
                Player->GetCharacterMovement()->IsMovingOnGround() && Player->GetActorLocation().Z > 85.f);
            for (TActorIterator<AAshWarden> It(World); It; ++It)
                Test->TestTrue(TEXT("Warden stands on the authored floor"), It->GetCharacterMovement()->IsMovingOnGround());
            Test->TestTrue(TEXT("Armour asset"), Player->Armor->GetStaticMesh() != nullptr);
            Test->TestTrue(TEXT("Sword asset"), Player->Blade->GetStaticMesh() != nullptr);
            Test->TestTrue(TEXT("Helmet crown is human scale measured from boot soles"),
                FMath::IsNearlyEqual(Player->Helm->GetStaticMesh()->GetBoundingBox().Max.Z+153.,191.,5.));
            Test->TestEqual(TEXT("Weapon follows the solved wrist"),
                Player->Blade->GetAttachParent()->GetFName(), FName(TEXT("SwordHand")));
            auto* Input = Cast<UEnhancedPlayerInput>(PC->PlayerInput);
            if (!Test->TestNotNull(TEXT("Enhanced Input active"), Input)) return true;
            TSet<FKey> Keys;
            for (const auto& Binding : Input->GetEnhancedActionMappingsView()) Keys.Add(Binding.Key);
            Test->TestTrue(TEXT("Keyboard and pad movement mapped"), Keys.Contains(EKeys::W) && Keys.Contains(EKeys::Gamepad_LeftY));
            Test->TestTrue(TEXT("Mouse and pad attacks mapped"), Keys.Contains(EKeys::LeftMouseButton) && Keys.Contains(EKeys::Gamepad_RightShoulder));
            Test->TestNull(TEXT("Arrival waits for a vocation"), Player->Melee.Get());
            SendKey(PC, bRogue ? EKeys::Two : EKeys::One, IE_Pressed);
            Step = EStep::Selected;
            break;
        }
        case EStep::Selected:
        {
            if (!Player->Melee) break;
            SendKey(PC, bRogue ? EKeys::Two : EKeys::One, IE_Released);
            StartPosition = Player->GetActorLocation();
            SendKey(PC, EKeys::W, IE_Pressed);
            NextInput = World->GetTimeSeconds() + .35f;
            Step = EStep::Move;
            break;
        }
        case EStep::Move:
            if (World->GetTimeSeconds() < NextInput) break;
            SendKey(PC, EKeys::W, IE_Released);
            Test->TestTrue(TEXT("W moves the possessed character"), FVector::Dist2D(StartPosition, Player->GetActorLocation()) > 30);
            Step = EStep::Die;
            break;
        case EStep::Die:
            for (TActorIterator<AAshWarden> It(World); It; ++It)
            {
                if (It->State != EWardenState::Tell) continue;
                if (!bSawTell) TellTime = World->GetTimeSeconds();
                bSawTell = true;
                if (!bCapturedTell && World->GetTimeSeconds()-TellTime > .23f &&
                    FParse::Param(FCommandLine::Get(), TEXT("SanctumShots")))
                {
                    FScreenshotRequest::RequestScreenshot(TEXT("WardenWindup"), false, false);
                    bCapturedTell = true;
                }
            }
            if (Trial->Result != ETrialResult::Defeated) break;
            Test->TestTrue(TEXT("Enemy telegraphs before defeat"), bSawTell);
            Test->TestEqual(TEXT("Health clamped at death"), Player->Vitals->Current, 0.f);
            OldTrial = Trial;
            SendKey(PC, EKeys::R, IE_Pressed);
            Step = EStep::Duel;
            break;
        case EStep::Duel:
            if (OldTrial.Get() == Trial || World->GetTimeSeconds() < .35f) break;
            if (!bCheckedRestart)
            {
                Test->TestEqual(TEXT("Retry restores HP"), Player->Vitals->Current, Player->Vitals->Maximum);
                Test->TestEqual(TEXT("Retry clears tally"), Trial->Fallen, 0);
                Test->TestNull(TEXT("Retry offers class selection again"), Player->Melee.Get());
                SendKey(PC, bRogue ? EKeys::Gamepad_DPad_Right : EKeys::Gamepad_DPad_Left, IE_Pressed);
                bCheckedRestart = true;
                break;
            }
            if (!Player->Melee) break;
            if (bRelease)
            {
                SendKey(PC, EKeys::Gamepad_RightShoulder, IE_Released);
                bRelease = false;
                break;
            }
            if (Trial->Result == ETrialResult::Reward)
            {
                Test->TestEqual(TEXT("Three distinct candidates"), Trial->Offers.Num(), 3);
                TSet<FName> Ids;
                for (const auto& Offer : Trial->Offers)
                {
                    Ids.Add(Offer.Id);
                    Test->TestTrue(TEXT("Class can use offer"), !Offer.RequiredDiscipline || Player->Melee->IsA(Offer.RequiredDiscipline));
                }
                Test->TestEqual(TEXT("Offers have unique IDs"), Ids.Num(), 3);
                if (FParse::Param(FCommandLine::Get(), TEXT("SanctumShots")))
                    FScreenshotRequest::RequestScreenshot(TEXT("SanctumShards"), false, false);
                RewardKey = bRogue ? EKeys::Gamepad_DPad_Down : EKeys::Two;
                Step = EStep::PressReward;
                break;
            }
            if (Trial->Result == ETrialResult::Ascension)
            {
                Test->TestTrue(TEXT("Boss showed sweep and bellfall"), bSawSlam && bSawSweep);
                Test->TestEqual(TEXT("Three paths for this discipline"), Player->Melee->Ascensions().Num(), 3);
                Player->Choose(3);
                Test->TestTrue(TEXT("Invalid choice keeps intermission"), Trial->Result == ETrialResult::Ascension);
                SavedShards = Player->Shards->Count();
                SavedHealth = Player->Vitals->Current;
                if (FParse::Param(FCommandLine::Get(),TEXT("SanctumShots")))
                    FScreenshotRequest::RequestScreenshot(bRogue ? TEXT("RogueAscension") : TEXT("WarriorAscension"),false,false);
                Step = EStep::PressAscension;
                break;
            }
            if (Trial->Result == ETrialResult::Cleared)
            {
                Test->TestEqual(TEXT("Completed all waves"), Trial->Wave, Trial->WaveCount());
                Test->TestEqual(TEXT("One gift per intermission"), Player->Shards->Count(), Trial->Wave-1);
                Test->TestEqual(TEXT("All wardens defeated"), Trial->Fallen, Trial->Total);
                Test->TestNotNull(TEXT("Final wave fought with inherited path"), Player->Melee->CurrentPath());
                OldTrial = Trial;
                SendKey(PC, EKeys::Gamepad_Special_Right, IE_Pressed);
                Step = EStep::Return;
                break;
            }
            if (!Test->TestTrue(TEXT("Duel stays active until the wave is clear"), Trial->Result == ETrialResult::Active)) return true;
            if (auto* Boss = Trial->Keeper.Get())
            {
                if (Boss->State == EWardenState::Tell)
                {
                    if (Boss->bBellSlam && !bSawSlam) BossShotAt = World->GetTimeSeconds()+.48f;
                    if (!bBossShot && Boss->bBellSlam && World->GetTimeSeconds() >= BossShotAt &&
                        FParse::Param(FCommandLine::Get(),TEXT("SanctumShots")))
                    {
                        FScreenshotRequest::RequestScreenshot(TEXT("BellKeeper"),false,false);
                        bBossShot = true;
                    }
                    bSawSlam |= Boss->bBellSlam;
                    bSawSweep |= !Boss->bBellSlam;
                    if (Boss->bBellSlam)
                    {
                        const FRotator Look = (-Boss->GetActorForwardVector()).Rotation();
                        Player->SetActorLocationAndRotation(Boss->GetActorLocation()+Boss->GetActorForwardVector()*325.f,Look);
                        PC->SetControlRotation(Look);
                        break;
                    }
                }
                if (!bSawSweep)
                {
                    if (Boss->State == EWardenState::Hunt)
                        Player->SetActorLocation(Boss->GetActorLocation()-Boss->GetActorForwardVector()*135.f);
                    break;
                }
            }
            // Move out of a committed tell like a circling player. Other wardens keep their AI.
            for (TActorIterator<AAshWarden> It(World); It; ++It)
            {
                if (It->State != EWardenState::Tell) continue;
                const FVector Offset = Player->GetActorLocation() - It->GetActorLocation();
                if (Offset.Size2D() > 150.f || FVector::DotProduct(Offset.GetSafeNormal2D(),It->GetActorForwardVector()) < .5f) continue;
                Player->SetActorLocationAndRotation(It->GetActorLocation()-It->GetActorForwardVector()*115.f,
                    It->GetActorRotation(),false,nullptr,ETeleportType::TeleportPhysics);
                break;
            }
            if (Player->Melee->Phase != EStrikePhase::Ready) break;
            for (TActorIterator<AAshWarden> It(World); It; ++It)
            {
                if (!It->Vitals->IsAlive()) continue;
                // Fix initial distance so this checks the real hit window independently of path selection.
                Player->SetActorLocationAndRotation(It->GetActorLocation()-It->GetActorForwardVector()*115.f,
                    It->GetActorRotation(), false, nullptr, ETeleportType::TeleportPhysics);
                SendKey(PC, EKeys::Gamepad_RightShoulder, IE_Pressed);
                bRelease = true;
                break;
            }
            break;
        case EStep::PressAscension:
            RewardKey = bRogue ? EKeys::Gamepad_DPad_Left : EKeys::Three;
            SendKey(PC,RewardKey,IE_Pressed);
            Step = EStep::Ascended;
            break;
        case EStep::Ascended:
            if (Trial->Result == ETrialResult::Ascension) break;
            SendKey(PC,RewardKey,IE_Released);
            if (!Test->TestNotNull(TEXT("Ascension selected"),Player->Melee->CurrentPath())) return true;
            Test->TestTrue(TEXT("Expected discipline branch"),Player->Melee->CurrentPath()->Path ==
                (bRogue ? EAscension::Assassin : EAscension::SwordSaint));
            Test->TestFalse(TEXT("Repeat ascension rejected"),Player->Melee->Ascend(1));
            Test->TestEqual(TEXT("Ascension preserves shards"),Player->Shards->Count(),SavedShards);
            Test->TestEqual(TEXT("Ascension preserves health"),Player->Vitals->Current,SavedHealth);
            Step = EStep::Duel;
            break;
        case EStep::PressReward:
            SendKey(PC, RewardKey, IE_Pressed);
            Step = EStep::RewardChosen;
            break;
        case EStep::RewardChosen:
            if (Trial->Result == ETrialResult::Reward) break;
            SendKey(PC, RewardKey, IE_Released);
            Test->TestEqual(TEXT("Only one absorption per transition"), Player->Shards->Count(),
                Trial->Keeper.IsValid() ? Trial->Wave : Trial->Wave-1);
            Step = EStep::Duel;
            break;
        case EStep::Return:
            if (OldTrial.Get() == Trial || World->GetTimeSeconds() < .2f) break;
            Test->TestTrue(TEXT("Pad retry returns to active trial"), Trial->Result == ETrialResult::Active && Trial->Fallen == 0 && Trial->Total == 3);
            Test->TestEqual(TEXT("Retry resets inventory"), Player->Shards->Count(), 0);
            Test->TestEqual(TEXT("Retry resets wave"), Trial->Wave, 1);
            return true;
        }
        return false;
    }
private:
    FKey RewardKey;
    enum class EStep { Fresh, Input, Selected, Move, Die, Duel, PressReward, RewardChosen, PressAscension, Ascended, Return };
    bool bSawSlam = false;
    bool bSawSweep = false;
    bool bBossShot = false;
    float BossShotAt = 0.f;
    int32 SavedShards = 0;
    float SavedHealth = 0.f;
    EStep Step = EStep::Fresh;
    FAutomationTestBase* Test;
    TWeakObjectPtr<ASanctumMode> OldTrial;
    bool bRogue;
    FVector StartPosition = FVector::ZeroVector;
    double Deadline = FPlatformTime::Seconds() + 115.;
    float NextInput = 0.f;
    bool bCheckedRestart = false;
    bool bSawTell = false;
    bool bCapturedTell = false;
    float TellTime = 0.f;
    bool bRelease = false;
};
}

namespace
{
// Both disciplines use the same authored warden. Freeze its decisions so timed defensive
// windows and hit amounts can be asserted without depending on AI update order.
class FCheckDiscipline : public IAutomationLatentCommand
{
public:
    FCheckDiscipline(FAutomationTestBase* InTest, bool bInRogue) : Test(InTest), bRogue(bInRogue) {}
    virtual bool Update() override
    {
        if (FPlatformTime::Seconds() > Deadline)
        {
            Test->AddError(FString::Printf(TEXT("Discipline step %d timed out"), Step));
            return true;
        }
        UWorld* World = GameWorld();
        if (!World) return false;
        auto* PC = World->GetFirstPlayerController();
        auto* P = PC ? Cast<AInheritor>(PC->GetPawn()) : nullptr;
        if (!P) return false;
        if (Step == 0)
        {
            OldPawn = P;
            UGameplayStatics::OpenLevel(World, TEXT("/Game/Maps/FirstSanctum"));
            ++Step;
            return false;
        }
        const float Time = World->GetTimeSeconds();
        if (OldPawn.Get() == P || Time < Next) return false;
        if (Step == 1)
        {
            for (TActorIterator<AAshWarden> It(World); It; ++It)
            {
                It->SetActorTickEnabled(false);
                if (!Target.IsValid()) Target = *It;
            }
            if (!Test->TestNotNull(TEXT("Authored target"), Target.Get())) return true;
            Place(P, bRogue ? 340.f : 120.f);
            SendKey(PC, bRogue ? EKeys::Gamepad_DPad_Right : EKeys::One, IE_Pressed);
            ++Step;
            Next = Time + .05f;
            return false;
        }
        auto* W = Cast<UWarriorCombat>(P->Melee);
        auto* R = Cast<URogueCombat>(P->Melee);
        if (!Test->TestTrue(TEXT("Selected the expected combat component"), bRogue ? R != nullptr : W != nullptr)) return true;
        float Delay = .055f;
        if (bRogue)
        {
            switch (Step)
            {
            case 2:
                Start = P->GetActorLocation();
                SendKey(PC, EKeys::Gamepad_LeftShoulder, IE_Pressed);
                Delay = .13f;
                break;
            case 3:
                Test->TestTrue(TEXT("Rush closes the gap and hits"), FVector::Dist2D(Start, P->GetActorLocation()) > 175.f && R->Combo == 1);
                SendKey(PC, EKeys::Gamepad_FaceButton_Top, IE_Pressed);
                Delay = .13f;
                break;
            case 4:
                Test->TestTrue(TEXT("Launcher interrupts recovery and lifts both characters"),
                    P->GetCharacterMovement()->IsFalling() && Target->State == EWardenState::Airborne && R->Combo == 2);
                // Buffer an air attack during launcher recovery.
                SendKey(PC, EKeys::Gamepad_RightShoulder, IE_Pressed);
                Delay = .28f;
                break;
            case 5:
                Test->TestTrue(TEXT("Air follow-up earns variety and rank"), R->Combo == 3 && R->Style >= 40.f);
                SendKey(PC, EKeys::Gamepad_FaceButton_Bottom, IE_Pressed);
                break;
            case 6:
                Test->TestTrue(TEXT("Air evade is available"), R->IsEvading());
                UGameplayStatics::ApplyDamage(P, 18.f, nullptr, Target.Get(), nullptr);
                Test->TestTrue(TEXT("Perfect evade protects and credits style"), P->Vitals->Current == 100.f && R->Combo == 4);
                if (FParse::Param(FCommandLine::Get(), TEXT("SanctumShots")))
                    FScreenshotRequest::RequestScreenshot(TEXT("RogueCombat"), false, false);
                Delay = .28f;
                break;
            case 7:
                UGameplayStatics::ApplyDamage(P, 18.f, nullptr, Target.Get(), nullptr);
                Test->TestTrue(TEXT("Unprotected hit breaks combo"), P->Vitals->Current == 82.f && R->Combo == 0);
                return true;
            }
        }
        else
        {
            switch (Step)
            {
            case 2:
                SendKey(PC, EKeys::RightMouseButton, IE_Pressed);
                break;
            case 3:
                UGameplayStatics::ApplyDamage(P, 18.f, nullptr, Target.Get(), nullptr);
                Test->TestTrue(TEXT("Timed guard breaks posture and grants resolve"),
                    W->bGuarding && Target->IsPostureBroken() && W->Resolve == 30.f && P->Vitals->Current == 100.f);
                Delay = .25f;
                break;
            case 4:
                UGameplayStatics::ApplyDamage(P, 18.f, nullptr, Target.Get(), nullptr);
                Test->TestTrue(TEXT("Sustained guard spends stamina"), W->Resolve == 39.f && W->Stamina == 84.f);
                if (FParse::Param(FCommandLine::Get(), TEXT("SanctumShots")))
                    FScreenshotRequest::RequestScreenshot(TEXT("WarriorCombat"), false, false);
                SendKey(PC, EKeys::RightMouseButton, IE_Released);
                break;
            case 5:
                SendKey(PC, EKeys::F, IE_Pressed);
                Delay = .30f;
                break;
            case 6:
                Test->TestTrue(TEXT("Resolve technique spends meter and hits"), W->Resolve == 21.f && Target->Vitals->Current == 34.f);
                Delay = 1.35f;
                break;
            case 7:
                SendKey(PC, EKeys::LeftMouseButton, IE_Pressed);
                Delay = .65f;
                break;
            case 8:
                Test->TestTrue(TEXT("Holding primary charges without striking"), W->bCharging && Target->Vitals->Current == 34.f);
                SendKey(PC, EKeys::LeftMouseButton, IE_Released);
                break;
            case 9:
                Test->TestTrue(TEXT("Release commits a heavy attack"), W->Phase == EStrikePhase::Windup && W->Damage == 46.f);
                SendKey(PC, EKeys::SpaceBar, IE_Pressed);
                break;
            case 10:
                Test->TestFalse(TEXT("Heavy windup cannot roll cancel"), W->IsEvading());
                SendKey(PC, EKeys::SpaceBar, IE_Released);
                Delay = .26f;
                break;
            case 11:
                Test->TestFalse(TEXT("Heavy impact defeats target"), Target->Vitals->IsAlive());
                SendKey(PC, EKeys::SpaceBar, IE_Pressed);
                break;
            case 12:
                Test->TestTrue(TEXT("Recovery can roll cancel"), W->IsEvading() && W->Phase == EStrikePhase::Ready);
                return true;
            }
        }
        ++Step;
        Next = Time + Delay;
        return false;
    }
private:
    void Place(AInheritor* P, float Gap)
    {
        P->SetActorLocationAndRotation(Target->GetActorLocation()-FVector(Gap,0,0), FRotator::ZeroRotator,
            false,nullptr,ETeleportType::TeleportPhysics);
    }
    FAutomationTestBase* Test;
    bool bRogue;
    int32 Step = 0;
    float Next = .35f;
    double Deadline = FPlatformTime::Seconds() + 20.;
    FVector Start = FVector::ZeroVector;
    TWeakObjectPtr<AInheritor> OldPawn;
    TWeakObjectPtr<AAshWarden> Target;
};
}

namespace
{
class FCameraOrbitCheck : public IAutomationLatentCommand
{
public:
    explicit FCameraOrbitCheck(FAutomationTestBase* InTest) : Test(InTest) {}
    bool Update() override
    {
        UWorld* World = GameWorld();
        if (!World || !World->GetFirstPlayerController()) return false;
        auto* PC = World->GetFirstPlayerController();
        if (!PC->GetPawn() || World->GetTimeSeconds() < .4f) return false;
        auto Axis = [&](FKey Key,float Delta)
        {
            PC->InputKey(FInputKeyEventArgs(nullptr,FInputDeviceId::CreateFromInternalId(0),Key,
                Delta,World->GetDeltaSeconds(),1,FPlatformTime::Cycles64()));
        };
        if (Frame>=14 && Frame<44) Axis(EKeys::MouseY,20000);
        if (Frame>=46 && Frame<100) Axis(EKeys::MouseY,-20000);
        switch (Frame++)
        {
        case 0:
            PC->SetControlRotation(FRotator::ZeroRotator);
            Axis(EKeys::MouseX,100);
            break;
        case 2:
            MouseYaw = FRotator::NormalizeAxis(PC->GetControlRotation().Yaw);
            Axis(EKeys::MouseX,-100);
            break;
        case 4:
            Test->TestTrue(TEXT("Opposite mouse sweeps cancel"),FMath::Abs(FRotator::NormalizeAxis(PC->GetControlRotation().Yaw)) < .5f);
            Axis(EKeys::MouseY,20000);
            break;
        case 6:
            Pitch = FRotator::NormalizeAxis(PC->GetControlRotation().Pitch);
            PC->SetControlRotation(FRotator::ZeroRotator);
            Axis(EKeys::Gamepad_RightX,1.f);
            break;
        case 7:
            StickRate = FRotator::NormalizeAxis(PC->GetControlRotation().Yaw)/World->GetDeltaSeconds();
            Axis(EKeys::Gamepad_RightX,0);
            break;
        case 9:
            RestYaw = PC->GetControlRotation().Yaw;
            Axis(EKeys::Gamepad_RightX,.08f);
            break;
        case 13:
            Axis(EKeys::Gamepad_RightX,0);
            Test->TestTrue(TEXT("Deadzone holds at rest"),FMath::Abs(FRotator::NormalizeAxis(PC->GetControlRotation().Yaw-RestYaw)) < .1f);
            Test->AddInfo(FString::Printf(TEXT("100 mouse counts %.2f deg, vertical spike %.2f deg, stick %.2f deg/s"),MouseYaw,Pitch,StickRate));
            Test->TestTrue(TEXT("A horizontal sweep has bounded sensitivity"),MouseYaw>0.f && MouseYaw<=8.1f);
            Test->TestTrue(TEXT("An extreme sample cannot wrap pitch"),FMath::Abs(Pitch)<=16.1f);
            Test->TestTrue(TEXT("Stick rotation uses its configured rate"),StickRate>105.f && StickRate<146.f);
            break;
        case 45:
            Test->TestTrue(TEXT("Upward orbit stops below the pole"),FMath::IsNearlyEqual(FRotator::NormalizeAxis(PC->GetControlRotation().Pitch),38.f,.2f));
            break;
        case 101:
            Test->TestTrue(TEXT("Downward orbit stops above the pole"),FMath::IsNearlyEqual(FRotator::NormalizeAxis(PC->GetControlRotation().Pitch),-50.f,.2f));
            Test->TestTrue(TEXT("Camera horizon remains level"),FMath::Abs(PC->PlayerCameraManager->GetCameraRotation().Roll)<.2f);
            PC->SetControlRotation(FRotator::ZeroRotator);
            return true;
        }
        return false;
    }
private:
    FAutomationTestBase* Test;
    int32 Frame = 0;
    float MouseYaw = 0, Pitch = 0, RestYaw = 0, StickRate = 0;
};

class FCameraClearanceCheck : public IAutomationLatentCommand
{
public:
    explicit FCameraClearanceCheck(FAutomationTestBase* InTest) : Test(InTest) {}
    bool Update() override
    {
        auto* World = GameWorld();
        auto* P = World ? UGameplayStatics::GetPlayerPawn(World,0) : nullptr;
        if (!P) return false;
        if (!bOpened)
        {
            bOpened = true;
            PreviousPawn = P;
            UGameplayStatics::OpenLevel(World,TEXT("/Game/Maps/FirstSanctum"));
            return false;
        }
        if (PreviousPawn.Get()==P || World->GetTimeSeconds()<.65f) return false;
        auto* Arm = P->FindComponentByClass<USpringArmComponent>();
        if (!Test->TestNotNull(TEXT("Gameplay camera arm"),Arm)) return true;
        const FVector Pivot = Arm->GetComponentLocation()+Arm->TargetOffset;
        const FVector Socket = Arm->GetSocketLocation(USpringArmComponent::SocketName);
        const float Distance = FVector::Distance(Pivot,Socket);
        if (Stage==0)
        {
            OpenDistance = Distance;
            auto* Actor = World->SpawnActor<AActor>();
            auto* Box = NewObject<UBoxComponent>(Actor);
            Actor->SetRootComponent(Box);
            Box->SetBoxExtent(FVector(18,80,80));
            Box->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
            Box->SetCollisionResponseToAllChannels(ECR_Ignore);
            Box->SetCollisionResponseToChannel(ECC_Camera,ECR_Block);
            Box->RegisterComponent();
            Actor->SetActorLocation((Pivot+Socket)*.5f);
            Obstacle = Actor;
        }
        else if (Stage==2)
        {
            BlockedDistance = Distance;
            Test->AddInfo(FString::Printf(TEXT("Camera clearance %.1f -> %.1f cm"),OpenDistance,BlockedDistance));
            Test->TestTrue(TEXT("Wall retracts camera immediately"),Distance<OpenDistance*.7f);
            Obstacle->Destroy();
            Removed = World->GetTimeSeconds();
        }
        else if (Stage==3)
            Test->TestTrue(TEXT("Camera extends progressively after clearing wall"),Distance>BlockedDistance && Distance<OpenDistance-1.f);
        else if (Stage>3 && World->GetTimeSeconds()-Removed>.85f)
        {
            Test->TestTrue(TEXT("Camera recovers original distance"),FMath::IsNearlyEqual(Distance,OpenDistance,1.5f));
            return true;
        }
        ++Stage;
        return false;
    }
private:
    FAutomationTestBase* Test;
    TWeakObjectPtr<AActor> Obstacle;
    TWeakObjectPtr<APawn> PreviousPawn;
    bool bOpened = false;
    int32 Stage=0;
    float OpenDistance=0, BlockedDistance=0, Removed=0;
};

class FRecordCombatMotion : public IAutomationLatentCommand
{
public:
    FRecordCombatMotion(FAutomationTestBase* InTest,bool InRogue) : Test(InTest), bRogue(InRogue) {}
    bool Update() override
    {
        UWorld* World = GameWorld();
        if (!World || !World->GetFirstPlayerController()) return false;
        auto* PC = World->GetFirstPlayerController();
        auto* P = Cast<AInheritor>(PC->GetPawn());
        if (!P) return false;
        if (!bOpened)
        {
            OldPawn = P;
            UGameplayStatics::OpenLevel(World,TEXT("/Game/Maps/FirstSanctum"));
            bOpened = true;
            return false;
        }
        if (P == OldPawn.Get() || World->GetTimeSeconds() < .45f) return false;
        if (!P->Melee)
        {
            for (TActorIterator<AAshWarden> It(World); It; ++It)
            {
                It->SetActorTickEnabled(false);
                if (!Target.IsValid()) Target = *It;
            }
            if (!Test->TestNotNull(TEXT("Motion partner"),Target.Get())) return true;
            const FVector Spot(0,0,P->GetActorLocation().Z);
            P->SetActorLocationAndRotation(Spot,FRotator::ZeroRotator);
            Target->SetActorLocationAndRotation(Spot+FVector(142,0,0),FRotator(0,180,0));
            P->Choose(bRogue ? 1 : 0);
            if (bRogue)
                Test->TestTrue(TEXT("Rogue keeps the articulated body and original blade"),
                    P->Armor->IsVisible() && !P->GetMesh()->GetSkeletalMeshAsset()
                    && P->Blade->GetStaticMesh()->GetName()==TEXT("SM_VigilLongsword"));
            auto* Camera = World->SpawnActor<ACameraActor>();
            const bool bShowcase = FParse::Param(FCommandLine::Get(),TEXT("MotionShowcase"));
            if (bShowcase) Target->SetActorTickEnabled(true);
            const FVector Eye = Spot+(bShowcase ? FVector(-210,570,145) : FVector(-145,400,95));
            Camera->SetActorLocationAndRotation(Eye,(Spot+FVector(66,0,1)-Eye).Rotation());
            Camera->GetCameraComponent()->FieldOfView = bShowcase ? 53.f : 46.f;
            PC->SetViewTarget(Camera);
            Start = World->GetTimeSeconds();
            return false;
        }
        const float T = World->GetTimeSeconds()-Start;
        const FVector Tip = P->GetActorTransform().InverseTransformPosition(P->Blade->GetComponentTransform().TransformPosition(FVector(98,0,0)));
        TipBounds += Tip;
        if (!bRogue)
        {
            if (!Stage && T>=.20f) { P->Melee->AttackPressed(); ++Stage; }
            if (Stage==1 && T>=.90f) { P->Melee->AttackReleased(); ++Stage; }
        }
        else
        {
            const float Times[] = {.22f,.43f,.65f,.99f,1.26f};
            if (Stage<5 && T>=Times[Stage])
            {
                if (Stage==3) P->Melee->Technique();
                else P->Melee->AttackPressed();
                ++Stage;
            }
        }
        FString Folder;
        if (FParse::Value(FCommandLine::Get(),TEXT("MotionCapture="),Folder) && T >= Shot/25.f && Shot < 49)
        {
            const FString File = FPaths::Combine(FPaths::ProjectSavedDir(),TEXT("MotionReview"),FPaths::GetCleanFilename(Folder),
                FString::Printf(TEXT("%s%03d.png"),bRogue?TEXT("Rogue"):TEXT("Warrior"),Shot++));
            FScreenshotRequest::RequestScreenshot(FPaths::ConvertRelativePathToFull(File),false,false);
        }
        if (T<2.02f) return false;
        Test->TestTrue(TEXT("Rendered action also hit the target"),Target.IsValid() && Target->Vitals->Current < 96.f);
        Test->TestTrue(TEXT("Blade crosses height and lateral planes"),TipBounds.GetSize().Z>75 && TipBounds.GetSize().Y>35);
        return true;
    }
private:
    FAutomationTestBase* Test;
    bool bRogue;
    bool bOpened=false;
    int32 Stage=0, Shot=0;
    FBox TipBounds{ForceInit};
    float Start=0;
    TWeakObjectPtr<AInheritor> OldPawn;
    TWeakObjectPtr<AAshWarden> Target;
};
}

namespace
{
class FDirectionalEvadeCheck : public IAutomationLatentCommand
{
public:
    explicit FDirectionalEvadeCheck(FAutomationTestBase* InTest) : Test(InTest) {}
    bool Update() override
    {
        auto* World = GameWorld();
        auto* PC = World ? World->GetFirstPlayerController() : nullptr;
        auto* Player = PC ? Cast<AInheritor>(PC->GetPawn()) : nullptr;
        if (!Player) return false;
        if (!bOpened)
        {
            OldPlayer=Player;
            bOpened=true;
            UGameplayStatics::OpenLevel(World,TEXT("/Game/Maps/FirstSanctum"));
            return false;
        }
        if (Player==OldPlayer.Get() || World->GetTimeSeconds()<.4f) return false;
        if (!Player->Melee)
        {
            Player->Choose(1);
            for (TActorIterator<AAshWarden> It(World);It;++It) It->SetActorTickEnabled(false);
        }
        struct FCase { FKey First,Second; FVector2D Expected; bool bStick=false; };
        static const FCase Cases[] = {
            {EKeys::Left,{}, {0,-1}}, {EKeys::S,{}, {-1,0}}, {EKeys::Up,EKeys::Right,{1,1}},
            {EKeys::W,EKeys::A,{1,-1}}, {{},{},{-.8,.8},true}, {{},{},{0,0}}};
        const auto& C = Cases[Case];
        const FKey Dodge = C.bStick ? EKeys::Gamepad_FaceButton_Bottom : EKeys::SpaceBar;
        auto Stick = [&](FKey Key,float Amount)
        {
            PC->InputKey(FInputKeyEventArgs(nullptr,FInputDeviceId::CreateFromInternalId(0),Key,
                Amount,World->GetDeltaSeconds(),1,FPlatformTime::Cycles64()));
        };
        if (World->GetTimeSeconds()<Next) return false;
        switch (Stage)
        {
        case 0:
            PC->SetControlRotation(FRotator(0,90,0));
            Player->GetCharacterMovement()->StopMovementImmediately();
            Player->SetActorLocationAndRotation(FVector(0,0,96),FRotator(0,-35,0));
            if (Case==0) SendKey(PC,EKeys::D,IE_Pressed);
            Next=World->GetTimeSeconds()+.06f;
            break;
        case 1:
            if (Case==0) SendKey(PC,EKeys::D,IE_Released);
            if (C.First.IsValid()) SendKey(PC,C.First,IE_Pressed);
            if (C.Second.IsValid()) SendKey(PC,C.Second,IE_Pressed);
            if (C.bStick)
            {
                Stick(EKeys::Gamepad_LeftY,C.Expected.X);
                Stick(EKeys::Gamepad_LeftX,C.Expected.Y);
            }
            Start=Player->GetActorLocation();
            Expected=C.Expected.IsNearlyZero() ? Player->GetActorForwardVector() :
                FRotator(0,90,0).RotateVector(FVector(C.Expected.X,C.Expected.Y,0).GetSafeNormal());
            SendKey(PC,Dodge,IE_Pressed);
            break;
        case 2:
            Test->TestTrue(FString::Printf(TEXT("Case %d starts evade on input frame"),Case),Player->Melee->IsEvading());
            Test->TestTrue(FString::Printf(TEXT("Case %d immediately faces intended direction"),Case),
                FVector::DotProduct(Player->GetActorForwardVector(),Expected)>.995f);
            Next=World->GetTimeSeconds()+.055f;
            break;
        case 3:
        {
            const FVector Travel=Player->GetActorLocation()-Start;
            Test->TestTrue(FString::Printf(TEXT("Case %d travels along chosen direction"),Case),
                Travel.Size2D()>15 && FVector::DotProduct(Travel.GetSafeNormal2D(),Expected)>.98f);
            Test->TestTrue(TEXT("Dodge does not rotate camera"),FMath::Abs(FRotator::NormalizeAxis(PC->GetControlRotation().Yaw-90))<.2f);
            SendKey(PC,Dodge,IE_Released);
            if (C.First.IsValid()) SendKey(PC,C.First,IE_Released);
            if (C.Second.IsValid()) SendKey(PC,C.Second,IE_Released);
            if (C.bStick) { Stick(EKeys::Gamepad_LeftX,0); Stick(EKeys::Gamepad_LeftY,0); }
            ++Case;
            if (Case==UE_ARRAY_COUNT(Cases)) return true;
            Stage=-1;
            Next=World->GetTimeSeconds()+.55f;
            break;
        }
        }
        ++Stage;
        return false;
    }
private:
    FAutomationTestBase* Test;
    TWeakObjectPtr<AInheritor> OldPlayer;
    bool bOpened=false;
    int32 Stage=0, Case=0;
    float Next=0;
    FVector Start=FVector::ZeroVector, Expected=FVector::ZeroVector;
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDirectionalEvadeTest,"Remnants.Combat.DirectionalEvade",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)
bool FDirectionalEvadeTest::RunTest(const FString& Parameters)
{
    ADD_LATENT_AUTOMATION_COMMAND(FDirectionalEvadeCheck(this));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOrbitTest,"Remnants.Presentation.CameraOrbit",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)
bool FOrbitTest::RunTest(const FString& Parameters)
{
    ADD_LATENT_AUTOMATION_COMMAND(FCameraOrbitCheck(this));
    ADD_LATENT_AUTOMATION_COMMAND(FCameraClearanceCheck(this));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMotionTest,"Remnants.Presentation.Motion",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)
bool FMotionTest::RunTest(const FString& Parameters)
{
    ADD_LATENT_AUTOMATION_COMMAND(FRecordCombatMotion(this,false));
    ADD_LATENT_AUTOMATION_COMMAND(FRecordCombatMotion(this,true));
    return true;
}

namespace
{
class FCheckDarkWarrior : public IAutomationLatentCommand
{
public:
    explicit FCheckDarkWarrior(FAutomationTestBase* InTest) : Test(InTest),
        bFull(!FParse::Param(FCommandLine::Get(),TEXT("DarkWarriorPreview")) ||
               FParse::Param(FCommandLine::Get(),TEXT("DarkWarriorFull"))) {}
    bool Update() override
    {
        if (FPlatformTime::Seconds()>Deadline)
        {
            Test->AddError(FString::Printf(TEXT("Warrior visual step %d timed out"),Stage));
            return true;
        }
        UWorld* World = GameWorld();
        APlayerController* PC = World ? World->GetFirstPlayerController() : nullptr;
        auto* Player = PC ? Cast<AInheritor>(PC->GetPawn()) : nullptr;
        if (!Player) return false;
        if (Stage==0)
        {
            OldPawn = Player;
            UGameplayStatics::OpenLevel(World,TEXT("/Game/Maps/FirstSanctum"));
            ++Stage;
            return false;
        }
        const float Now = World->GetTimeSeconds();
        if (OldPawn.Get()==Player) return false;
        auto* Body = Player->GetMesh();
        if (Stage==3 && Body->GetSkeletalMeshAsset())
            WalkCapeDelta = FMath::Max(WalkCapeDelta,CapeDelta(Body));
        if (Now<Next) return false;
        if (Stage==1)
        {
            Test->TestNull(TEXT("Selection uses previous appearance"),Body->GetSkeletalMeshAsset());
            for (TActorIterator<AAshWarden> It(World);It;++It)
            {
                It->SetActorTickEnabled(false);
                if (!Target.IsValid()) Target = *It;
                Test->TestTrue(TEXT("Wardens retain the articulated rig"),It->Armor->IsVisible() && !It->GetMesh()->GetSkeletalMeshAsset());
            }
            PC->SetControlRotation(FRotator::ZeroRotator);
            SendKey(PC,EKeys::One,IE_Pressed);
            Next = Now+.25f;
        }
        else if (Stage==2)
        {
            if (!Test->TestNotNull(TEXT("Warrior selected the separate combat mesh"),Body->GetSkeletalMeshAsset()) ||
                !Test->TestNotNull(TEXT("Warrior target"),Target.Get())) return true;
            Test->TestTrue(TEXT("Only the new body is visible"),Body->IsVisible() && !Player->Armor->IsVisible());
            Test->TestTrue(TEXT("Greatsword fitted at authored scale"),Player->Blade->GetStaticMesh()->GetName()==TEXT("SM_DarkSteelGreatswordCombat")
                && Player->Blade->GetComponentScale().Equals(FVector::OneVector,.001));
            Test->TestTrue(TEXT("Greatsword rides the right-hand socket"),Player->Blade->GetAttachParent()==Body
                && Player->Blade->GetAttachSocketName()==TEXT("Greatsword_R"));
            const FBox Weapon = Player->Blade->GetStaticMesh()->GetBoundingBox();
            Test->TestTrue(TEXT("Sword length is 171.4 cm"),FMath::IsNearlyEqual(Weapon.GetSize().X,171.4,1.));
            RightLength = BoneDistance(Body,TEXT("RightHand"),TEXT("RightForeArm"));
            CheckLeftGrip(Body);
            ReadyCapeRight = Body->GetBoneQuaternion(TEXT("CapeTip_R"),EBoneSpaces::ComponentSpace);
            ReadyCapeLeft = Body->GetBoneQuaternion(TEXT("CapeTip_L"),EBoneSpaces::ComponentSpace);
            Test->TestTrue(TEXT("Corrected bind forearm length is 22 cm"),FMath::IsNearlyEqual(RightLength,22.0,1.0));
            Test->TestTrue(TEXT("Four cape channels exist"),Body->GetBoneIndex(TEXT("CapeRoot_R"))>=0 && Body->GetBoneIndex(TEXT("CapeTip_R"))>=0
                && Body->GetBoneIndex(TEXT("CapeRoot_L"))>=0 && Body->GetBoneIndex(TEXT("CapeTip_L"))>=0);
            Player->SetActorLocationAndRotation(FVector(-85,-30,Player->GetActorLocation().Z),FRotator::ZeroRotator);
            SetupCamera(World,PC,Player->GetActorLocation()+FVector(25,0,0));
            Capture(TEXT("DarkWarriorReady"));
            SendKey(PC,EKeys::One,IE_Released);
            Start = Player->GetActorLocation();
            SendKey(PC,EKeys::W,IE_Pressed);
            Next = Now+.24f;
        }
        else if (Stage==3)
        {
            Test->TestTrue(TEXT("Warrior walked from movement input"),FVector::Dist2D(Start,Player->GetActorLocation())>32);
            CheckClip(Body,TEXT("A_WarriorWalk"));
            CheckArm(Body);
            CheckLeftGrip(Body);
            Test->AddInfo(FString::Printf(TEXT("Largest walking cape excursion %.2f deg"),FMath::RadiansToDegrees(WalkCapeDelta)));
            Test->TestTrue(TEXT("Cape tips move across the walk cycle"),WalkCapeDelta>.025);
            Capture(TEXT("DarkWarriorWalk"));
            SendKey(PC,EKeys::W,IE_Released);
            Next = Now+.12f;
        }
        else if (Stage==4)
        {
            Player->GetCharacterMovement()->StopMovementImmediately();
            const FVector Position = Player->GetActorLocation();
            Target->SetActorLocationAndRotation(Position+FVector(143,0,0),FRotator(0,180,0));
            SetupCamera(World,PC,Position+FVector(54,0,0));
            SendKey(PC,EKeys::LeftMouseButton,IE_Pressed);
            Next = Now+.62f;
        }
        else if (Stage==5)
        {
            Test->TestEqual(TEXT("Hold does not cause damage"),Target->Vitals->Current,96.f);
            if (bFull) CheckClip(Body,TEXT("A_WarriorCharge"));
            Capture(TEXT("DarkWarriorCharge"));
            Next = Now+.055f;
        }
        else if (Stage==6)
        {
            SendKey(PC,EKeys::LeftMouseButton,IE_Released);
            Next = Now+.17f;
        }
        else if (Stage==7)
        {
            CheckClip(Body,TEXT("A_WarriorHeavy"));
            CheckArm(Body);
            Test->TestEqual(TEXT("Windup still precedes damage"),Target->Vitals->Current,96.f);
            Capture(TEXT("DarkWarriorWindup"));
            Next = Now+.15f;
        }
        else if (Stage==8)
        {
            Test->TestEqual(TEXT("Original timer applied one heavy hit"),Target->Vitals->Current,50.f);
            CheckClip(Body,TEXT("A_WarriorHeavy"));
            CheckArm(Body);
            CheckLeftGrip(Body);
            CheckCape(Body);
            auto* Instance = Body->GetSingleNodeInstance();
            const auto* Asset = Instance ? Cast<UAnimSequence>(Instance->GetCurrentAsset()) : nullptr;
            if (!Test->TestNotNull(TEXT("Active attack sequence"),Asset)) return true;
            Test->TestTrue(TEXT("Damage lands around clip contact"),Instance->GetCurrentTime()/Asset->GetPlayLength()>=.39f
                && Instance->GetCurrentTime()/Asset->GetPlayLength()<=.51f);
            const FTransform Socket = Body->GetSocketTransform(TEXT("Greatsword_R"));
            const FTransform Blade = Player->Blade->GetComponentTransform();
            Test->TestTrue(TEXT("Blade grip coincides with animated socket"),
                Blade.GetLocation().Equals(Socket.GetLocation(),.015) && Blade.GetRotation().Equals(Socket.GetRotation(),.015));
            const double Facing = FVector::DotProduct(Blade.GetRotation().GetForwardVector(),Player->GetActorForwardVector());
            Test->AddInfo(FString::Printf(TEXT("Contact blade forward dot %.3f, world scale %s"),Facing,*Blade.GetScale3D().ToString()));
            Test->TestTrue(TEXT("Contact blade points into the opponent"),Facing>.86);
            Capture(TEXT("DarkWarriorAttack"));
            if (!bFull) return true;
            auto* Wake = Player->FindComponentByClass<UBladeWake>();
            if (Test->TestNotNull(TEXT("Blade wake"),Wake) && Test->TestTrue(TEXT("Live blade wake"),Wake->GetNumSections()>0))
            {
                const auto* Section = Wake->GetProcMeshSection(0);
                const FVector ActualTip = Wake->GetComponentTransform().TransformPosition(Section->ProcVertexBuffer.Last().Position);
                const float Edge = Player->Blade->GetStaticMesh()->GetBoundingBox().Max.X;
                const FVector Tip = Player->Blade->GetComponentTransform().TransformPosition(FVector(Edge*98.f/99.f,0,0));
                Test->TestTrue(TEXT("Newest ribbon sample travels with the actual blade tip"),FVector::Dist(ActualTip,Tip)<1.5);
            }
            Next = Now+.075f;
        }
        else if (Stage==9)
        {
            Player->SetActorRotation(FRotator(0,180,0));
            SendKey(PC,EKeys::SpaceBar,IE_Pressed);
            Next = Now+.16f;
        }
        else if (Stage==10)
        {
            CheckClip(Body,TEXT("A_WarriorRoll"));
            CheckCape(Body);
            SetupCamera(World,PC,Player->GetActorLocation());
            Test->TestEqual(TEXT("Cancel clears all ribbon sections"),Player->FindComponentByClass<UBladeWake>()->GetNumSections(),0);
            Capture(TEXT("DarkWarriorRoll"));
            SendKey(PC,EKeys::SpaceBar,IE_Released);
            Next = Now+.57f;
        }
        else if (Stage==11)
        {
            SendKey(PC,EKeys::RightMouseButton,IE_Pressed);
            Next = Now+.24f;
        }
        else if (Stage==12)
        {
            CheckClip(Body,TEXT("A_WarriorGuard"));
            CheckLeftGrip(Body);
            SetupCamera(World,PC,Player->GetActorLocation());
            Capture(TEXT("DarkWarriorGuard"));
            Next = Now+.055f;
        }
        else if (Stage==13)
        {
            SendKey(PC,EKeys::RightMouseButton,IE_Released);
            Next = Now+.11f;
        }
        else if (Stage==14)
        {
            UGameplayStatics::ApplyDamage(Player,18.f,nullptr,Target.Get(),nullptr);
            Next = Now+.11f;
        }
        else if (Stage==15)
        {
            CheckClip(Body,TEXT("A_WarriorHit"));
            Capture(TEXT("DarkWarriorHit"));
            Next = Now+.06f;
        }
        else if (Stage==16)
        {
            UGameplayStatics::ApplyDamage(Player,999.f,nullptr,Target.Get(),nullptr);
            Next = Now+.86f;
        }
        else
        {
            CheckClip(Body,TEXT("A_WarriorFall"));
            Test->TestTrue(TEXT("Death clears blade and wake"),!Player->Blade->IsVisible() &&
                Player->FindComponentByClass<UBladeWake>()->GetNumSections()==0);
            Capture(TEXT("DarkWarriorFall"));
            return true;
        }
        ++Stage;
        return false;
    }
private:
    static double BoneDistance(USkeletalMeshComponent* Body,FName A,FName B)
    {
        return FVector::Dist(Body->GetBoneLocation(A),Body->GetBoneLocation(B));
    }
    void CheckArm(USkeletalMeshComponent* Body)
    {
        Test->TestTrue(TEXT("Animated wrist preserves v2 forearm length"),
            FMath::IsNearlyEqual(RightLength,BoneDistance(Body,TEXT("RightHand"),TEXT("RightForeArm")),.4));
    }
    void CheckLeftGrip(USkeletalMeshComponent* Body)
    {
        if (!bFull) return;
        if (!Test->TestTrue(TEXT("Left grip marker present"),Body->GetBoneIndex(TEXT("SupportGrip_L"))>=0)) return;
        const FTransform Socket = Body->GetSocketTransform(TEXT("Greatsword_R"));
        const FVector Grip = Socket.GetLocation()-17.5*Socket.GetRotation().GetForwardVector();
        const double Error = FVector::Dist(Grip,Body->GetBoneLocation(TEXT("SupportGrip_L")));
        Test->AddInfo(FString::Printf(TEXT("Support grip distance %.2f cm"),Error));
        Test->TestTrue(TEXT("Left palm stays on the hilt"),Error<1.6);
    }
    double CapeDelta(USkeletalMeshComponent* Body) const
    {
        return FMath::Max(ReadyCapeRight.AngularDistance(Body->GetBoneQuaternion(TEXT("CapeTip_R"),EBoneSpaces::ComponentSpace)),
            ReadyCapeLeft.AngularDistance(Body->GetBoneQuaternion(TEXT("CapeTip_L"),EBoneSpaces::ComponentSpace)));
    }
    void CheckCape(USkeletalMeshComponent* Body)
    {
        Test->TestTrue(TEXT("Cape tips move with the authored action"),CapeDelta(Body)>.025);
    }
    void CheckClip(USkeletalMeshComponent* Body,const TCHAR* Name)
    {
        auto* Instance = Body->GetSingleNodeInstance();
        Test->TestTrue(Name,Instance && Instance->GetCurrentAsset() && Instance->GetCurrentAsset()->GetName()==Name);
    }
    void SetupCamera(UWorld* World,APlayerController* PC,const FVector& Center)
    {
        if (!Camera.IsValid()) Camera = World->SpawnActor<ACameraActor>();
        const FVector Eye = Center+FVector(125,-565,108);
        Camera->SetActorLocationAndRotation(Eye,(Center+FVector(0,0,22)-Eye).Rotation());
        Camera->GetCameraComponent()->FieldOfView = 51.f;
        PC->SetViewTarget(Camera.Get());
    }
    void Capture(const TCHAR* Name)
    {
        if (FParse::Param(FCommandLine::Get(),TEXT("SanctumShots"))) FScreenshotRequest::RequestScreenshot(Name,false,false);
    }
    FAutomationTestBase* Test;
    TWeakObjectPtr<AInheritor> OldPawn;
    TWeakObjectPtr<AAshWarden> Target;
    TWeakObjectPtr<ACameraActor> Camera;
    bool bFull;
    FVector Start = FVector::ZeroVector;
    double Deadline = FPlatformTime::Seconds()+30.;
    FQuat ReadyCapeRight = FQuat::Identity;
    FQuat ReadyCapeLeft = FQuat::Identity;
    double WalkCapeDelta = 0;
    double RightLength = 0;
    float Next = .45f;
    int32 Stage = 0;
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDarkWarriorRigTest, "Remnants.Presentation.DarkWarriorRig",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FDarkWarriorRigTest::RunTest(const FString& Parameters)
{
    ADD_LATENT_AUTOMATION_COMMAND(FCheckDarkWarrior(this));
    return true;
}

namespace
{
class FCheckWarriorSweepPreview : public IAutomationLatentCommand
{
public:
    explicit FCheckWarriorSweepPreview(FAutomationTestBase* InTest,bool bInCombo=false) : Test(InTest), bCombo(bInCombo) {}
    bool Update() override
    {
        if (FPlatformTime::Seconds() > Deadline) { Test->AddError(TEXT("Sweep preview timed out")); return true; }
        UWorld* World = GameWorld();
        APlayerController* PC = World ? World->GetFirstPlayerController() : nullptr;
        auto* Player = PC ? Cast<AInheritor>(PC->GetPawn()) : nullptr;
        if (!Player) return false;
        if (Stage == 0)
        {
            OldPlayer = Player;
            UGameplayStatics::OpenLevel(World,TEXT("/Game/Maps/FirstSanctum"));
            ++Stage;
            return false;
        }
        if (Player == OldPlayer.Get()) return false;
        const float Time = World->GetTimeSeconds();
        if (CaptureStart >= 0.f && CaptureFrame < 61 && Time-CaptureStart+.0001f >= CaptureFrame/25.f)
        {
            const FString File = FPaths::Combine(FPaths::ProjectSavedDir(),TEXT("MotionReview"),CaptureFolder,
                FString::Printf(TEXT("Combo%03d.png"),CaptureFrame++));
            FScreenshotRequest::RequestScreenshot(FPaths::ConvertRelativePathToFull(File),false,false);
        }
        if (Time < Next) return false;
        if (Stage == 1)
        {
            Player->Choose(0);
            if (!Test->TestNotNull(TEXT("Preview player mesh"), Player->GetMesh()->GetSkeletalMeshAsset())) return true;
            for (TActorIterator<AAshWarden> It(World); It; ++It)
            {
                It->SetActorTickEnabled(false);
                It->GetCharacterMovement()->DisableMovement();
                Targets.Add(*It);
            }
            if (!Test->TestTrue(TEXT("At least three real enemies"), Targets.Num() >= 3)) return true;
            Player->SetActorLocationAndRotation(FVector(-85,-30,Player->GetActorLocation().Z),FRotator::ZeroRotator);
            Player->GetCharacterMovement()->StopMovementImmediately();
            const FVector P = Player->GetActorLocation();
            const FVector Offsets[] = {FVector(145,0,0),FVector(110,-100,0),FVector(-100,0,0)};
            for (int32 I=0; I<Targets.Num(); ++I)
            {
                Targets[I]->SetActorLocation(P+(I<3 ? Offsets[I] : FVector(-200,200+120*I,0)));
                Health.Add(Targets[I]->Vitals->Current);
            }
            FString Folder;
            if (bCombo && FParse::Value(FCommandLine::Get(),TEXT("CaptureWarriorTwoHit="),Folder) && !FPaths::GetCleanFilename(Folder).IsEmpty())
            {
                CaptureFolder = FPaths::GetCleanFilename(Folder);
                auto* Camera = World->SpawnActor<ACameraActor>();
                const FVector Eye = P+FVector(185,505,144);
                Camera->SetActorLocationAndRotation(Eye,(P+FVector(44,0,45)-Eye).Rotation());
                Camera->GetCameraComponent()->FieldOfView = 50.f;
                PC->SetViewTarget(Camera);
                CaptureStart = Time;
            }
            SendKey(PC,EKeys::LeftMouseButton,IE_Pressed);
            Next = Time+.06f;
        }
        else if (Stage == 2)
        {
            SendKey(PC,EKeys::LeftMouseButton,IE_Released);
            Next = Time+.20f;
        }
        else if (Stage == 3)
        {
            auto* Instance = Player->GetMesh()->GetSingleNodeInstance();
            const UAnimationAsset* Asset = Instance ? Instance->GetCurrentAsset() : nullptr;
            Test->TestTrue(TEXT("Grip-corrected sequence is actually playing"), Asset && Asset->GetFName()==TEXT("A_Warrior_Attack_01_GripTest"));
            for (int32 I=0; I<3; ++I) Test->TestEqual(TEXT("No damage before blade window"),Targets[I]->Vitals->Current,Health[I]);
            if (bCombo)
            {
                SendKey(PC,EKeys::LeftMouseButton,IE_Pressed);
                Stage = 9;
                Next = Time+.06f;
            }
            else Next = Time+.25f;
        }
        else if (Stage == 10)
        {
            SendKey(PC,EKeys::LeftMouseButton,IE_Released);
            Next = Time+.34f;
        }
        else if (Stage == 11)
        {
            auto* Instance = Player->GetMesh()->GetSingleNodeInstance();
            const auto* Asset = Instance ? Instance->GetCurrentAsset() : nullptr;
            Test->TestTrue(TEXT("Buffer does not truncate attack 01"),Asset && Asset->GetFName()==TEXT("A_Warrior_Attack_01_GripTest"));
            Test->TestEqual(TEXT("Front took only first strike so far"),Targets[0]->Vitals->Current,Health[0]-30.f);
            Next = Time+.28f;
        }
        else if (Stage == 12)
        {
            auto* Instance = Player->GetMesh()->GetSingleNodeInstance();
            const auto* Asset = Instance ? Instance->GetCurrentAsset() : nullptr;
            Test->TestTrue(TEXT("An early input starts the distinct reversal clip"), Asset && Asset->GetFName()==TEXT("A_WarriorReversal"));
            Test->TestEqual(TEXT("Second strike has its own hit window"),Targets[0]->Vitals->Current,Health[0]-30.f);
            Next = Time+.55f;
        }
        else if (Stage == 13)
        {
            Test->AddInfo(FString::Printf(TEXT("Two-hit front HP %.1f -> %.1f"),Health[0],Targets[0]->Vitals->Current));
            Test->TestEqual(TEXT("Second strike can hit same target once"),Targets[0]->Vitals->Current,Health[0]-60.f);
            Test->TestEqual(TEXT("Rear target untouched by both strikes"),Targets[2]->Vitals->Current,Health[2]);
            Next = Time+.8f;
        }
        else if (Stage == 14)
        {
            auto* Instance = Player->GetMesh()->GetSingleNodeInstance();
            const auto* Asset = Instance ? Instance->GetCurrentAsset() : nullptr;
            Test->TestTrue(TEXT("Returns to ready without a phantom third strike"),Asset && Asset->GetFName()==TEXT("A_WarriorReady"));
            Test->TestEqual(TEXT("Buffered input was consumed exactly once"),Targets[0]->Vitals->Current,Health[0]-60.f);
            return true;
        }
        else if (Stage == 4)
        {
            const auto* Instance = Player->GetMesh()->GetSingleNodeInstance();
            const float ClipTime = Instance ? Instance->GetCurrentTime() : -1.f;
            Test->AddInfo(FString::Printf(TEXT("Early evade input at observed clip %.3fs"),ClipTime));
            Test->TestTrue(TEXT("Early input probes active damage before cancel opens"),ClipTime >= .24f && ClipTime < .49f);
            StaminaBeforeEvade = CastChecked<UWarriorCombat>(Player->Melee)->Stamina;
            SendKey(PC,EKeys::SpaceBar,IE_Pressed);
            Next = Time+.035f;
        }
        else if (Stage == 5)
        {
            SendKey(PC,EKeys::SpaceBar,IE_Released);
            const auto* Combat = CastChecked<UWarriorCombat>(Player->Melee);
            Test->TestFalse(TEXT("Early input does not evade"), Combat->IsEvading());
            Test->TestEqual(TEXT("Rejected evade costs no stamina"),Combat->Stamina,StaminaBeforeEvade);
            Next = Time+.04f;
        }
        else if (Stage == 6)
        {
            const auto* Instance = Player->GetMesh()->GetSingleNodeInstance();
            const float ClipTime = Instance ? Instance->GetCurrentTime() : -1.f;
            Test->AddInfo(FString::Printf(TEXT("Allowed evade input at observed clip %.3fs"),ClipTime));
            Test->TestTrue(TEXT("Later input probes open cancel window"),ClipTime >= .49f && ClipTime < .80f);
            Test->TestFalse(TEXT("Earlier button press was not buffered into the cancel window"),CastChecked<UWarriorCombat>(Player->Melee)->IsEvading());
            SendKey(PC,EKeys::SpaceBar,IE_Pressed);
            Next = Time+.05f;
        }
        else if (Stage == 7)
        {
            SendKey(PC,EKeys::SpaceBar,IE_Released);
            const auto* Combat = CastChecked<UWarriorCombat>(Player->Melee);
            Test->TestTrue(TEXT("Allowed input starts the real evade"),Combat->IsEvading());
            Test->TestEqual(TEXT("Accepted evade charges 20 stamina"),Combat->Stamina,StaminaBeforeEvade-20.f);
            auto* Instance = Player->GetMesh()->GetSingleNodeInstance();
            const auto* Asset = Instance ? Instance->GetCurrentAsset() : nullptr;
            Test->TestTrue(TEXT("Cancel switches to the roll clip"),Asset && Asset->GetFName()==TEXT("A_WarriorRoll"));
            Test->TestEqual(TEXT("Cancel clears the blade wake"),Player->FindComponentByClass<UBladeWake>()->GetNumSections(),0);
            Next = Time+.40f;
        }
        else
        {
            Test->AddInfo(FString::Printf(TEXT("Preview HP: front %.1f -> %.1f, left %.1f -> %.1f, back %.1f -> %.1f"),
                Health[0],Targets[0]->Vitals->Current,Health[1],Targets[1]->Vitals->Current,Health[2],Targets[2]->Vitals->Current));
            Test->TestEqual(TEXT("Front takes one 30-point strike"),Targets[0]->Vitals->Current,Health[0]-30.f);
            Test->TestEqual(TEXT("Left takes one strike, without a second recovery hit"),Targets[1]->Vitals->Current,Health[1]-30.f);
            for (int32 I=2; I<Targets.Num(); ++I) Test->TestEqual(TEXT("Outside targets take no damage"),Targets[I]->Vitals->Current,Health[I]);
            return true;
        }
        ++Stage;
        return false;
    }
private:
    FAutomationTestBase* Test;
    TWeakObjectPtr<AInheritor> OldPlayer;
    TArray<AAshWarden*> Targets;
    TArray<float> Health;
    float StaminaBeforeEvade = 0.f;
    bool bCombo = false;
    FString CaptureFolder;
    int32 CaptureFrame = 0;
    float CaptureStart = -1.f;
    int32 Stage = 0;
    float Next = 0.f;
    double Deadline = FPlatformTime::Seconds()+45.;
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FWarriorSweepPreviewTest, "Remnants.Combat.WarriorSweepPreview",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FWarriorSweepPreviewTest::RunTest(const FString& Parameters)
{
    if (!FParse::Param(FCommandLine::Get(),TEXT("WarriorSweepPreview")))
    {
        AddWarning(TEXT("Run with -WarriorSweepPreview to exercise the preview damage path."));
        return true;
    }
    ADD_LATENT_AUTOMATION_COMMAND(FCheckWarriorSweepPreview(this));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FWarriorTwoHitPreviewTest, "Remnants.Combat.WarriorTwoHitPreview",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FWarriorTwoHitPreviewTest::RunTest(const FString& Parameters)
{
    if (!FParse::Param(FCommandLine::Get(),TEXT("WarriorSweepPreview"))) return true;
    ADD_LATENT_AUTOMATION_COMMAND(FCheckWarriorSweepPreview(this,true));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDisciplineTest, "Remnants.Combat.SameEncounter",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FDisciplineTest::RunTest(const FString& Parameters)
{
    ADD_LATENT_AUTOMATION_COMMAND(FCheckDiscipline(this, false));
    ADD_LATENT_AUTOMATION_COMMAND(FCheckDiscipline(this, true));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSanctumTrialTest, "Remnants.Trial.FullLoop",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FSanctumTrialTest::RunTest(const FString& Parameters)
{
    ADD_LATENT_AUTOMATION_COMMAND(FExerciseSanctum(this));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRogueTrialTest, "Remnants.Trial.RogueLoop",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FRogueTrialTest::RunTest(const FString& Parameters)
{
    ADD_LATENT_AUTOMATION_COMMAND(FExerciseSanctum(this, true));
    return true;
}

namespace
{
class FCheckAscension : public IAutomationLatentCommand
{
public:
    FCheckAscension(FAutomationTestBase* InTest, int32 InBranch) : Test(InTest), Branch(InBranch) {}
    virtual bool Update() override
    {
        if (FPlatformTime::Seconds() > Deadline) { Test->AddError(TEXT("Ascension setup timed out")); return true; }
        UWorld* World = GameWorld();
        if (!World) return false;
        auto* Player = Cast<AInheritor>(UGameplayStatics::GetPlayerPawn(World,0));
        if (!Player) return false;
        if (Stage == 0)
        {
            OldPlayer = Player;
            UGameplayStatics::OpenLevel(World,TEXT("/Game/Maps/FirstSanctum"));
            ++Stage;
            return false;
        }
        const float Time = World->GetTimeSeconds();
        if (Player == OldPlayer.Get() || Time < Next) return false;
        if (Stage == 1)
        {
            Player->Choose(Branch < 3 ? 0 : 1);
            for (TActorIterator<AAshWarden> It(World); It; ++It)
            {
                It->SetActorTickEnabled(false);
                if (!Target.IsValid()) Target = *It;
            }
            if (!Test->TestNotNull(TEXT("Target for branch"),Target.Get()) ||
                !Test->TestNotNull(TEXT("Base combat"),Player->Melee.Get())) return true;
            if (!Test->TestTrue(TEXT("Eligible branch equipped"),Player->Melee->Ascend(Branch % 3))) return true;
            Test->TestFalse(TEXT("Second selection rejected"),Player->Melee->Ascend((Branch+1)%3));
        }
        auto* Combat = Player->Melee.Get();
        auto* Enemy = Target.Get();
        if (!Enemy) { Test->AddError(TEXT("Branch target disappeared")); return true; }
        Player->GetCharacterMovement()->StopMovementImmediately();
        Player->SetActorLocationAndRotation(Enemy->GetActorLocation()-FVector(124,0,0),FRotator::ZeroRotator,
            false,nullptr,ETeleportType::TeleportPhysics);
        float Delay = .04f;
        switch (Branch)
        {
        case 0: // Berserker
        case 2: // Sword Saint
            if (Stage == 1)
            {
                Player->Vitals->ReceiveDamage(20.f);
                Combat->AttackPressed();
                Delay = .62f;
            }
            else if (Stage == 2)
            {
                Combat->AttackReleased();
                if (Branch == 0) Test->TestEqual(TEXT("Blood cost on release"),Player->Vitals->Current,75.f);
                else
                {
                    Test->TestEqual(TEXT("Precision stamina cost"),CastChecked<UWarriorCombat>(Combat)->Stamina,87.f);
                    Test->TestEqual(TEXT("Precision recovery"),Combat->Recovery,.28f);
                }
                Delay = .37f;
            }
            else
            {
                Test->TestEqual(TEXT("Charged strike hit"),Enemy->Vitals->Current,Branch == 0 ? 32.f : 50.f);
                if (Branch == 0) Test->TestEqual(TEXT("Blood swing restores on hit"),Player->Vitals->Current,84.f);
                return true;
            }
            break;
        case 1: // Guardian Knight
            Combat->AlternatePressed();
            UGameplayStatics::ApplyDamage(Player,18.f,nullptr,Enemy,nullptr);
            Combat->AlternateReleased();
            UGameplayStatics::ApplyDamage(Player,18.f,nullptr,Enemy,nullptr);
            Test->TestEqual(TEXT("Banked ward catches one hit"),Player->Vitals->Current,100.f);
            UGameplayStatics::ApplyDamage(Player,18.f,nullptr,Enemy,nullptr);
            Test->TestEqual(TEXT("Ward consumed"),Player->Vitals->Current,82.f);
            return true;
        case 3: // Assassin
        case 4: // Shadow Weaver
            if (Stage == 1) { Combat->AlternatePressed(); Delay = .26f; }
            else if (Stage == 2)
            {
                Test->TestEqual(TEXT("Initial rush hit"),Enemy->Vitals->Current,78.f);
                if (Branch == 3) Combat->AttackPressed();
                else Combat->AlternatePressed();
                Delay = .25f;
            }
            else if (Stage == 3)
            {
                Test->TestEqual(TEXT("Mark detonation or echo rush hit"),Enemy->Vitals->Current,Branch == 3 ? 34.f : 60.f);
                if (Branch == 3) Combat->AttackPressed();
                else Combat->AlternatePressed();
                Delay = .16f;
            }
            else
            {
                Test->TestEqual(TEXT("Mark consumed or third rush blocked"),Enemy->Vitals->Current,Branch == 3 ? 17.f : 60.f);
                return true;
            }
            break;
        case 5: // Duelist
            if (Stage == 1)
            {
                Combat->Evade();
                UGameplayStatics::ApplyDamage(Player,18.f,nullptr,Enemy,nullptr);
                Delay = .42f;
            }
            else if (Stage == 2) { Combat->AttackPressed(); Delay = .27f; }
            else if (Stage == 3)
            {
                Test->TestEqual(TEXT("Perfect evade riposte landed"),Enemy->Vitals->Current,44.f);
                Combat->AttackPressed();
                Delay = .13f;
            }
            else
            {
                Test->TestEqual(TEXT("Riposte consumed"),Enemy->Vitals->Current,27.f);
                return true;
            }
            break;
        }
        ++Stage;
        Next = Time+Delay;
        return false;
    }
private:
    FAutomationTestBase* Test;
    int32 Branch;
    int32 Stage = 0;
    float Next = .35f;
    double Deadline = FPlatformTime::Seconds()+45.;
    TWeakObjectPtr<AInheritor> OldPlayer;
    TWeakObjectPtr<AAshWarden> Target;
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAscensionTest, "Remnants.Run.AscensionRules",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FAscensionTest::RunTest(const FString& Parameters)
{
    for (int32 Branch=0; Branch<6; ++Branch)
        ADD_LATENT_AUTOMATION_COMMAND(FCheckAscension(this,Branch));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FShardRulesTest, "Remnants.Run.ShardRules",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FShardRulesTest::RunTest(const FString& Parameters)
{
    UWorld* World = GameWorld();
    if (!TestNotNull(TEXT("Game world"), World)) return false;
    auto* Probe = World->SpawnActor<AInheritor>(FVector(-1100,-650,100), FRotator::ZeroRotator);
    if (!TestNotNull(TEXT("Isolated reward owner"),Probe)) return false;
    Probe->Choose(0);
    auto* Rogue = NewObject<URogueCombat>(Probe);
    TMap<FName,FShardDefinition> Catalog;
    for (int32 Seed=0; Seed<40; ++Seed)
    {
        FRandomStream First(Seed), Replay(Seed), SecondClass(Seed);
        const auto A = Probe->Shards->Draw(Probe->Melee,First);
        const auto B = Probe->Shards->Draw(Probe->Melee,Replay);
        const auto C = Probe->Shards->Draw(Rogue,SecondClass);
        TestEqual(TEXT("Three choices for warrior"),A.Num(),3);
        TestEqual(TEXT("Three choices for rogue"),C.Num(),3);
        for (int32 I=0; I<A.Num(); ++I)
        {
            TestTrue(TEXT("Seed reproduces order"),B.IsValidIndex(I) && B[I].Id == A[I].Id);
            TestNotEqual(TEXT("No rogue shard for warrior"),A[I].Id,FName("SkyStep"));
            Catalog.Add(A[I].Id,A[I]);
        }
        for (const auto& Entry : C)
        {
            TestNotEqual(TEXT("No warrior shard for rogue"),Entry.Id,FName("IronRebuke"));
            Catalog.Add(Entry.Id,Entry);
        }
    }
    TestEqual(TEXT("All authored shards reachable"),Catalog.Num(),6);
    if (const auto* Heart = Catalog.Find("IronHeart"))
    {
        Probe->Vitals->ReceiveDamage(20.f);
        for (int32 I=0; I<2; ++I) TestTrue(TEXT("Absorb eligible stack"),Probe->Shards->Absorb(*Heart,Probe->Melee));
        TestFalse(TEXT("Over-cap stack rejected"),Probe->Shards->Absorb(*Heart,Probe->Melee));
        TestEqual(TEXT("Max health changes"),Probe->Vitals->Maximum,148.f);
        TestEqual(TEXT("Vitality preserves existing injury"),Probe->Vitals->Current,128.f);
    }
    if (const auto* Sky = Catalog.Find("SkyStep"))
        TestFalse(TEXT("Cross-class acquisition rejected"),Probe->Shards->Absorb(*Sky,Probe->Melee));
    Probe->Destroy();
    return true;
}

#endif
