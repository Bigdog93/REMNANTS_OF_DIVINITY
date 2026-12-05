#include "Combat/WarriorPresentation.h"
#include "Animation/AnimSequence.h"
#include "Animation/AnimSingleNodeInstance.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMeshSocket.h"
#include "Combat/VitalsComponent.h"
#include "Combat/WarriorCombat.h"
#include "Combat/WarriorComboGraph.h"
#include "Player/Inheritor.h"
#include "Misc/PackageName.h"


namespace
{
constexpr TCHAR RigFolder[] = TEXT("/Game/Characters/DarkFantasyWarrior/Combat/");
constexpr TCHAR SwordPath[] = TEXT("/Game/Characters/DarkFantasyWarrior/Combat/SM_DarkSteelGreatswordCombat.SM_DarkSteelGreatswordCombat");
const FName GripSocket(TEXT("Greatsword_R"));
constexpr float Contact = .4f;
constexpr float RollDuration = .44f;
constexpr float HitDuration = .39f;
}

bool UWarriorPresentation::Equip(AInheritor& Player,bool bPreview)
{
    const FString MeshName = TEXT("SK_DarkFantasyWarriorCombat");
    auto* Mesh = LoadObject<USkeletalMesh>(nullptr,*(FString(RigFolder)+MeshName+TEXT(".")+MeshName));
    auto* Sword = LoadObject<UStaticMesh>(nullptr,SwordPath);
    if (!Mesh || !Sword || !Mesh->FindSocket(GripSocket)) return false;
    const TCHAR* Names[] = {TEXT("Ready"),TEXT("Walk"),TEXT("Heavy"),TEXT("Sweep"),TEXT("Reversal"),
        TEXT("Charge"),TEXT("Guard"),TEXT("Hit"),TEXT("Roll"),TEXT("Fall")};
    static_assert(UE_ARRAY_COUNT(Names)==int32(EWarriorClip::Count));
    for (int32 Index=0;Index<UE_ARRAY_COUNT(Names);++Index)
    {
        const FString Name = FString(TEXT("A_Warrior"))+Names[Index];
        const FString Asset = FString(RigFolder)+TEXT("Animation/")+Name+TEXT(".")+Name;
        UAnimSequence* Clip = FPackageName::DoesPackageExist(FPackageName::ObjectPathToPackageName(Asset)) ?
            LoadObject<UAnimSequence>(nullptr,*Asset) : nullptr;
        if (Clip && Clip->GetSkeleton()!=Mesh->GetSkeleton()) return false;
        if (!Clip && (!bPreview || Index<=int32(EWarriorClip::Heavy))) return false;
        Clips.Add(Clip);
    }
    if (FParse::Param(FCommandLine::Get(), TEXT("WarriorSweepPreview")))
    {
        SweepGraph = LoadObject<UWarriorComboGraph>(nullptr, *(FString(RigFolder) + TEXT("DA_WarriorComboPreview.DA_WarriorComboPreview")));
        TArray<FString> Errors;
        if (!SweepGraph || !SweepGraph->ValidateGraph(Errors))
        {
            UE_LOG(LogTemp,Error,TEXT("Warrior sweep graph unavailable or invalid: %s"),*FString::Join(Errors,TEXT("; ")));
            return false;
        }
        for (const auto& Pair : SweepGraph->Nodes)
        {
            const auto& Node = Pair.Value;
            if (!Cast<UAnimSequence>(Node.Animation.Get()) || Node.Animation->GetSkeleton() != Mesh->GetSkeleton() ||
                Node.MovementPolicy == EWarriorComboMovement::AuthoredDisplacement) return false;
        }
    }
    auto* Body = Player.GetMesh();
    Body->SetSkeletalMeshAsset(Mesh);
    Body->SetRelativeLocation(FVector(0,0,-92.f));
    Body->SetRelativeRotation(FRotator(0,-90,0));
    Body->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
    Body->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Body->SetVisibility(true,true);
    Body->SetAnimationMode(EAnimationMode::AnimationSingleNode);
    Body->SetAnimation(Clips[0]);
    Body->SetComponentTickEnabled(false);
    Body->TickAnimation(0.f,false);
    Body->RefreshBoneTransforms();
    Player.Blade->AttachToComponent(Body,FAttachmentTransformRules::SnapToTargetNotIncludingScale,GripSocket);
    // The imported FBX has compensating scale on the bone chain. Keep the blade in centimetres.
    Player.Blade->SetAbsolute(false,false,true);
    Player.Blade->SetRelativeLocationAndRotation(FVector::ZeroVector,FRotator::ZeroRotator);
    Player.Blade->SetWorldScale3D(FVector::OneVector);
    Player.Blade->SetStaticMesh(Sword);

    Player.UseSkeletalPresentation();
    Player.Blade->SetVisibility(true);
    return true;
}

const FWarriorComboNode* UWarriorPresentation::GetSweepNode() const
{
    return SweepGraph ? SweepGraph->FindNode(SweepGraph->EntryNode) : nullptr;
}

void UWarriorPresentation::SampleSweepPreview(AInheritor& Player,UAnimSequence& Animation,float ClipTime,bool bTrail)
{
    auto* Body = Player.GetMesh();
    Body->SetRelativeRotation(FRotator(0,-90,0));
    if (CurrentClip != &Animation)
    {
        CurrentClip = &Animation;
        Body->SetAnimation(&Animation);
    }
    if (auto* Instance = Body->GetSingleNodeInstance())
    {
        Instance->SetPosition(FMath::Clamp(ClipTime,0.f,Animation.GetPlayLength()),false);
        Body->TickAnimation(0.f,false);
        Body->RefreshBoneTransforms();
        Player.Blade->UpdateComponentToWorld();
    }
    Player.SampleBladeWake(Player.GetWorld()->GetTimeSeconds(),bTrail,FLinearColor(.78f,.83f,.96f));
}

void UWarriorPresentation::Strike(EBladeMove Motion,float Time)
{
    AttackTime = Time;
    Attack = EWarriorClip::Sweep;
    if (Motion==EBladeMove::Overhead) Attack = EWarriorClip::Heavy;
    else if (Motion==EBladeMove::Reversal) Attack = EWarriorClip::Reversal;
}

void UWarriorPresentation::Impact(float Time) { ContactTime = Time; }
void UWarriorPresentation::Cancel(AInheritor& Player) { Player.ClearBladeWake(); }
void UWarriorPresentation::Hit(float Time) { HitTime = Time; }

void UWarriorPresentation::Evade(const FVector& Direction,float Time)
{
    EvadeTime = Time;
    RollDirection = Direction;
}

void UWarriorPresentation::Update(AInheritor& Player,const UWarriorCombat& Combat,float DeltaTime)
{
    const float Time = Player.GetWorld()->GetTimeSeconds();
    const float Speed = Player.GetVelocity().Size2D();
    EWarriorClip Clip = EWarriorClip::Ready;
    float Progress = FMath::Fmod(Time,.999f);
    float RootYaw = -90.f;
    bool bTrail = false;

    if (!Player.Vitals->IsAlive())
    {
        if (DeathTime<0.f) DeathTime = Time;
        Clip = EWarriorClip::Fall;
        Progress = (Time-DeathTime)/.84f;
    }
    else if (Time-EvadeTime<RollDuration)
    {
        Clip = EWarriorClip::Roll;
        Progress = (Time-EvadeTime)/RollDuration;
        const float Difference = FMath::FindDeltaAngleDegrees(Player.GetActorRotation().Yaw,RollDirection.Rotation().Yaw);
        RootYaw += Difference*(1.f-FMath::SmoothStep(.80f,1.f,Progress));
    }
    else if (Combat.Phase==EStrikePhase::Windup || Combat.Phase==EStrikePhase::Recovery)
    {
        Clip = Attack;
        if (Combat.Phase==EStrikePhase::Windup)
            Progress = Contact*FMath::Clamp((Time-AttackTime)/Combat.Windup,0.f,1.f);
        else
            Progress = Contact+(1.f-Contact)*FMath::Clamp((Time-ContactTime)/Combat.Recovery,0.f,1.f);
        bTrail = Progress>=.29f && Progress<=.61f;
    }
    else if (Time-HitTime<HitDuration)
    {
        Clip = EWarriorClip::Hit;
        Progress = (Time-HitTime)/HitDuration;
    }
    else if (Combat.bCharging)
    {
        Clip = EWarriorClip::Charge;
        Progress = Combat.GetChargeProgress();
    }
    else if (Combat.bGuarding)
    {
        Clip = EWarriorClip::Guard;
        Progress = Combat.GetGuardProgress();
    }
    else if (Speed>22.f)
    {
        Clip = EWarriorClip::Walk;
        WalkPhase = FMath::Fmod(WalkPhase+DeltaTime*FMath::Clamp(Speed/340.f,.36f,1.55f),1.f);
        Progress = WalkPhase;
    }
    UAnimSequence* Animation = Clips[int32(Clip)];
    if (!Animation && bTrail) Animation = Clips[int32(EWarriorClip::Heavy)];
    if (!Animation) Animation = Clips[int32(EWarriorClip::Ready)];
    auto* Body = Player.GetMesh();
    Body->SetRelativeRotation(FRotator(0,RootYaw,0));
    if (CurrentClip!=Animation)
    {
        CurrentClip = Animation;
        Body->SetAnimation(Animation);
    }
    if (auto* Instance = Body->GetSingleNodeInstance())
    {
        Instance->SetPosition(FMath::Clamp(Progress,0.f,1.f)*Animation->GetPlayLength(),false);
        Body->TickAnimation(0.f,false);
        Body->RefreshBoneTransforms();
    }
    if (Player.Vitals->IsAlive()) Player.SampleBladeWake(Time,bTrail,FLinearColor(.78f,.83f,.96f));
}

bool UWarriorRigAuthoringLibrary::AuthorGreatswordSocket(USkeletalMesh* Mesh)
{
#if WITH_EDITOR
    if (!Mesh || !Mesh->GetPathName().StartsWith(RigFolder)) return false;
    if (Mesh->FindSocket(GripSocket)) return true;
    const FReferenceSkeleton& Ref = Mesh->GetRefSkeleton();
    const auto& Local = Ref.GetRefBonePose();
    const int32 Hand = Ref.FindBoneIndex(TEXT("RightHand"));
    const int32 OriginIndex = Ref.FindBoneIndex(TEXT("GripOrigin"));
    const int32 ForwardIndex = Ref.FindBoneIndex(TEXT("GripForward"));
    const int32 TopIndex = Ref.FindBoneIndex(TEXT("GripTop"));
    if (Hand==INDEX_NONE || OriginIndex==INDEX_NONE || ForwardIndex==INDEX_NONE || TopIndex==INDEX_NONE) return false;
    if (Ref.GetParentIndex(OriginIndex)!=Hand || Ref.GetParentIndex(ForwardIndex)!=Hand || Ref.GetParentIndex(TopIndex)!=Hand) return false;
    const FVector Origin = Local[OriginIndex].GetTranslation();
    auto* Socket = NewObject<USkeletalMeshSocket>(Mesh);
    Socket->SocketName = GripSocket;
    Socket->BoneName = TEXT("RightHand");
    Socket->RelativeLocation = Origin;
    Socket->RelativeRotation = FRotationMatrix::MakeFromXZ(Local[ForwardIndex].GetTranslation()-Origin,Local[TopIndex].GetTranslation()-Origin).Rotator();
    Mesh->AddSocket(Socket);
    return true;
#else
    return false;
#endif
}

