#include "Trial/SanctumHUD.h"
#include "Trial/SanctumMode.h"
#include "Player/Inheritor.h"
#include "Enemies/AshWarden.h"
#include "Combat/VitalsComponent.h"
#include "Combat/VocationDefinition.h"
#include "Engine/Canvas.h"
#include "EngineUtils.h"

void ASanctumHUD::DrawHUD()
{
    Super::DrawHUD();
    auto* Player = Cast<AInheritor>(GetOwningPawn());
    auto* Trial = GetWorld()->GetAuthGameMode<ASanctumMode>();
    if (!Canvas || !Player || !Trial) return;
    const float Scale = FMath::Clamp(Canvas->ClipY / 820.f, .72f, 1.8f);
    const FLinearColor Gold(.96f,.73f,.38f);
    const FLinearColor Panel(.018f,.023f,.033f,.91f);
    if (!Player->Vocation)
    {
        const float W = FMath::Min(570*Scale, Canvas->ClipX-24*Scale);
        const float X = (Canvas->ClipX-W)*.5f, Y = Canvas->ClipY*.30f;
        DrawRect(Panel, X,Y,W,218*Scale);
        DrawText(TEXT("FIRST SANCTUM   /   Choose your calling"), Gold, X+18*Scale,Y+15*Scale,nullptr,1.25f*Scale);
        for (int32 I=0; I<Player->Choices.Num() && I<2; ++I)
        {
            const auto* Choice = Player->Choices[I].Get();
            const float Row = Y + (63.f+73.f*I)*Scale;
            const FString Key = I == 0 ? TEXT("1  /  D-pad Left") : TEXT("2  /  D-pad Right");
            DrawText(Choice->Title.ToString()+TEXT("     ")+Key, FLinearColor::White, X+20*Scale,Row,nullptr,1.1f*Scale);
            DrawText(Choice->Summary.ToString(), Gold, X+20*Scale,Row+27*Scale,nullptr,Scale);
        }
        return;
    }
    DrawRect(Panel, 24*Scale, 24*Scale, 350*Scale, 116*Scale);
    const auto* Path = Player->Melee->CurrentPath();
    const FString Calling = Path ? FString(Path->Title) : Player->Vocation->Title.ToString();
    DrawText(TEXT("FIRST SANCTUM   /   ")+Calling, Gold, 38*Scale, 33*Scale, nullptr, 1.3f*Scale);
    DrawText(Player->Melee->Status(), FLinearColor::White, 38*Scale,109*Scale,nullptr,Scale);
    DrawText(FString::Printf(TEXT("Wave %d/%d     Wardens %d/%d     Shards %d"),
        Trial->Wave, Trial->WaveCount(), Trial->Fallen, Trial->Total, Player->Shards->Count()), FLinearColor::White,
        38*Scale, 62*Scale, nullptr, Scale);
    DrawRect(FLinearColor(.22f,.10f,.11f), 38*Scale, 94*Scale, 250*Scale, 6*Scale);
    DrawRect(FLinearColor(.85f,.27f,.20f), 38*Scale, 94*Scale, 250*Scale*Player->Vitals->Current/Player->Vitals->Maximum, 6*Scale);
    const bool bAscend = Trial->Result == ETrialResult::Ascension;
    if (Trial->Result == ETrialResult::Reward || bAscend)
    {
        const float W = FMath::Min((bAscend ? 730.f : 600.f)*Scale, Canvas->ClipX-20.f*Scale);
        const float X = (Canvas->ClipX-W)*.5f, Y = Canvas->ClipY*.30f;
        DrawRect(Panel,X,Y,W,265*Scale);
        DrawText(bAscend ? TEXT("Inherit the bell   /   Choose your path") : TEXT("Absorb a shard"),Gold,X+20*Scale,Y+16*Scale,nullptr,1.5f*Scale);
        const TCHAR* Keys[] = {TEXT("1 / Left"), TEXT("2 / Right"), TEXT("3 / Down")};
        const auto Paths = Player->Melee->Ascensions();
        const int32 Count = bAscend ? Paths.Num() : Trial->Offers.Num();
        for (int32 I=0; I<Count && I<3; ++I)
        {
            const FString Title = bAscend ? FString(Paths[I].Title) : Trial->Offers[I].Title;
            const FString Detail = bAscend ? FString(Paths[I].Detail) : Trial->Offers[I].Detail;
            const float Row = Y+(63+63*I)*Scale;
            DrawText(FString(Keys[I])+TEXT("     ")+Title,Gold,X+22*Scale,Row,nullptr,1.12f*Scale);
            DrawText(Detail,FLinearColor::White,X+22*Scale,Row+25*Scale,nullptr,Scale);
        }
        return;
    }
    if (Trial->Result != ETrialResult::Active)
    {
        const float X = Canvas->ClipX*.5f-155*Scale, Y = Canvas->ClipY*.42f;
        DrawRect(Panel, X, Y, 310*Scale, 100*Scale);
        DrawText(Trial->Result == ETrialResult::Cleared ? TEXT("SANCTUM RECLAIMED") : TEXT("THE INHERITOR FELL"),
            Gold, X+20*Scale,Y+14*Scale,nullptr,1.4f*Scale);
        DrawText(TEXT("R  /  Menu    Rebuild at the shrine"), FLinearColor::White, X+20*Scale,Y+58*Scale,nullptr,Scale);
        return;
    }
    if (const auto* Boss = Trial->Keeper.Get())
    {
        const float W = FMath::Min(350.f*Scale, Canvas->ClipX*.40f);
        const float X = Canvas->ClipX-W-24*Scale, Y = 24*Scale;
        DrawRect(Panel,X,Y,W,64*Scale);
        const bool bTell = Boss->State == EWardenState::Tell;
        const FString Name = bTell ? FString(TEXT("BELL KEEPER   /   "))+Boss->TellLabel() : TEXT("BELL KEEPER");
        DrawText(Name,Gold,X+15*Scale,Y+9*Scale,nullptr,1.20f*Scale);
        DrawRect(FLinearColor(.24f,.11f,.12f),X+15*Scale,Y+43*Scale,W-30*Scale,6*Scale);
        DrawRect(Gold,X+15*Scale,Y+43*Scale,(W-30*Scale)*Boss->Vitals->Current/Boss->Vitals->Maximum,6*Scale);
        if (bTell && Boss->bBellSlam)
        {
            const FVector Floor = Boss->GetActorLocation()-FVector(0,0,Boss->GetSimpleCollisionHalfHeight()-3.f);
            FVector Previous = FVector::ZeroVector;
            for (int32 I=0; I<=48; ++I)
            {
                const float Angle = 2.f*PI*I/48.f;
                const FVector Point = Project(Floor+Boss->TellRadius()*FVector(FMath::Cos(Angle),FMath::Sin(Angle),0),true);
                if (I && Previous.Z>0 && Point.Z>0)
                    DrawLine(Previous.X,Previous.Y,Point.X,Point.Y,Gold,2.f*Scale);
                Previous = Point;
            }
        }
    }
    if (!Player->Shards->Latest.IsEmpty())
        DrawText(TEXT("Last shard   ")+Player->Shards->Latest,Gold,28*Scale,Canvas->ClipY-73*Scale,nullptr,Scale);
    DrawText(Player->Vocation->Controls.ToString(), FLinearColor::White,
        28*Scale, Canvas->ClipY-45*Scale, nullptr, Scale);
    for (TActorIterator<AAshWarden> It(GetWorld()); It; ++It)
    {
        if (!It->Vitals->IsAlive()) continue;
        const FVector Screen = Project(It->GetActorLocation() + FVector(0,0,116), true);
        if (Screen.Z <= 0) continue;
        const float X = Screen.X-36*Scale, Y = Screen.Y;
        DrawRect(Panel, X,Y, 72*Scale, 4*Scale);
        DrawRect(Gold, X,Y, 72*Scale*It->Vitals->Current/It->Vitals->Maximum, 4*Scale);
        if (It->State == EWardenState::Tell) DrawText(It->TellLabel(), Gold, X,Y-20*Scale,nullptr,Scale);
        if (It->IsPostureBroken()) DrawText(TEXT("BROKEN"), Gold, X,Y-20*Scale,nullptr,Scale);
        if (It->Posture < 100.f) DrawRect(FLinearColor::White, X,Y+6*Scale, 72*Scale*(1.f-It->Posture/100.f), 2*Scale);
    }
}
