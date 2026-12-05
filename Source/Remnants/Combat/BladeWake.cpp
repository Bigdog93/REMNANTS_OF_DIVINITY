#include "Combat/BladeWake.h"
#include "Materials/MaterialInterface.h"
#include "UObject/ConstructorHelpers.h"

UBladeWake::UBladeWake(const FObjectInitializer& Initializer) : Super(Initializer)
{
    SetCollisionEnabled(ECollisionEnabled::NoCollision);
    SetGenerateOverlapEvents(false);
    SetCastShadow(false);
    bUseAsOccluder = false;
    static ConstructorHelpers::FObjectFinder<UMaterialInterface> Glow(TEXT("/Game/CombatRig/M_BladeWake.M_BladeWake"));
    SetMaterial(0,Glow.Object);
}

void UBladeWake::ResetWake()
{
    History.Reset();
    if (GetNumSections()) ClearAllMeshSections();
}

void UBladeWake::Sample(float Time,const FTransform& Grip,bool bCutting,FLinearColor Tint)
{
    constexpr float Life = .095f;
    History.RemoveAll([Time,Life](const FSample& P) { return Time-P.Time > Life; });
    if (bCutting)
    {
        const FVector Inner = Grip.TransformPosition(FVector(65,0,0));
        const FVector Outer = Grip.TransformPosition(FVector(98,0,0));
        if (!History.IsEmpty() && FVector::DistSquared(History.Last().Outer,Outer) > FMath::Square(195.f)) ResetWake();
        History.Add({Inner,Outer,Time});
    }
    if (History.Num()<2)
    {
        if (GetNumSections()) ClearAllMeshSections();
        return;
    }
    TArray<FVector> Verts;
    TArray<int32> Indices;
    TArray<FVector2D> UV;
    TArray<FLinearColor> Colors;
    const FTransform Basis = GetComponentTransform();
    for (int32 I=0; I<History.Num(); ++I)
    {
        const auto& S = History[I];
        const float Fade = FMath::Square(FMath::Clamp(1.f-(Time-S.Time)/Life,0.f,1.f));
        const FVector Root = FMath::Lerp(S.Outer,S.Inner,.18+.82*Fade);
        Verts.Add(Basis.InverseTransformPosition(Root));
        Verts.Add(Basis.InverseTransformPosition(FMath::Lerp(Root,S.Outer,.84)));
        Verts.Add(Basis.InverseTransformPosition(S.Outer));
        UV.Append({FVector2D(.5,0),FVector2D(.5,.84),FVector2D(.5,1)});
        Colors.Append({FLinearColor(Tint.R,Tint.G,Tint.B,0),FLinearColor(Tint.R,Tint.G,Tint.B,.26f*Fade),
            FLinearColor(Tint.R,Tint.G,Tint.B,.02f*Fade)});
        if (I)
        {
            const int32 K = 3*I;
            Indices.Append({K-3,K-2,K,K,K-2,K+1,K-2,K-1,K+1,K+1,K-1,K+2});
        }
    }
    CreateMeshSection_LinearColor(0,Verts,Indices,{},UV,Colors,{},false);
}
