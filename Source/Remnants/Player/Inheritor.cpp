#include "Player/Inheritor.h"
#include "Combat/VocationDefinition.h"
#include "Combat/VitalsComponent.h"
#include "Run/ShardInventory.h"
#include "Components/StaticMeshComponent.h"
#include "Camera/CameraComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Player/SanctumCameraArm.h"
#include "EnhancedInputComponent.h"
#include "EnhancedPlayerInput.h"
#include "EnhancedInputSubsystems.h"
#include "Engine/LocalPlayer.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/SpringArmComponent.h"
#include "InputAction.h"
#include "InputMappingContext.h"
#include "InputModifiers.h"
#include "Trial/SanctumMode.h"

AInheritor::AInheritor()
{
    Shards = CreateDefaultSubobject<UShardInventory>(TEXT("RunShards"));
    bUseControllerRotationYaw = false;
    GetCharacterMovement()->bOrientRotationToMovement = true;
    GetCharacterMovement()->RotationRate.Yaw = 740.f;
    GetCharacterMovement()->MaxWalkSpeed = 510.f;
    Boom = CreateDefaultSubobject<USanctumCameraArm>(TEXT("CameraArm"));
    Boom->SetupAttachment(RootComponent);
    Boom->TargetArmLength = 355.f;
    Boom->TargetOffset = FVector(0, 0, 66);
    Boom->SocketOffset = FVector(0, 64, 30);
    Boom->ProbeSize = 15.f;
    Boom->bInheritRoll = false;
    Boom->bUsePawnControlRotation = true;
    Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("FollowCamera"));
    Camera->SetupAttachment(Boom, USpringArmComponent::SocketName);
    Camera->SetRelativeRotation(FRotator(-6.f,0,0));
    Camera->FieldOfView = 85.f;
}

void AInheritor::BeginPlay()
{
    Super::BeginPlay();
    for (const auto& Reference : VocationAssets)
    {
        auto* Definition = Reference.LoadSynchronous();
        if (ensureMsgf(Definition && Definition->Discipline, TEXT("Invalid vocation %s"), *Reference.ToString()))
            Choices.Add(Definition);
    }
}

void AInheritor::Choose(int32 Index)
{
    if (Melee)
    {
        if (auto* Trial = GetWorld()->GetAuthGameMode<ASanctumMode>()) Trial->SelectReward(Index);
        return;
    }
    if (!Choices.IsValidIndex(Index) || !Vitals->IsAlive()) return;
    Vocation = Choices[Index];
    Melee = NewObject<UTrialMelee>(this, Vocation->Discipline);
    AddInstanceComponent(Melee);
    Melee->RegisterComponent();
    GetCharacterMovement()->MaxWalkSpeed = Vocation->WalkSpeed;
    Boom->TargetArmLength = Vocation->CameraDistance;
    Camera->SetFieldOfView(Vocation->FieldOfView);
    Blade->SetRelativeScale3D(FVector(Vocation->WeaponScale));
    Melee->Equip();
}

void AInheritor::Tick(float DeltaTime)
{
    Super::Tick(DeltaTime);
    if (Melee) Melee->UpdatePresentation(DeltaTime);
}

bool AInheritor::CanAct() const
{
    const auto* Trial = GetWorld()->GetAuthGameMode<ASanctumMode>();
    return Melee && Vitals->IsAlive() && Trial && Trial->Result == ETrialResult::Active;
}

float AInheritor::TakeDamage(float Amount, const FDamageEvent& Event, AController* InstigatorController, AActor* Causer)
{
    if (!CanAct() || !CanBeDamaged() || !FMath::IsFinite(Amount) || Amount <= 0.f) return 0.f;
    const float Loss = Super::TakeDamage(Melee->Defend(Amount,Causer),Event,InstigatorController,Causer);
    if (Loss>0.f && Vitals->IsAlive()) Melee->PresentDamage();
    return Loss;
}

void AInheritor::SetupPlayerInputComponent(UInputComponent* Input)
{
    Super::SetupPlayerInputComponent(Input);
    auto* Enhanced = CastChecked<UEnhancedInputComponent>(Input);
    auto* PC = CastChecked<APlayerController>(GetController());
    if (PC->PlayerCameraManager)
    {
        PC->PlayerCameraManager->ViewPitchMin = -50.f;
        PC->PlayerCameraManager->ViewPitchMax = 38.f;
    }
    InputSubsystem = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(PC->GetLocalPlayer());
    if (!InputSubsystem) return;
    if (Mapping) InputSubsystem->RemoveMappingContext(Mapping);
    Mapping = NewObject<UInputMappingContext>(this);
    TMap<FName, UInputAction*> Actions;
    auto Axis = [&](FName Name, auto Method)
    {
        auto* Action = NewObject<UInputAction>(Mapping);
        Action->ValueType = EInputActionValueType::Axis1D;
        Action->AccumulationBehavior = EInputActionAccumulationBehavior::Cumulative;
        Actions.Add(Name, Action);
        Enhanced->BindAction(Action, ETriggerEvent::Triggered, this, Method);
        return Action;
    };
    auto Button = [&](FName Name, auto Method)
    {
        auto* Action = NewObject<UInputAction>(Mapping);
        Actions.Add(Name, Action);
        Enhanced->BindAction(Action, ETriggerEvent::Started, this, Method);
        return Action;
    };
    ForwardAction = Axis("Forward", &AInheritor::Forward);
    StrafeAction = Axis("Strafe", &AInheritor::Strafe);
    Axis("MouseYaw", &AInheritor::MouseYaw);
    Axis("MousePitch", &AInheritor::MousePitch);
    Axis("StickYaw", &AInheritor::StickYaw);
    Axis("StickPitch", &AInheritor::StickPitch);
    auto* AttackAction = Button("Attack", &AInheritor::Attack);
    auto* AlternateAction = Button("Alternate", &AInheritor::Alternate);
    Enhanced->BindAction(AttackAction, ETriggerEvent::Completed, this, &AInheritor::EndAttack);
    Enhanced->BindAction(AlternateAction, ETriggerEvent::Completed, this, &AInheritor::EndAlternate);
    Button("Technique", &AInheritor::Technique);
    Button("Evade", &AInheritor::Evade);
    Button("FirstChoice", &AInheritor::FirstChoice);
    Button("SecondChoice", &AInheritor::SecondChoice);
    Button("ThirdChoice", &AInheritor::ThirdChoice);
    Button("Retry", &AInheritor::Retry);
    for (const FTrialBinding& Binding : Bindings)
    {
        auto* const* Action = Actions.Find(Binding.Action);
        if (!Action || !Binding.Key.IsValid()) continue;
        auto& KeyMap = Mapping->MapKey(*Action, Binding.Key);
        if (Binding.bNegative) KeyMap.Modifiers.Add(NewObject<UInputModifierNegate>(Mapping));
        if (Binding.Key.IsGamepadKey() && Binding.Key.IsAxis1D())
        {
            auto* DeadZone = NewObject<UInputModifierDeadZone>(Mapping);
            DeadZone->LowerThreshold = .15f;
            KeyMap.Modifiers.Add(DeadZone);
        }
    }
    InputSubsystem->AddMappingContext(Mapping, 0);
}

FVector AInheritor::MovementIntent() const
{
    const auto* PC = Cast<APlayerController>(GetController());
    const auto* Input = PC ? Cast<UEnhancedPlayerInput>(PC->PlayerInput) : nullptr;
    if (!Input || !ForwardAction || !StrafeAction) return FVector::ZeroVector;
    const FVector Axes(Input->GetActionValue(ForwardAction).Get<float>(),Input->GetActionValue(StrafeAction).Get<float>(),0);
    return FRotator(0,PC->GetControlRotation().Yaw,0).RotateVector(Axes.GetSafeNormal());
}

void AInheritor::Forward(const FInputActionValue& Value)
{
    const FRotator Yaw(0, GetControlRotation().Yaw, 0);
    if (CanAct()) AddMovementInput(Yaw.Vector(), Value.Get<float>() * Melee->MovementScale());
}

void AInheritor::Strafe(const FInputActionValue& Value)
{
    const FRotator Yaw(0, GetControlRotation().Yaw + 90.f, 0);
    if (CanAct()) AddMovementInput(Yaw.Vector(), Value.Get<float>() * Melee->MovementScale());
}

namespace
{
float MouseTurn(float Delta, float Sensitivity, float Dt)
{
    // Enhanced Input has already applied the engine mouse-axis sensitivity.
    const float Limit = 480.f * FMath::Min(Dt, 1.f/30.f);
    return FMath::Clamp(Delta * Sensitivity, -Limit, Limit);
}
float StickTurn(float Axis, float Rate, float Dt)
{
    return FMath::Sign(Axis) * FMath::Pow(FMath::Min(FMath::Abs(Axis),1.f),1.65f) * Rate * FMath::Min(Dt,.05f);
}
}

void AInheritor::MouseYaw(const FInputActionValue& Value)
{
    AddControllerYawInput(MouseTurn(Value.Get<float>(),1.15f,GetWorld()->GetDeltaSeconds()));
}
void AInheritor::MousePitch(const FInputActionValue& Value)
{
    AddControllerPitchInput(MouseTurn(Value.Get<float>(),.90f,GetWorld()->GetDeltaSeconds()));
}
void AInheritor::StickYaw(const FInputActionValue& Value)
{
    AddControllerYawInput(StickTurn(Value.Get<float>(),125.f,GetWorld()->GetDeltaSeconds()));
}
void AInheritor::StickPitch(const FInputActionValue& Value)
{
    AddControllerPitchInput(StickTurn(Value.Get<float>(),82.f,GetWorld()->GetDeltaSeconds()));
}
void AInheritor::Attack() { if (CanAct()) Melee->AttackPressed(); }
void AInheritor::EndAttack() { if (CanAct()) Melee->AttackReleased(); }
void AInheritor::Alternate() { if (CanAct()) Melee->AlternatePressed(); }
void AInheritor::EndAlternate() { if (CanAct()) Melee->AlternateReleased(); }
void AInheritor::Technique() { if (CanAct()) Melee->Technique(); }
void AInheritor::Evade() { if (CanAct()) Melee->Evade(); }

void AInheritor::Retry()
{
    if (auto* Trial = GetWorld()->GetAuthGameMode<ASanctumMode>()) Trial->Retry();
}

void AInheritor::Fall()
{
    if (Melee) { Melee->Cancel(); Melee->SetComponentTickEnabled(false); }
    Super::Fall();
    if (auto* Trial = GetWorld()->GetAuthGameMode<ASanctumMode>()) Trial->Defeat();
}

void AInheritor::EndPlay(const EEndPlayReason::Type Reason)
{
    if (InputSubsystem && Mapping) InputSubsystem->RemoveMappingContext(Mapping);
    Super::EndPlay(Reason);
}
