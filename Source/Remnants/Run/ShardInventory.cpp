#include "Run/ShardInventory.h"
#include "Combat/TrialMelee.h"
#include "Combat/VitalsComponent.h"
#include "Player/Inheritor.h"

bool UShardInventory::Eligible(const FShardDefinition& Entry, const UTrialMelee* Style) const
{
    return Style && !Entry.Id.IsNone() && Entry.Weight > 0 && Stacks.FindRef(Entry.Id) < Entry.Limit &&
        (!Entry.RequiredDiscipline || Style->IsA(Entry.RequiredDiscipline));
}

TArray<FShardDefinition> UShardInventory::Draw(const UTrialMelee* Style, FRandomStream& Stream) const
{
    TArray<FShardDefinition> Pool, Offers;
    TSet<FName> Seen;
    for (const FShardDefinition& Entry : Library)
    {
        if (!Eligible(Entry, Style) || Seen.Contains(Entry.Id)) continue;
        Seen.Add(Entry.Id);
        Pool.Add(Entry);
    }
    while (!Pool.IsEmpty() && Offers.Num() < 3)
    {
        int32 TotalWeight = 0;
        for (const auto& Entry : Pool) TotalWeight += FMath::Clamp(Entry.Weight,1,10000);
        int32 Ticket = Stream.RandRange(1, TotalWeight);
        for (int32 I=0; I<Pool.Num(); ++I)
        {
            Ticket -= FMath::Clamp(Pool[I].Weight,1,10000);
            if (Ticket > 0) continue;
            Offers.Add(Pool[I]);
            Pool.RemoveAt(I);
            break;
        }
    }
    return Offers;
}

bool UShardInventory::Absorb(const FShardDefinition& Choice, const UTrialMelee* Style)
{
    if (!Eligible(Choice,Style)) return false;
    ++Stacks.FindOrAdd(Choice.Id);
    Latest = Choice.Title;
    if (Choice.Gift == EShardGift::Vitality)
        CastChecked<AInheritor>(GetOwner())->Vitals->Grow(Choice.Value);
    return true;
}

float UShardInventory::Power(EShardGift Gift) const
{
    float Sum = 0.f;
    for (const auto& Entry : Library)
        if (Entry.Gift == Gift) Sum += Entry.Value * Stacks.FindRef(Entry.Id);
    return Sum;
}

int32 UShardInventory::Count() const
{
    int32 Total = 0;
    for (const auto& Stack : Stacks) Total += Stack.Value;
    return Total;
}
