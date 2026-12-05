#include "Combat/SanctumFighter.h"
#include "Combat/VitalsComponent.h"
#include "Combat/BladeWake.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "UObject/ConstructorHelpers.h"

ASanctumFighter::ASanctumFighter()
{
    GetCapsuleComponent()->InitCapsuleSize(36.f, 90.f);
    GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Camera,ECR_Ignore);
    PrimaryActorTick.bCanEverTick = true;
    Hip = CreateDefaultSubobject<USceneComponent>(TEXT("Hip"));
    Hip->SetupAttachment(RootComponent);
    Chest = CreateDefaultSubobject<USceneComponent>(TEXT("Chest"));
    Chest->SetupAttachment(Hip);
    Armor = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Armor"));
    Armor->SetupAttachment(Chest);
    Armor->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Armor->SetRelativeLocation(FVector(0, 0, -90));
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Shoulder(TEXT("/Game/CombatRig/SM_Pauldron.SM_Pauldron"));
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Bracer(TEXT("/Game/CombatRig/SM_Bracer.SM_Bracer"));
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Hand(TEXT("/Game/CombatRig/SM_Gauntlet.SM_Gauntlet"));
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Thigh(TEXT("/Game/CombatRig/SM_Cuisse.SM_Cuisse"));
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Shin(TEXT("/Game/CombatRig/SM_Greave.SM_Greave"));
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Boot(TEXT("/Game/CombatRig/SM_Sabaton.SM_Sabaton"));
    auto Part = [&](FName Name,UStaticMesh* Asset)
    {
        auto* Piece = CreateDefaultSubobject<UStaticMeshComponent>(Name);
        Piece->SetupAttachment(Hip);
        Piece->SetStaticMesh(Asset);
        Piece->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Piece->SetGenerateOverlapEvents(false);
        return Piece;
    };
    SwordArmChain = {Part(TEXT("SwordArm"),Shoulder.Object),Part(TEXT("SwordBracer"),Bracer.Object),Part(TEXT("SwordHand"),Hand.Object)};
    OffArmChain = {Part(TEXT("OffArm"),Shoulder.Object),Part(TEXT("OffBracer"),Bracer.Object),Part(TEXT("OffHand"),Hand.Object)};
    RightLegChain = {Part(TEXT("RightLeg"),Thigh.Object),Part(TEXT("RightShin"),Shin.Object),Part(TEXT("RightBoot"),Boot.Object)};
    LeftLegChain = {Part(TEXT("LeftLeg"),Thigh.Object),Part(TEXT("LeftShin"),Shin.Object),Part(TEXT("LeftBoot"),Boot.Object)};
    for (auto* Arm : {&SwordArmChain,&OffArmChain})
    {
        Arm->Upper->SetRelativeScale3D(FVector(1,1,1.16));
        Arm->Lower->SetRelativeScale3D(FVector(1,1,1.20));
    }
    Blade = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Blade"));
    Blade->SetupAttachment(SwordArmChain.End);
    Blade->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Wake = CreateDefaultSubobject<UBladeWake>(TEXT("BladeWake"));
    Wake->SetupAttachment(RootComponent);
    Helm = Part(TEXT("Visor"),nullptr);
    Helm->SetupAttachment(Chest);
    Helm->SetRelativeLocation(FVector(0,0,63));
    Mantle = Part(TEXT("Mantle"),nullptr);
    Mantle->SetupAttachment(Chest);
    Mantle->SetRelativeLocation(FVector(-12.6,0,55.5));
    static ConstructorHelpers::FObjectFinder<UStaticMesh> PilgrimHelm(TEXT("/Game/CombatRig/SM_PilgrimHelm.SM_PilgrimHelm"));
    static ConstructorHelpers::FObjectFinder<UStaticMesh> PilgrimMantle(TEXT("/Game/CombatRig/SM_PilgrimMantle.SM_PilgrimMantle"));
    Helm->SetStaticMesh(PilgrimHelm.Object);
    Mantle->SetStaticMesh(PilgrimMantle.Object);
    static ConstructorHelpers::FObjectFinder<UStaticMesh> BodyMesh(TEXT("/Game/CombatRig/SM_VigilCuirass.SM_VigilCuirass"));
    static ConstructorHelpers::FObjectFinder<UStaticMesh> WeaponMesh(TEXT("/Game/CombatRig/SM_VigilLongsword.SM_VigilLongsword"));
    Armor->SetStaticMesh(BodyMesh.Object);
    Blade->SetStaticMesh(WeaponMesh.Object);
    PoseBlade(-20.f);
    Vitals = CreateDefaultSubobject<UVitalsComponent>(TEXT("Vitals"));
}

void ASanctumFighter::BeginPlay()
{
    Super::BeginPlay();
    Vitals->OnFell.AddDynamic(this, &ASanctumFighter::Fall);
    LastFacing = GetActorRotation().Yaw;
}

void ASanctumFighter::PoseBlade(float Angle)
{
    BladeTarget = Angle;
    Phrase = nullptr;
}

void ASanctumFighter::PlayStrike(EBladeMove Move,float Windup,float Recovery)
{
    DrawFrom = LastPose;
    Phrase = &FBladePhrase::For(Move);
    StrikeStart = GetWorld()->GetTimeSeconds();
    WindupTime = FMath::Max(.01f,Windup);
    RecoveryTime = FMath::Max(.01f,Recovery);
    EvadeStart = -10.f;
}

void ASanctumFighter::EvadePose(const FVector& Direction,bool bRoll)
{
    Phrase = nullptr;
    EvadeStart = GetWorld()->GetTimeSeconds();
    bRolling = bRoll;
    const FVector Local = GetActorTransform().InverseTransformVectorNoScale(Direction).GetSafeNormal2D();
    EvadeAxis = FVector::CrossProduct(FVector::UpVector,Local).GetSafeNormal();
    if (EvadeAxis.IsNearlyZero()) EvadeAxis = FVector::RightVector;
    Wake->ResetWake();
}

FBladePose ASanctumFighter::SampleStrike(float Elapsed,const FBladePose& Ready) const
{
    const float T = Elapsed/WindupTime;
    // Reach the silhouette early on a long tell. The blade crosses the target on the damage frame.
    const float Settle = FMath::Min(Phrase->Hold,.36f/WindupTime);
    if (T<Settle) return FBladePose::Blend(DrawFrom,Phrase->Draw,T/Settle);
    if (T<Phrase->Hold) return Phrase->Draw;
    if (T<1.f) return FBladePose::Blend(Phrase->Draw,Phrase->Contact,(T-Phrase->Hold)/(1.f-Phrase->Hold));
    const float After = (Elapsed-WindupTime)/RecoveryTime;
    const float FollowEnd = FMath::Min(.48f,.13f/RecoveryTime);
    if (After<FollowEnd) return FBladePose::Blend(Phrase->Contact,Phrase->Follow,After/FollowEnd);
    const float LiftOff = FMath::Max(FollowEnd,Phrase->FollowHold);
    if (After<LiftOff) return Phrase->Follow;
    return FBladePose::Blend(Phrase->Follow,Ready,(After-LiftOff)/(1.f-LiftOff));
}

namespace
{
// Solve the two links in pelvis space. Rest vectors match the armour's mesh-space pivots.
void PlaceLimb(FArmourLimb& Limb,FVector Root,FVector Goal,FVector Pole,FVector RestUpper,FVector RestLower,FRotator EndRotation)
{
    const float A = RestUpper.Size(), B = RestLower.Size();
    const FVector Aim = (Goal-Root).GetSafeNormal(UE_SMALL_NUMBER,FVector::DownVector);
    const float Length = FMath::Clamp(float((Goal-Root).Size()),FMath::Abs(A-B)+.1f,A+B-.1f);
    const float Along = (A*A-B*B+Length*Length)/(2.f*Length);
    const FVector Bend = FVector::VectorPlaneProject(Pole,Aim).GetSafeNormal(UE_SMALL_NUMBER,FVector::RightVector);
    const FVector Hinge = Root+Aim*Along+Bend*FMath::Sqrt(FMath::Max(0.f,A*A-Along*Along));
    const FVector End = Root+Aim*Length;
    Limb.Upper->SetRelativeLocationAndRotation(Root,FQuat::FindBetweenNormals(RestUpper.GetSafeNormal(),(Hinge-Root).GetSafeNormal()));
    Limb.Lower->SetRelativeLocationAndRotation(Hinge,FQuat::FindBetweenNormals(RestLower.GetSafeNormal(),(End-Hinge).GetSafeNormal()));
    Limb.End->SetRelativeLocationAndRotation(End,EndRotation);
}
}

void ASanctumFighter::UseSkeletalPresentation()
{
    bLegacyPresentation = false;
    Hip->SetVisibility(false,true);
    Wake->ResetWake();
}

void ASanctumFighter::SampleBladeWake(float Time,bool bCutting,FLinearColor Tint)
{
    FTransform TrailBasis = Blade->GetComponentTransform();
    if (const UStaticMesh* WeaponMesh = Blade->GetStaticMesh())
        TrailBasis.MultiplyScale3D(FVector(WeaponMesh->GetBoundingBox().Max.X/99.f,1,1));
    Wake->Sample(Time,TrailBasis,bCutting,Tint);
}

void ASanctumFighter::ClearBladeWake() { Wake->ResetWake(); }

void ASanctumFighter::Tick(float Dt)
{
    Super::Tick(Dt);
    if (!bLegacyPresentation) return;
    if (!Vitals->IsAlive())
    {
        const FRotator Down(0,0,84);
        Hip->SetRelativeRotation(FMath::RInterpTo(Hip->GetRelativeRotation(),Down,Dt,9.f));
        Hip->SetRelativeLocation(FMath::VInterpTo(Hip->GetRelativeLocation(),FVector(0,0,-74),Dt,10.f));
        if (Hip->GetRelativeRotation().Equals(Down,.8f)) SetActorTickEnabled(false);
        return;
    }
    const float Time = GetWorld()->GetTimeSeconds();
    const float Speed = GetVelocity().Size2D();
    const float Stride = FMath::Clamp(Speed/380.f,0.f,1.f);
    GaitPhase = FMath::Fmod(GaitPhase+Dt*Speed/21.f,2.f*PI);
    const float Step = FMath::Sin(GaitPhase)*Stride;
    const bool Air = GetCharacterMovement()->IsFalling();
    if (bWasAir && !Air) LandWeight = 1.f;
    bWasAir = Air;
    LandWeight = FMath::Max(0.f,LandWeight-Dt*4.8f);
    ImpactPulse = FMath::Max(0.f,ImpactPulse-Dt*4.6f);
    BladeAngle = FMath::FInterpTo(BladeAngle,BladeTarget,Dt,13.f);
    FBladePose Ready = Carry;
    const float Guard = FMath::Clamp((-BladeAngle-25.f)/75.f,0.f,1.f);
    Ready.Grip += FVector(-9*Guard, -13*Guard, 41*Guard+5*Step);
    Ready.Edge += FRotator(47*Guard,(BladeAngle+20.f)*.48f,-6*Guard);
    Ready.Weight += FVector(0,1.5f*Step,-4*Guard);
    Ready.Twist += 11.f+19*Guard;
    Ready.TwoHand = FMath::Max(Ready.TwoHand,Guard);
    const float Elapsed = Time-StrikeStart;
    LastPose = Phrase ? SampleStrike(Elapsed,Ready) :
        FBladePose::Mix(LastPose,Ready,1.f-FMath::Exp(-24.f*Dt));
    const float Evade = FMath::Clamp((Time-EvadeStart)/(bRolling ? .44f : .28f),0.f,1.f);
    const float Tuck = FMath::Sin(PI*Evade);
    const float Broken = IsPostureBroken() ? 1.f : 0.f;
    FVector Weight = LastPose.Weight;
    Weight.Z += 2.f*FMath::Abs(Step)+.65f*FMath::Sin(Time*2.2f)-12*LandWeight-17*Broken-13*Tuck;
    const FQuat Roll(EvadeAxis,bRolling ? 2*PI*FMath::SmoothStep(0.f,1.f,Evade) : -.50f*Tuck);
    Hip->SetRelativeLocationAndRotation(Weight,Roll*FRotator(0,LastPose.Twist*.18f,0).Quaternion());
    const FRotator Spine(-6.f-7*Stride-Weight.X*.72f-17*Tuck-28*Broken+19*ImpactPulse,LastPose.Twist*.82f,
        -5.f*Step+ImpactSide*ImpactPulse*17.f-Weight.Y*.46f);
    Chest->SetRelativeRotation(Spine);
    Helm->SetRelativeRotation(FRotator(-Spine.Pitch*.50f-7*Broken,-Spine.Yaw*.72f, -Spine.Roll*.45f));
    const float Facing = GetActorRotation().Yaw;
    const float TurnRate = FMath::FindDeltaAngleDegrees(LastFacing,Facing)/FMath::Max(Dt,.001f);
    LastFacing = Facing;
    const FRotator Cloth(-4.f-20*Stride-14*Tuck-10*LandWeight,
        -FMath::Clamp(TurnRate*.045f,-20.f,20.f)-Spine.Yaw*.37f,5*Step+ImpactPulse*ImpactSide*8);
    MantleSwing = FMath::RInterpTo(MantleSwing,Cloth,Dt,7.f);
    Mantle->SetRelativeRotation(MantleSwing);

    FVector Grip = FMath::Lerp(LastPose.Grip,FVector(18,22,40),Tuck);
    const FRotator Edge = LastPose.Edge;
    const FVector RightShoulder = Spine.RotateVector(FVector(0,28,51));
    const FVector LeftShoulder = Spine.RotateVector(FVector(0,-28,51));
    PlaceLimb(SwordArmChain,RightShoulder,Grip,FVector(-.38,1,-.35),FVector(4.5,0,-30.2),FVector(11.5,0,-23.4),Edge);
    const FVector FreeHand(19-13*Step-LastPose.Twist*.27f,-35-FMath::Abs(LastPose.Twist)*.16f,19+16*Tuck);
    const FVector Support = SwordArmChain.End->GetRelativeLocation()-Edge.Vector()*13.f;
    PlaceLimb(OffArmChain,LeftShoulder,FMath::Lerp(FreeHand,Support,double(LastPose.TwoHand)),FVector(-.35,-1,-.5),
        FVector(4.5,0,-30.2),FVector(11.5,0,-23.4),FRotator(10,5,0));

    const FVector Travel = GetActorTransform().InverseTransformVectorNoScale(GetVelocity()).GetSafeNormal2D();
    const FTransform Pelvis = Hip->GetRelativeTransform();
    for (int32 Side : {-1,1})
    {
        FArmourLimb& Leg = Side>0 ? RightLegChain : LeftLegChain;
        const FVector Joint(0,14*Side,0);
        FVector Ankle(-18*Side,20*Side,-80);
        Ankle += Travel*(Step*Side*27.f);
        const float Swing = FMath::Max(0.f,FMath::Cos(GaitPhase)*Side)*Stride;
        const float Heel = Side>0 && Phrase && !Air ? FMath::Clamp((Weight.X-4.f)/14.f,0.f,1.f) : 0.f;
        Ankle.Z += 13.f*Swing+5.f*Heel;
        FVector Goal = Pelvis.InverseTransformPosition(Ankle);
        if (Air) Goal = FMath::Lerp(Goal,FVector(Side>0 ? 10 : -27,16*Side,Side>0 ? -47 : -62),.82);
        Goal = FMath::Lerp(Goal,FVector(10*Side,17*Side,-39),double(Tuck));
        const FRotator Foot(Air ? -22.f : -12.f*Swing-14.f*Heel,Side*7.f,0);
        PlaceLimb(Leg,Joint,Goal,FVector(1,.12*Side,.05),FVector(5,0,-44.5),FVector(-6.4,0,-35.5),Foot);
    }

    const bool Cutting = Phrase && Elapsed>=WindupTime*Phrase->Hold && Elapsed<=WindupTime+FMath::Min(.13f,RecoveryTime*.48f);
    SampleBladeWake(Time,Cutting,
        Faction==ESanctumFaction::Corrupted ? FLinearColor(1.f,.48f,.14f) : FLinearColor(.65f,.85f,1.f));
}


float ASanctumFighter::TakeDamage(float Amount, const FDamageEvent& Event, AController* InstigatorController, AActor* Causer)
{
    if (!CanBeDamaged()) return 0.f;
    const float Applied = Vitals->ReceiveDamage(Amount);
    if (Applied > 0.f)
    {
        Super::TakeDamage(Applied, Event, InstigatorController, Causer);
        ImpactPulse = 1.f;
        ImpactSide = Causer ? FMath::Sign(FVector::DotProduct(GetActorRightVector(),
            Causer->GetActorLocation()-GetActorLocation())) : 0.f;
        OnHitFeedback(Causer, Applied);
    }
    return Applied;
}

void ASanctumFighter::Fall()
{
    GetCharacterMovement()->DisableMovement();
    SetActorEnableCollision(false);
    SetActorTickEnabled(true);
    Blade->SetVisibility(false);
    Wake->ResetWake();
}
