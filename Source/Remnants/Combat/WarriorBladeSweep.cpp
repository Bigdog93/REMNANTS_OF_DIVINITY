#include "Combat/WarriorBladeSweep.h"
#include "CollisionQueryParams.h"
#include "Components/SphereComponent.h"
#include "Engine/OverlapResult.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Misc/AutomationTest.h"

void FWarriorBladeSweep::BeginAttack()
{
    CloseWindow();
    ClaimedTargets.Reset();
}

bool FWarriorBladeSweep::ClaimTarget(AActor& Target)
{
    bool bAlreadyClaimed = false;
    ClaimedTargets.Add(&Target, &bAlreadyClaimed);
    return !bAlreadyClaimed;
}

void FWarriorBladeSweep::Sample(UWorld& World, const AActor& Owner, const FVector& BladeBase, const FVector& BladeTip,
    float Radius, TArray<FHitResult>& OutHits)
{
    OutHits.Reset();
    if (BladeBase.ContainsNaN() || BladeTip.ContainsNaN() || !FMath::IsFinite(Radius) || Radius <= 0.f)
    {
        CloseWindow();
        return;
    }
    const FBladePose Current{BladeBase, BladeTip};
    const FCollisionQueryParams Query(SCENE_QUERY_STAT(WarriorBladeSweep), false, &Owner);
    const FCollisionObjectQueryParams Pawns(ECC_Pawn);
    const FCollisionShape Ball = FCollisionShape::MakeSphere(Radius);
    // Test each cross-section at the current pose and sweep the same point from the prior pose.
    const float Span = FVector::Distance(BladeBase, BladeTip);
    const int32 Segments = FMath::CeilToInt(FMath::Clamp(Span / Radius, 1.f, 64.f));
    for (int32 I = 0; I <= Segments; ++I)
    {
        const float Alpha = float(I) / Segments;
        const FVector End = FMath::Lerp(Current.Base, Current.Tip, Alpha);
        const FVector Start = Previous.IsSet() ? FMath::Lerp(Previous->Base, Previous->Tip, Alpha) : End;
        if (!Start.Equals(End))
        {
            TArray<FHitResult> Swept;
            World.SweepMultiByObjectType(Swept, Start, End, FQuat::Identity, Pawns, Ball, Query);
            OutHits.Append(MoveTemp(Swept));
        }
        else
        {
            TArray<FOverlapResult> Overlaps;
            World.OverlapMultiByObjectType(Overlaps, End, FQuat::Identity, Pawns, Ball, Query);
            for (const auto& Overlap : Overlaps)
            {
                if (!Overlap.GetActor()) continue;
                FHitResult& Hit = OutHits.Emplace_GetRef(Overlap.GetActor(), Overlap.GetComponent(), End, FVector::ZeroVector);
                Hit.bStartPenetrating = true;
            }
        }
    }
    Previous = Current;
}

#if WITH_DEV_AUTOMATION_TESTS
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FWarriorBladeSweepLifetimeTest, "Remnants.Combat.WarriorCombo.BladeSweepLifetime",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FWarriorBladeSweepLifetimeTest::RunTest(const FString& Parameters)
{
    UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
    if (!TestNotNull(TEXT("Isolated test world"), World)) return false;
    AActor* First = World->SpawnActor<AActor>();
    AActor* Second = World->SpawnActor<AActor>();
    if (TestNotNull(TEXT("First target"), First) && TestNotNull(TEXT("Second target"), Second))
    {
        FWarriorBladeSweep Blade;
        Blade.BeginAttack();
        TestTrue(TEXT("First contact claims target"), Blade.ClaimTarget(*First));
        TestFalse(TEXT("Repeated contact does not claim target"), Blade.ClaimTarget(*First));
        Blade.CloseWindow();
        TestFalse(TEXT("A second window does not clear the attack's targets"), Blade.ClaimTarget(*First));
        TestTrue(TEXT("A different target can be hit"), Blade.ClaimTarget(*Second));
        Blade.BeginAttack();
        TestTrue(TEXT("A new attack can hit the same target"), Blade.ClaimTarget(*First));

        const auto PlaceTarget = [](AActor& Actor, const FVector& Location)
        {
            auto* Shape = NewObject<USphereComponent>(&Actor);
            Actor.SetRootComponent(Shape);
            Shape->InitSphereRadius(10.f);
            Shape->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
            Shape->SetCollisionObjectType(ECC_Pawn);
            Shape->SetCollisionResponseToAllChannels(ECR_Block);
            Shape->RegisterComponent();
            Actor.SetActorLocation(Location);
        };
        PlaceTarget(*First, FVector(50,0,20));
        PlaceTarget(*Second, FVector(50,200,20));
        AActor* Owner = World->SpawnActor<AActor>();
        if (TestNotNull(TEXT("Attack owner"), Owner))
        {
            TArray<FHitResult> Hits;
            Blade.BeginAttack();
            Blade.Sample(*World, *Owner, FVector(0,-60,20), FVector(100,-60,20), 8.f, Hits);
            TestTrue(TEXT("No contact at starting pose"), Hits.IsEmpty());
            Blade.Sample(*World, *Owner, FVector(0,60,20), FVector(100,60,20), 8.f, Hits);
            TestTrue(TEXT("Sweep detects a pawn between poses"), Hits.ContainsByPredicate([First](const auto& Hit) { return Hit.GetActor() == First; }));
            TestFalse(TEXT("Sweep ignores a pawn outside the path"), Hits.ContainsByPredicate([Second](const auto& Hit) { return Hit.GetActor() == Second; }));
            Blade.CloseWindow();
            Blade.Sample(*World, *Owner, FVector(0,-60,20), FVector(100,-60,20), 8.f, Hits);
            TestTrue(TEXT("Reopening does not sweep across the closed window"), Hits.IsEmpty());
        }
    }
    World->DestroyWorld(false);
    return true;
}
#endif
